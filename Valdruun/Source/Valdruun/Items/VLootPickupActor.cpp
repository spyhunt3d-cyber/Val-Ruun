#include "VLootPickupActor.h"

// VGameConstants  -  LootPickupAutoCollectSeconds.
#include "VGameConstants.h"

// UE5 helpers.
#include "Engine/World.h"
#include "TimerManager.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVLootPickupActor::AVLootPickupActor()
{
    // No per-frame tick needed  -  all timer-driven.
    PrimaryActorTick.bCanEverTick = false;

    // Pickup actor has no root component by default  -  Blueprint adds the
    // Niagara particle component and any collision sphere as needed.
    // We don't force a default scene component here to keep it flexible.
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void AVLootPickupActor::BeginPlay()
{
    Super::BeginPlay();

    // InitializeFromLootResult() is called by VLootManager immediately after
    // SpawnActor()  -  if it hasn't been called by the time BeginPlay fires,
    // that indicates a setup error on the call site.
    // The actor still lives; it just won't have a valid LootResult.
    if (LootResult.EnemyID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVLootPickupActor::BeginPlay  -  InitializeFromLootResult() was not called "
                 "before BeginPlay. VLootManager should call it immediately after SpawnActor()."));
    }
}

void AVLootPickupActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Clear the timer if the actor is destroyed before it fires (level unload, etc.).
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(AutoCollectTimerHandle);
    }

    Super::EndPlay(EndPlayReason);
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void AVLootPickupActor::InitializeFromLootResult(const FVLootResult& InResult)
{
    // Store the result for Blueprint queries and visual setup.
    LootResult = InResult;

    // Fire the Blueprint event so it can configure the orb material.
    // Blueprint reads HasItemDrops() and HasUnveiledMarks() to pick colors.
    OnPickupInitialized(LootResult);

    // Start the auto-collect countdown.
    // After LootPickupAutoCollectSeconds, the orb flies to the HUD and disappears.
    UWorld* World = GetWorld();
    if (World)
    {
        World->GetTimerManager().SetTimer(
            AutoCollectTimerHandle,
            this,
            &AVLootPickupActor::HandleAutoCollectTimer,
            ValdruunConstants::LootPickupAutoCollectSeconds,
            /*bLoop=*/ false);
    }
    else
    {
        // No world  -  fire immediately so the actor doesn't linger forever.
        UE_LOG(LogTemp, Warning,
            TEXT("AVLootPickupActor::InitializeFromLootResult  -  no valid World. "
                 "Firing OnPickupVisualComplete immediately."));
        OnPickupVisualComplete();
    }
}


// =============================================================================
// INTERNAL TIMER
// =============================================================================

void AVLootPickupActor::HandleAutoCollectTimer()
{
    // The auto-collect delay has elapsed.
    // Fire the Blueprint event  -  Blueprint plays the fly-to-HUD animation
    // and calls Destroy() when the animation ends.
    OnPickupVisualComplete();

    UE_LOG(LogTemp, Verbose,
        TEXT("AVLootPickupActor::HandleAutoCollectTimer  -  auto-collect triggered for '%s' loot."),
        *LootResult.EnemyID.ToString());
}
