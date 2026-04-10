#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VShadowMaterialController.generated.h"

// Forward declarations — full headers in .cpp.
class UMaterialParameterCollection;
class UMaterialParameterCollectionInstance;
class UCurveFloat;


/**
 * UVShadowMaterialController
 *
 * An ActorComponent that attaches to AVProtagonist and drives the Material Parameter
 * Collection (MPC) "ShadowProtagonist" to control the shadow-to-character resolve
 * transition and the reactive eye-light pulse effect.
 *
 * WHY A SEPARATE COMPONENT?
 * ──────────────────────────
 * AVProtagonist already has ResolveFromShadow() which drives ShadowIntensity via Tick.
 * This component adds four things that belong in a separate layer:
 *   1. Curve-driven easing on DissolveProgress (fast start, ease to finish).
 *   2. EyeLightIntensity pulsing for VResonanceMagicSystem and VNullAnchorActor.
 *   3. EdgeMoteEmissionRate / EdgeMoteFadeDuration control for art-direction parity.
 *   4. Self-disabling Tick so there is no per-frame cost when idle.
 *
 * MPC PARAMETERS DRIVEN (set in the "ShadowProtagonist" MPC asset)
 * ──────────────────────────────────────────────────────────────────
 *   DissolveProgress     — float 0.0–1.0 (0 = full shadow, 1 = fully resolved)
 *   EyeLightIntensity    — float, drives the Niagara eye-glow brightness
 *   EdgeMoteEmissionRate — float, motes emitted per second (from VGameConstants::ShadowMoteEmissionRate)
 *   EdgeMoteFadeDuration — float, per-mote fade time (from VGameConstants::ShadowMoteFadeDuration)
 *
 * USAGE
 * ──────
 * 1. Add this component to BP_Protagonist in Blueprint.
 * 2. Assign ShadowMPC to the "ShadowProtagonist" MPC asset in the component details.
 * 3. Optionally assign ResolveCurve (a UCurveFloat) for eased dissolution.
 *    If ResolveCurve is null, linear interpolation is used as a fallback.
 * 4. Call ResolveFromShadow() when the Quest 3 Elder Bram scene concludes.
 * 5. External systems call PulseEyeLights(Intensity, Duration) as needed.
 *
 * Art direction reference: valdruun_art_direction.md § "The Shadow Protagonist — Technical Spec"
 * Phase 56 — Technical Systems
 */
UCLASS(ClassGroup = "Valdruun", meta = (BlueprintSpawnableComponent))
class VGAME_API UVShadowMaterialController : public UActorComponent
{
    GENERATED_BODY()

public:

    UVShadowMaterialController();

    virtual void BeginPlay() override;

    /**
     * Per-frame update — active ONLY during the shadow resolve transition and
     * during an eye-light pulse fade. Self-disables when both are complete.
     */
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;


    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION
    // Assign in the Blueprint subclass of BP_Protagonist.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The Material Parameter Collection asset that controls the shadow look.
     * Must expose the four scalar parameters: DissolveProgress, EyeLightIntensity,
     * EdgeMoteEmissionRate, EdgeMoteFadeDuration.
     *
     * Assign the "ShadowProtagonist" MPC here in the component defaults or on BP_Protagonist.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shadow Material")
    TObjectPtr<UMaterialParameterCollection> ShadowMPC;

    /**
     * Optional easing curve for the shadow-to-character dissolution.
     * X axis: normalized time 0.0–1.0 (progress through ShadowResolutionDuration).
     * Y axis: DissolveProgress value 0.0–1.0 to set on the MPC.
     *
     * If null, a linear ramp (Y = X) is used as a fallback.
     * Recommended shape: fast start (steep slope at 0), ease to 1.0.
     * See art direction doc: "12 frames, fast start, ease to finish."
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shadow Material")
    TObjectPtr<UCurveFloat> ResolveCurve;


    // ─────────────────────────────────────────────────────────────────────
    // RESOLVE API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin the shadow-to-character dissolution transition.
     *
     * Animates DissolveProgress from 0.0 to 1.0 over ValdruunConstants::ShadowResolutionDuration
     * (0.4 seconds) using ResolveCurve for easing. Also deactivates the Niagara
     * eye-light motes at the end of the transition by ramping EdgeMoteEmissionRate to 0.
     *
     * No-op if the resolve is already in progress or complete.
     *
     * Called by AVProtagonist::ResolveFromShadow() — do NOT call directly if that
     * method exists on the protagonist. Both call paths are safe (bIsResolving guards).
     */
    UFUNCTION(BlueprintCallable, Category = "Shadow Material")
    void ResolveFromShadow();

    /**
     * Returns true once the dissolution transition has completed (DissolveProgress reached 1.0).
     * Blueprint can poll this to know when to play the post-creation dialogue beat.
     */
    UFUNCTION(BlueprintPure, Category = "Shadow Material")
    bool IsShadowResolved() const { return bShadowResolved; }

    /**
     * Called by Blueprint or VProtagonist when a previously triggered OnShadowResolved
     * event has been handled, to prevent duplicate broadcasts on reloads.
     * Fired once the transition completes — blueprint event is in AVProtagonist.
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnShadowResolveComplete);

    /** Broadcast exactly once when DissolveProgress reaches 1.0. */
    UPROPERTY(BlueprintAssignable, Category = "Shadow Material")
    FVOnShadowResolveComplete OnShadowResolveComplete;


    // ─────────────────────────────────────────────────────────────────────
    // EYE LIGHT PULSE API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Trigger an eye-light pulse.
     *
     * Immediately sets EyeLightIntensity to Intensity on the MPC, then fades it
     * back to 0 over Duration seconds (using a linear fade in TickComponent).
     *
     * Callers:
     *   VResonanceDiscComponent — pulses when near a Null Anchor (intensity scales with proximity)
     *   VNullAnchorActor        — pulses on approach
     *
     * If a pulse is already fading, the new call overrides it (snaps to new intensity).
     * This prevents stutter when multiple proximity triggers fire close together.
     *
     * @param Intensity  Peak EyeLightIntensity value (positive float; clamped >= 0).
     * @param Duration   How many seconds the fade-back takes (clamped >= ShadowEyePulseFadeDuration).
     */
    UFUNCTION(BlueprintCallable, Category = "Shadow Material")
    void PulseEyeLights(float Intensity, float Duration);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached world instance of ShadowMPC. Fetched once in BeginPlay. Null if ShadowMPC not set. */
    TObjectPtr<UMaterialParameterCollectionInstance> MPCInstance;

    // ── Resolve transition ─────────────────────────────────────────────

    /** True while the shadow dissolution animation is in progress. */
    bool bIsResolving = false;

    /** True once DissolveProgress has reached 1.0 and the transition is done. */
    bool bShadowResolved = false;

    /**
     * Accumulated time since ResolveFromShadow() was called (seconds).
     * Compared against ValdruunConstants::ShadowResolutionDuration to drive progress.
     */
    float ResolveElapsedTime = 0.0f;

    // ── Eye light pulse ────────────────────────────────────────────────

    /** True while an eye-light pulse fade is in progress. */
    bool bIsPulsing = false;

    /** The peak intensity set at the start of the current pulse. */
    float PulseStartIntensity = 0.0f;

    /** Total fade duration for the current pulse (seconds). */
    float PulseFadeDuration = 0.0f;

    /** Time elapsed since the current pulse started (seconds). */
    float PulseElapsedTime = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Sets a scalar parameter on MPCInstance by name.
     * Safe no-op if MPCInstance is null or the parameter name does not exist.
     *
     * @param ParamName  The parameter name matching the MPC asset's scalar parameter.
     * @param Value      The float value to set.
     */
    void SetMPCScalar(FName ParamName, float Value);

    /**
     * Applies the initial constant parameter values to the MPC:
     *   EdgeMoteEmissionRate = ValdruunConstants::ShadowMoteEmissionRate
     *   EdgeMoteFadeDuration = ValdruunConstants::ShadowMoteFadeDuration
     *   DissolveProgress     = 0.0 (full shadow at start)
     *   EyeLightIntensity    = 0.0
     *
     * Called from BeginPlay() so the shadow look is correct on the first frame
     * before any ResolveFromShadow() call.
     */
    void ApplyInitialMPCValues();

    /**
     * Evaluates the dissolve progress value at a given normalized time (0–1).
     * Returns ResolveCurve->GetFloatValue(NormalizedTime) if a curve is assigned,
     * or NormalizedTime directly (linear) as a fallback.
     *
     * @param NormalizedTime  0.0 = start of transition, 1.0 = end.
     * @return                DissolveProgress value to set on the MPC.
     */
    float EvaluateResolveCurve(float NormalizedTime) const;

    /**
     * Checks whether Tick should remain enabled.
     * Disables component tick when neither a resolve nor a pulse is active.
     * Called at the end of TickComponent() to prevent idle tick overhead.
     */
    void UpdateTickEnabled();
};
