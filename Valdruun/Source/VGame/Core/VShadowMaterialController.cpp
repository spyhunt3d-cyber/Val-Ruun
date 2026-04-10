#include "VShadowMaterialController.h"
#include "VGameConstants.h"

// UE material parameter collection API.
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

// Curve float asset for eased dissolution.
#include "Curves/CurveFloat.h"

// Engine/World required for GetParameterCollectionInstance().
#include "Engine/World.h"


// MPC parameter names — must match the scalar parameter names in the
// "ShadowProtagonist" Material Parameter Collection asset exactly.
static const FName MPC_DissolveProgress     = TEXT("DissolveProgress");
static const FName MPC_EyeLightIntensity    = TEXT("EyeLightIntensity");
static const FName MPC_EdgeMoteEmissionRate = TEXT("EdgeMoteEmissionRate");
static const FName MPC_EdgeMoteFadeDuration = TEXT("EdgeMoteFadeDuration");


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVShadowMaterialController::UVShadowMaterialController()
{
    // Tick is disabled at construction and re-enabled only when there is active
    // animation work to do (resolve or eye-pulse). This avoids per-frame cost
    // during the vast majority of gameplay when the shadow is already resolved
    // and no pulse is running.
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVShadowMaterialController::BeginPlay()
{
    Super::BeginPlay();

    // Cache the per-world MPC instance so SetMPCScalar() doesn't fetch it every frame.
    if (ShadowMPC && GetWorld())
    {
        MPCInstance = GetWorld()->GetParameterCollectionInstance(ShadowMPC);
    }

    if (!MPCInstance)
    {
        UE_LOG(LogTemp, Warning, TEXT("VShadowMaterialController::BeginPlay — "
            "ShadowMPC is null or no UWorld. Shadow material parameters will not drive correctly. "
            "Assign the 'ShadowProtagonist' MPC to this component."));
    }

    // Set the initial constant parameter values on the MPC so the shadow
    // looks correct on the very first frame.
    ApplyInitialMPCValues();
}

void UVShadowMaterialController::TickComponent(float DeltaTime, ELevelTick TickType,
                                               FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // ── Shadow resolve tick ────────────────────────────────────────────────
    if (bIsResolving)
    {
        ResolveElapsedTime += DeltaTime;

        // Compute how far through the transition we are (0.0–1.0).
        const float TotalDuration  = ValdruunConstants::ShadowResolutionDuration;
        const float NormalizedTime = FMath::Clamp(ResolveElapsedTime / TotalDuration, 0.0f, 1.0f);

        // Evaluate via curve (or linear fallback) to get the eased DissolveProgress.
        const float DissolveValue = EvaluateResolveCurve(NormalizedTime);
        SetMPCScalar(MPC_DissolveProgress, DissolveValue);

        // Also ramp down edge mote emission as the shadow dissolves so the protagonist
        // gradually loses their dark mote particles as they "become real."
        const float MoteRate = ValdruunConstants::ShadowMoteEmissionRate * (1.0f - NormalizedTime);
        SetMPCScalar(MPC_EdgeMoteEmissionRate, MoteRate);

        // Check for transition completion.
        if (NormalizedTime >= 1.0f)
        {
            bIsResolving    = false;
            bShadowResolved = true;

            // Clamp final values to exactly 1.0 / 0.0 to avoid floating-point drift.
            SetMPCScalar(MPC_DissolveProgress,     1.0f);
            SetMPCScalar(MPC_EdgeMoteEmissionRate, 0.0f);

            // Notify listeners (AVProtagonist::OnShadowResolved BP event, UI systems, etc.).
            OnShadowResolveComplete.Broadcast();
        }
    }

    // ── Eye-light pulse fade tick ──────────────────────────────────────────
    if (bIsPulsing)
    {
        PulseElapsedTime += DeltaTime;

        // Linearly fade EyeLightIntensity from PulseStartIntensity back to 0.
        const float NormalizedFade = FMath::Clamp(PulseElapsedTime / PulseFadeDuration, 0.0f, 1.0f);
        const float CurrentIntensity = FMath::Lerp(PulseStartIntensity, 0.0f, NormalizedFade);
        SetMPCScalar(MPC_EyeLightIntensity, CurrentIntensity);

        if (NormalizedFade >= 1.0f)
        {
            bIsPulsing = false;
            SetMPCScalar(MPC_EyeLightIntensity, 0.0f);
        }
    }

    // Re-evaluate whether we need to keep ticking.
    UpdateTickEnabled();
}


// =============================================================================
// RESOLVE API
// =============================================================================

void UVShadowMaterialController::ResolveFromShadow()
{
    if (bIsResolving || bShadowResolved)
    {
        // Already resolving or already done — no-op. The shadow cannot be re-applied.
        return;
    }

    bIsResolving       = true;
    ResolveElapsedTime = 0.0f;

    // Enable tick so the resolve animation can run frame-by-frame.
    SetComponentTickEnabled(true);

    UE_LOG(LogTemp, Log, TEXT("VShadowMaterialController: Shadow resolve started (%.2fs transition)."),
        ValdruunConstants::ShadowResolutionDuration);
}


// =============================================================================
// EYE LIGHT PULSE API
// =============================================================================

void UVShadowMaterialController::PulseEyeLights(float Intensity, float Duration)
{
    // Clamp inputs to safe ranges — negative intensity or zero duration would look wrong.
    const float SafeIntensity = FMath::Max(0.0f, Intensity);
    const float SafeDuration  = FMath::Max(ValdruunConstants::ShadowEyePulseFadeDuration, Duration);

    // Snap to the new pulse immediately (overrides any in-progress fade).
    PulseStartIntensity = SafeIntensity;
    PulseFadeDuration   = SafeDuration;
    PulseElapsedTime    = 0.0f;
    bIsPulsing          = true;

    // Apply the peak intensity right away so there is no one-frame delay.
    SetMPCScalar(MPC_EyeLightIntensity, SafeIntensity);

    // Ensure tick is running so the fade can execute.
    SetComponentTickEnabled(true);
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVShadowMaterialController::SetMPCScalar(FName ParamName, float Value)
{
    if (!MPCInstance)
    {
        // MPCInstance may be null if BeginPlay hasn't run yet or ShadowMPC was not assigned.
        return;
    }

    // SetScalarParameterValue returns false if the parameter name does not exist in the MPC.
    // Log once in development; not every frame (avoiding log spam).
    const bool bSuccess = MPCInstance->SetScalarParameterValue(ParamName, Value);
    if (!bSuccess)
    {
        UE_LOG(LogTemp, Warning, TEXT("VShadowMaterialController::SetMPCScalar — "
            "parameter '%s' not found in MPC '%s'. Verify the MPC asset has this scalar parameter."),
            *ParamName.ToString(),
            ShadowMPC ? *ShadowMPC->GetName() : TEXT("<null>"));
    }
}

void UVShadowMaterialController::ApplyInitialMPCValues()
{
    // Set all shadow parameters to their initial states before any resolve has occurred.

    // Shadow is fully on at the start — protagonist appears as a dark silhouette.
    SetMPCScalar(MPC_DissolveProgress, 0.0f);

    // Eye lights are off until a pulse is triggered.
    SetMPCScalar(MPC_EyeLightIntensity, 0.0f);

    // Edge motes emit at the configured rate from VGameConstants.
    SetMPCScalar(MPC_EdgeMoteEmissionRate, ValdruunConstants::ShadowMoteEmissionRate);

    // Per-mote fade duration from VGameConstants (0.3s per art direction spec).
    SetMPCScalar(MPC_EdgeMoteFadeDuration, ValdruunConstants::ShadowMoteFadeDuration);
}

float UVShadowMaterialController::EvaluateResolveCurve(float NormalizedTime) const
{
    if (ResolveCurve)
    {
        // Use the designer-supplied curve for eased dissolution.
        // The curve's X range should be 0.0–1.0 and Y range 0.0–1.0.
        return FMath::Clamp(ResolveCurve->GetFloatValue(NormalizedTime), 0.0f, 1.0f);
    }

    // Linear fallback when no curve is assigned.
    // Still produces a correct dissolve — just without the "fast start, ease to finish" feel.
    return NormalizedTime;
}

void UVShadowMaterialController::UpdateTickEnabled()
{
    // Keep tick enabled as long as either animation is still running.
    // Once both are idle, disable it to save the per-frame call overhead.
    const bool bNeedsTick = bIsResolving || bIsPulsing;
    if (!bNeedsTick)
    {
        SetComponentTickEnabled(false);
    }
}
