// VHitFeedbackComponent.cpp
//
// Implementation of the per-character hit flash and camera shake component.
//
// TIMER DESIGN
// ─────────────
// A single repeating FTimerHandle (FlashTimerHandle) ticks at
// ValdruunConstants::HitFlashTickInterval (0.033 s ≈ 30 fps).  Each tick
// advances FlashElapsed and updates the "HitFlashIntensity" scalar.
//
// When FlashElapsed >= ActiveFlashDuration the timer clears itself,
// the material resets to 0.0, and OnHitFlashEnded / OnHitFeedbackEnded() fire.
//
// Phase 103 — Hit Feedback & Damage Numbers

#include "Combat/VHitFeedbackComponent.h"

#include "VGameConstants.h"             // HitFlash* constants
#include "Camera/VCameraManager.h"      // camera shake trigger
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"               // TActorIterator for CameraManager lookup


// Use the ValdruunConstants namespace throughout this file.
using namespace ValdruunConstants;


// =============================================================================
// CONSTRUCTION
// =============================================================================

UVHitFeedbackComponent::UVHitFeedbackComponent()
{
    // Tick is disabled — all timing is FTimerHandle driven.
    // This is important in combat where dozens of components could be ticking.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// PUBLIC ENTRY POINT
// =============================================================================

void UVHitFeedbackComponent::TriggerHitFlash(EVHitType HitType)
{
    // Ignore no-damage hits.
    if (HitType == EVHitType::None)
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // If a flash is already running, cancel it cleanly so material does not
    // get stuck mid-lerp when a chain attack hits the same target quickly.
    if (FlashTimerHandle.IsValid())
    {
        World->GetTimerManager().ClearTimer(FlashTimerHandle);
    }

    // Store state for the new flash sequence.
    ActiveHitType      = HitType;
    ActiveFlashDuration = GetFlashDurationForType(HitType);
    FlashElapsed        = 0.0f;

    // Set material to full intensity immediately so the very first frame looks
    // correct even before the first tick fires.
    if (HitFlashMaterialInstance)
    {
        HitFlashMaterialInstance->SetScalarParameterValue(
            TEXT("HitFlashIntensity"), 1.0f);
    }

    // Start the repeating tick timer.
    World->GetTimerManager().SetTimer(
        FlashTimerHandle,
        this,
        &UVHitFeedbackComponent::OnFlashTick,
        HitFlashTickInterval,   // defined in VGameConstants
        true                    // repeating
    );

    // Trigger camera shake if this component is on the protagonist.
    if (bTriggerCameraShake)
    {
        TriggerCameraShake(HitType);
    }

    // Fire Blueprint event and delegate so portrait overlays and SFX respond.
    OnHitFeedbackStarted(HitType);
    OnHitFlashStarted.Broadcast(HitType);
}

void UVHitFeedbackComponent::CancelHitFlash()
{
    UWorld* World = GetWorld();
    if (World && FlashTimerHandle.IsValid())
    {
        World->GetTimerManager().ClearTimer(FlashTimerHandle);
    }

    ResetFlashMaterial();
    ActiveHitType       = EVHitType::None;
    FlashElapsed        = 0.0f;
    ActiveFlashDuration = 0.0f;
    // NOTE: delegates are NOT fired — cancel is silent (used on death).
}


// =============================================================================
// PRIVATE TIMER CALLBACK
// =============================================================================

void UVHitFeedbackComponent::OnFlashTick()
{
    FlashElapsed += HitFlashTickInterval;

    if (FlashElapsed >= ActiveFlashDuration)
    {
        // Flash sequence complete — clean up and notify listeners.
        UWorld* World = GetWorld();
        if (World)
        {
            World->GetTimerManager().ClearTimer(FlashTimerHandle);
        }

        ResetFlashMaterial();

        ActiveHitType       = EVHitType::None;
        FlashElapsed        = 0.0f;
        ActiveFlashDuration = 0.0f;

        OnHitFeedbackEnded();
        OnHitFlashEnded.Broadcast();
        return;
    }

    // Linearly lerp intensity from 1.0 → 0.0 over the flash duration.
    // A linear fade looks snappier than a smooth curve for hit feedback.
    float Progress  = FlashElapsed / ActiveFlashDuration;     // 0.0 → 1.0
    float Intensity = 1.0f - Progress;                        // 1.0 → 0.0

    if (HitFlashMaterialInstance)
    {
        HitFlashMaterialInstance->SetScalarParameterValue(
            TEXT("HitFlashIntensity"), Intensity);
    }
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

float UVHitFeedbackComponent::GetFlashDurationForType(EVHitType HitType)
{
    // Different hit types use different flash lengths:
    //   Normal / Resisted → short flash (quick read, not distracting)
    //   Weakness / Critical → medium flash (emphasises the hit quality)
    //   WeaknessCrit / Stagger → long flash (impactful moment beat)
    switch (HitType)
    {
    case EVHitType::Normal:       return HitFlashDurationNormal;
    case EVHitType::Weakness:     return HitFlashDurationWeakness;
    case EVHitType::Critical:     return HitFlashDurationCritical;
    case EVHitType::WeaknessCrit: return HitFlashDurationWeaknessCrit;
    case EVHitType::Resisted:     return HitFlashDurationResisted;
    case EVHitType::Stagger:      return HitFlashDurationStagger;
    default:                      return HitFlashDurationNormal;
    }
}

void UVHitFeedbackComponent::TriggerCameraShake(EVHitType HitType)
{
    // VCameraManager has two shake tiers for hits:
    //   Stagger          → NotifyStaggerOccurred()    — medium shake
    //   Everything else  → NotifyHeavyAttackLanded()  — light shake
    // Uses TActorIterator because VHitFeedbackComponent has no stored reference
    // to VCameraManager — keeping the coupling minimal.
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    for (TActorIterator<AVCameraManager> It(World); It; ++It)
    {
        if (HitType == EVHitType::Stagger)
        {
            (*It)->NotifyStaggerOccurred();
        }
        else
        {
            (*It)->NotifyHeavyAttackLanded();
        }
        break; // There is only ever one VCameraManager in the level.
    }
}

void UVHitFeedbackComponent::ResetFlashMaterial()
{
    if (HitFlashMaterialInstance)
    {
        HitFlashMaterialInstance->SetScalarParameterValue(
            TEXT("HitFlashIntensity"), 0.0f);
    }
}
