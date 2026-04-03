#include "VAnimationStateComponent.h"

#include "Core/VGameSpeedManager.h"
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVAnimationStateComponent::UVAnimationStateComponent()
{
    // No per-frame work needed  -  speed changes are driven by delegates, not Tick.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVAnimationStateComponent::BeginPlay()
{
    Super::BeginPlay();

    // Cache VGameSpeedManager and bind the speed-changed delegate.
    // We need the Overworld speed from the very first frame so characters moving
    // immediately after level load animate at the correct rate.
    AActor* Owner = GetOwner();
    if (!Owner)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VAnimationStateComponent::BeginPlay  -  GetOwner() returned null. "
                    "Game speed binding skipped."));
        return;
    }

    UGameInstance* GI = Owner->GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VAnimationStateComponent [%s]: BeginPlay  -  no GameInstance. "
                    "Game speed binding skipped. TimeScale defaults to 1.0."),
               *Owner->GetName());
        return;
    }

    UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
    if (!SpeedMgr)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VAnimationStateComponent [%s]: BeginPlay  -  VGameSpeedManager not found. "
                    "TimeScale defaults to 1.0."),
               *Owner->GetName());
        return;
    }

    SpeedMgr->OnGameSpeedChanged.AddDynamic(
        this, &UVAnimationStateComponent::HandleGameSpeedChanged);

    // Apply the current overworld speed immediately so the skeleton starts
    // at the correct rate even before any OnGameSpeedChanged event fires.
    ApplyTimeScale(SpeedMgr->GetEffectiveMultiplier(EVGameSpeedContext::Overworld));
}

void UVAnimationStateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Unbind to prevent callbacks on a destroyed component.
    AActor* Owner = GetOwner();
    if (Owner)
    {
        UGameInstance* GI = Owner->GetGameInstance();
        if (GI)
        {
            UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
            if (SpeedMgr)
            {
                SpeedMgr->OnGameSpeedChanged.RemoveDynamic(
                    this, &UVAnimationStateComponent::HandleGameSpeedChanged);
            }
        }
    }

    Super::EndPlay(EndPlayReason);
}


// =============================================================================
// SPINE COMPONENT REFERENCE
// =============================================================================

void UVAnimationStateComponent::SetSpineComponent(UActorComponent* InSpineComponent)
{
    CachedSpineComponent = InSpineComponent;

    if (!InSpineComponent)
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VAnimationStateComponent [%s]: SetSpineComponent  -  null passed. "
                    "Spine component disconnected."),
               *GetOwner()->GetName());
        return;
    }

    // Apply the current time scale immediately so the Spine skeleton
    // starts at the right rate on first SetSpineComponent call.
    ApplyTimeScale(CurrentTimeScale);
}


// =============================================================================
// TIME SCALE
// =============================================================================

void UVAnimationStateComponent::SetTimeScaleOverride(float NewTimeScale)
{
    // Clamp to a sane range  -  Spine does not handle negative time scales.
    const float Clamped = FMath::Clamp(NewTimeScale, 0.0f, 10.0f);
    ApplyTimeScale(Clamped);
}

void UVAnimationStateComponent::ApplySpeedManagerTimeScale()
{
    // Re-read the current Overworld effective multiplier and apply it.
    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    UGameInstance* GI = Owner->GetGameInstance();
    if (!GI)
    {
        return;
    }

    UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
    if (!SpeedMgr)
    {
        return;
    }

    ApplyTimeScale(SpeedMgr->GetEffectiveMultiplier(EVGameSpeedContext::Overworld));
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVAnimationStateComponent::HandleGameSpeedChanged(
    EVGameSpeedContext Context, float NewMultiplier)
{
    // Only the Overworld context drives animation rate.
    // Combat animations are always 1×  -  turn timing is controlled by
    // VGameSpeedManager::GetTurnTransitionDelay() / GetEnemyActionDelay().
    if (Context != EVGameSpeedContext::Overworld)
    {
        return;
    }

    ApplyTimeScale(NewMultiplier);
}

void UVAnimationStateComponent::ApplyTimeScale(float NewTimeScale)
{
    // Cache the new scale regardless of whether the Spine component is set  - 
    // SetSpineComponent() reads CurrentTimeScale on assignment.
    CurrentTimeScale = NewTimeScale;

    // Fire the Blueprint implementable event so the Blueprint subclass can call
    // USpineSkeletonComponent::SetTimeScale(NewTimeScale) on its Spine component.
    // C++ cannot call Spine methods directly without a plugin dependency.
    OnTimeScaleChanged(NewTimeScale);
}
