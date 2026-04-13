// VTraversalManager.cpp
// Phase 80 — Guided Traversal System

#include "World/VTraversalManager.h"
#include "World/VTraversalPath.h"
#include "Characters/VProtagonist.h"
#include "Characters/VHalfRaceComponent.h"
#include "Core/VGameEventDispatcher.h"
#include "World/VZoneManager.h"
#include "VGameConstants.h"
#include "Engine/World.h"
#include "TimerManager.h"

// ---------------------------------------------------------------------------
// UGameInstanceSubsystem
// ---------------------------------------------------------------------------

void UVTraversalManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to world events that should cancel an in-progress traversal.
    // UFUNCTION() is required on handlers for AddDynamic — UE5 uses reflection
    // to locate them, so the compiler alone cannot validate the binding.
    UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
    if (Dispatcher)
    {
        Dispatcher->OnZoneTransitioned.AddDynamic(this, &UVTraversalManager::HandleZoneTransitioned);
        Dispatcher->OnCombatStarted.AddDynamic(this, &UVTraversalManager::HandleCombatStarted);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VTraversalManager: UVGameEventDispatcher not found — "
            "traversals will not auto-cancel on zone transition or combat."));
    }
}

void UVTraversalManager::Deinitialize()
{
    // Unbind before the subsystem is destroyed to avoid dangling delegate entries.
    UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
    if (Dispatcher)
    {
        Dispatcher->OnZoneTransitioned.RemoveDynamic(this, &UVTraversalManager::HandleZoneTransitioned);
        Dispatcher->OnCombatStarted.RemoveDynamic(this, &UVTraversalManager::HandleCombatStarted);
    }

    Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// StartTraversal
// ---------------------------------------------------------------------------

bool UVTraversalManager::StartTraversal(AVTraversalPath* Path, AVProtagonist* Protagonist)
{
    // Guard: already traversing — log and refuse, never overwrite active state.
    if (bIsTraversing)
    {
        UE_LOG(LogTemp, Warning, TEXT("VTraversalManager: StartTraversal called while already "
            "traversing. Call CancelTraversal() first."));
        return false;
    }

    if (!IsValid(Path))
    {
        UE_LOG(LogTemp, Error, TEXT("VTraversalManager: StartTraversal called with null/invalid Path."));
        return false;
    }

    if (!IsValid(Protagonist))
    {
        UE_LOG(LogTemp, Error, TEXT("VTraversalManager: StartTraversal called with null/invalid Protagonist."));
        return false;
    }

    // Cache state.
    ActivePath        = Path;
    ActiveProtagonist = Protagonist;
    TraversalProgress = 0.0f;
    CurrentPathType   = Path->PathType;
    bIsTraversing     = true;

    // Apply passive bonuses to get the real duration the protagonist will experience.
    EffectiveDuration = ResolveEffectiveDuration(Path, Protagonist);

    // Notify VGameEventDispatcher so VBlueprintQueryLibrary::IsTraversing() returns true
    // and animation state component switches to the correct traversal state.
    UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
    if (Dispatcher)
    {
        Dispatcher->BroadcastTraversalStarted(Path->PathType);
    }

    // Fire delegates — Blueprint locks input, plays start SFX, begins anim blend.
    OnTraversalStarted.Broadcast(Path->PathType, EffectiveDuration);

    UE_LOG(LogTemp, Log, TEXT("VTraversalManager: Traversal started — Type=%d, Duration=%.2f"),
        static_cast<int32>(Path->PathType), EffectiveDuration);

    return true;
}

// ---------------------------------------------------------------------------
// TickTraversal — called by AVProtagonist::Tick()
// ---------------------------------------------------------------------------

void UVTraversalManager::TickTraversal(float DeltaTime)
{
    // Early out if not traversing — zero overhead while idle.
    if (!bIsTraversing)
    {
        return;
    }

    // Validate refs — they are TWeakObjectPtr so we must check each tick.
    // If either was GC'd during traversal, cancel gracefully.
    if (!ActivePath.IsValid() || !ActiveProtagonist.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VTraversalManager: Active path or protagonist was "
            "garbage collected mid-traversal. Cancelling."));
        CancelTraversal();
        return;
    }

    // Advance normalized progress.
    // EffectiveDuration is guaranteed > 0 because ResolveEffectiveDuration clamps it.
    TraversalProgress += DeltaTime / EffectiveDuration;

    if (TraversalProgress >= 1.0f)
    {
        // Reached or passed the end — clamp and complete.
        TraversalProgress = 1.0f;
        CompleteTraversal();
        return;
    }

    // Move protagonist to the spline position for this frame's progress.
    const FVector NewPosition = ActivePath->GetPositionAtProgress(TraversalProgress);
    ActiveProtagonist->SetActorLocation(NewPosition, false, nullptr, ETeleportType::TeleportPhysics);

    // Broadcast for Blueprint camera and UI (fires every frame — keep handlers lightweight).
    OnTraversalProgressTick.Broadcast(TraversalProgress);
}

// ---------------------------------------------------------------------------
// CompleteTraversal — private, called when progress reaches 1.0
// ---------------------------------------------------------------------------

void UVTraversalManager::CompleteTraversal()
{
    // Capture destination info before clearing state.
    const FName DestinationZoneID = ActivePath.IsValid() ? ActivePath->DestinationZoneID : NAME_None;
    const FVector ArrivalPos       = ActivePath.IsValid() ? ActivePath->ArrivalPosition : FVector::ZeroVector;

    // Snap protagonist to exact arrival position.
    if (ActiveProtagonist.IsValid() && !ArrivalPos.IsZero())
    {
        ActiveProtagonist->SetActorLocation(ArrivalPos, false, nullptr, ETeleportType::TeleportPhysics);
    }

    // Clear traversal state BEFORE broadcasting — handlers may start a new traversal.
    bIsTraversing     = false;
    TraversalProgress = 0.0f;
    CurrentPathType   = EVTraversalPathType::Standard;
    ActivePath.Reset();
    ActiveProtagonist.Reset();

    // Notify dispatcher so VBlueprintQueryLibrary::IsTraversing() returns false again
    // and animation state component returns to ground locomotion.
    UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
    if (Dispatcher)
    {
        Dispatcher->BroadcastTraversalCompleted();
    }

    // Fire completion delegate — Blueprint re-enables input, plays arrival anim.
    OnTraversalCompleted.Broadcast(DestinationZoneID);

    // Trigger zone transition if the path leads to a different zone.
    if (!DestinationZoneID.IsNone())
    {
        UVZoneManager* ZoneManager = GetGameInstance()->GetSubsystem<UVZoneManager>();
        if (ZoneManager)
        {
            ZoneManager->TransitionToZone(DestinationZoneID);
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("VTraversalManager: CompleteTraversal — could not find "
                "UVZoneManager to trigger transition to zone '%s'."), *DestinationZoneID.ToString());
        }
    }

    UE_LOG(LogTemp, Log, TEXT("VTraversalManager: Traversal completed. Destination='%s'"),
        *DestinationZoneID.ToString());
}

// ---------------------------------------------------------------------------
// CancelTraversal
// ---------------------------------------------------------------------------

void UVTraversalManager::CancelTraversal()
{
    if (!bIsTraversing)
    {
        return; // No-op when idle — safe to call defensively.
    }

    // Clear state before broadcasts.
    bIsTraversing     = false;
    TraversalProgress = 0.0f;
    CurrentPathType   = EVTraversalPathType::Standard;
    ActivePath.Reset();
    ActiveProtagonist.Reset();

    // Notify dispatcher so traversal state clears.
    UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
    if (Dispatcher)
    {
        Dispatcher->BroadcastTraversalCompleted(); // Re-uses "completed" signal — traversal is done.
    }

    OnTraversalCancelled.Broadcast();

    UE_LOG(LogTemp, Log, TEXT("VTraversalManager: Traversal cancelled."));
}

// ---------------------------------------------------------------------------
// ResolveEffectiveDuration — private
// ---------------------------------------------------------------------------

float UVTraversalManager::ResolveEffectiveDuration(AVTraversalPath* Path, AVProtagonist* Protagonist) const
{
    // Start with the designer-authored base duration.
    float Duration = FMath::Max(Path->TraversalDuration, 0.1f); // Floor at 0.1s — never divide by zero.

    // Apply Galeborn passive if this is a wind-eligible path type.
    if (Path->IsGalbornBonusPath())
    {
        UVHalfRaceComponent* HalfRaceComp = Protagonist->FindComponentByClass<UVHalfRaceComponent>();
        if (HalfRaceComp && HalfRaceComp->IsGalebornActive())
        {
            // Faster = shorter duration: Duration / GalbornBonusSpeed
            // GalbornBonusSpeed = 1.3f → traversal takes 1/1.3 ≈ 77% of base time.
            const float BonusSpeed = FMath::Max(Path->GalbornBonusSpeed, 1.0f);
            Duration /= BonusSpeed;
        }
    }

    return Duration;
}

// ---------------------------------------------------------------------------
// Delegate handlers
// ---------------------------------------------------------------------------

void UVTraversalManager::HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID)
{
    // Zone change means the world has loaded a new level — any in-progress
    // traversal is invalid because the spline actor may no longer exist.
    CancelTraversal();
}

void UVTraversalManager::HandleCombatStarted(FName FirstEnemyID, bool bIsBossEncounter)
{
    // Combat seizes control of the protagonist — traversal cannot continue.
    CancelTraversal();
}
