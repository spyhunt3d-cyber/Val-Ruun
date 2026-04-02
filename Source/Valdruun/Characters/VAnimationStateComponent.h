#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"    // EVGameSpeedContext
#include "VAnimationStateComponent.generated.h"


/**
 * UVAnimationStateComponent
 *
 * Actor component that manages animation playback state for characters in Valdruun.
 * Attach to AVBaseCharacter subclasses that have a Spine skeleton component.
 *
 * CURRENT RESPONSIBILITIES
 * ─────────────────────────
 * 1. Game Speed Multiplier (Phase 33 Patch B):
 *    Binds to VGameSpeedManager::OnGameSpeedChanged and updates the Spine skeleton's
 *    TimeScale whenever the Overworld speed context changes.
 *    TimeScale is only applied in the Overworld context — combat animations
 *    play at 1× always (controlled by VCombatComponent turn timing).
 *
 * 2. Animation Event → Sound Dispatch (Phase 14 Patch C integration point):
 *    Phase 14 referenced this component for dispatching Spine event sounds via
 *    VSpineEventSoundMap. The reference is here; dispatch logic will be wired
 *    in Phase 59 Blueprint hookups.
 *
 * SPINE INTEGRATION
 * ─────────────────
 * UE5 does not ship with Spine by default. The Spine runtime adds
 * USpineSkeletonComponent (a SceneComponent). We store a soft reference here
 * to avoid a hard build dependency — Blueprint assigns the component in its
 * BeginPlay by calling SetSpineComponent().
 *
 * DO NOT add a hard #include of Spine headers here. Spine is a plugin that
 * may not be installed in every build configuration.
 *
 * GDD reference: § 3.1 — ATB+ System (animation pace during combat)
 * Phase 33 Patch B — Game Speed Multiplier System
 * Phase 14 Patch C — Spine Event Sound Map (future hookup)
 */
UCLASS(ClassGroup = "Characters", meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVAnimationStateComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVAnimationStateComponent();

protected:

    /**
     * Caches VGameSpeedManager and binds HandleGameSpeedChanged so this component
     * immediately reflects any speed changes.
     */
    virtual void BeginPlay() override;

    /**
     * Unbinds the game speed delegate to prevent stale callbacks after the actor ends.
     */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // SPINE COMPONENT REFERENCE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Sets the Spine skeleton component that this component drives.
     *
     * Blueprint calls this in its BeginPlay after the Spine component is
     * available (Spine components are created in the Blueprint constructor,
     * not in C++ — we cannot cache them at C++ BeginPlay time).
     *
     * @param InSpineComponent  The USpineSkeletonComponent to drive.
     *                          Pass nullptr to disconnect.
     */
    UFUNCTION(BlueprintCallable, Category = "Animation State")
    void SetSpineComponent(UActorComponent* InSpineComponent);

    /**
     * Returns the currently assigned Spine component.
     * Blueprint uses this to read the component for additional queries.
     */
    UFUNCTION(BlueprintPure, Category = "Animation State")
    UActorComponent* GetSpineComponent() const { return CachedSpineComponent.Get(); }


    // ─────────────────────────────────────────────────────────────────────
    // TIME SCALE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current animation time scale applied to the Spine component.
     * 1.0 = normal speed. Above 1.0 = faster (Overworld speed setting).
     * Always 1.0 during locked moments (boss phase, Burst Phase, True Ending).
     */
    UFUNCTION(BlueprintPure, Category = "Animation State")
    float GetCurrentTimeScale() const { return CurrentTimeScale; }

    /**
     * Manually override the animation time scale.
     * Overridden automatically by VGameSpeedManager::OnGameSpeedChanged for
     * the Overworld context — this manual setter is for one-off skill animations
     * or special ability effects that need a custom rate.
     *
     * Call ApplySpeedManagerTimeScale() to restore the manager-driven value.
     *
     * @param NewTimeScale  Target time scale (0.0–5.0 are reasonable values).
     */
    UFUNCTION(BlueprintCallable, Category = "Animation State")
    void SetTimeScaleOverride(float NewTimeScale);

    /**
     * Restore the Spine time scale to whatever VGameSpeedManager currently says
     * for the Overworld context. Call this after a SetTimeScaleOverride to clean up.
     */
    UFUNCTION(BlueprintCallable, Category = "Animation State")
    void ApplySpeedManagerTimeScale();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the time scale changes (from speed manager update or manual override).
     * Blueprint calls SetTimeScale(NewTimeScale) on the USpineSkeletonComponent.
     *
     * @param NewTimeScale  The new animation playback rate.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Animation State")
    void OnTimeScaleChanged(float NewTimeScale);


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Weak pointer to the Spine component set by Blueprint via SetSpineComponent(). */
    TWeakObjectPtr<UActorComponent> CachedSpineComponent;

    /** Current time scale applied to the Spine component. Cached for GetCurrentTimeScale(). */
    float CurrentTimeScale = 1.0f;


    // ─────────────────────────────────────────────────────────────────────
    // HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VGameSpeedManager::OnGameSpeedChanged.
     * Updates CurrentTimeScale and fires OnTimeScaleChanged only when the
     * Overworld context fires — other contexts do not affect animation rate.
     *
     * @param Context          Which speed context changed.
     * @param NewMultiplier    The new effective multiplier for that context.
     */
    UFUNCTION()
    void HandleGameSpeedChanged(EVGameSpeedContext Context, float NewMultiplier);

    /**
     * Applies a new time scale: sets CurrentTimeScale and fires OnTimeScaleChanged.
     * All time scale changes route through this function to keep the logic in one place.
     *
     * @param NewTimeScale  The time scale to apply.
     */
    void ApplyTimeScale(float NewTimeScale);
};
