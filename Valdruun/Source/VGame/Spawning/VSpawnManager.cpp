#include "VSpawnManager.h"

// VGameConstants  -  SpawnPlayerExitRadius constant (ValdruunConstants namespace).
#include "VGameConstants.h"

// VSpawnVolume  -  the actor type we register and iterate.
#include "Spawning/VSpawnVolume.h"

// VGameFlowManager  -  we bind to OnChapterTransition and OnFlowStateChanged.
#include "VGameFlowManager.h"

// UE5 subsystem helper.
#include "Engine/GameInstance.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVSpawnManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // ── Bind to VGameFlowManager::OnChapterTransition ──
    // When the story chapter advances, we respawn all OnChapterTransition volumes.
    // This is the GDD-safe respawn trigger  -  no continuous grinding possible.
    UGameInstance* GI = GetGameInstance();
    UVGameFlowManager* FlowMgr = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr;
    if (FlowMgr)
    {
        FlowMgr->OnChapterTransition.AddDynamic(
            this, &UVSpawnManager::HandleChapterTransition);

        FlowMgr->OnFlowStateChanged.AddDynamic(
            this, &UVSpawnManager::HandleFlowStateChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSpawnManager::Initialize  -  VGameFlowManager not found. "
                 "Chapter transition respawning and pre-combat despawning will "
                 "not function automatically. Call TriggerChapterTransitionRespawn() "
                 "and DespawnAllVolumes() manually from Blueprint if needed."));
    }
}

void UVSpawnManager::Deinitialize()
{
    // Unbind delegates before destruction to prevent stale callbacks.
    UGameInstance* GI = GetGameInstance();
    UVGameFlowManager* FlowMgr = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr;
    if (FlowMgr)
    {
        FlowMgr->OnChapterTransition.RemoveDynamic(
            this, &UVSpawnManager::HandleChapterTransition);

        FlowMgr->OnFlowStateChanged.RemoveDynamic(
            this, &UVSpawnManager::HandleFlowStateChanged);
    }

    RegisteredVolumes.Empty();

    Super::Deinitialize();
}


// =============================================================================
// VOLUME REGISTRATION
// =============================================================================

void UVSpawnManager::RegisterVolume(AVSpawnVolume* Volume)
{
    if (!Volume)
    {
        return;
    }

    // Prevent duplicate registration (can happen if BeginPlay fires twice
    // due to level streaming overlap).
    for (const TWeakObjectPtr<AVSpawnVolume>& Existing : RegisteredVolumes)
    {
        if (Existing.Get() == Volume)
        {
            return;  // Already registered
        }
    }

    RegisteredVolumes.Add(Volume);

    UE_LOG(LogTemp, Verbose,
        TEXT("UVSpawnManager::RegisterVolume  -  registered '%s'. Total: %d."),
        *Volume->GetName(), RegisteredVolumes.Num());
}

void UVSpawnManager::UnregisterVolume(AVSpawnVolume* Volume)
{
    if (!Volume)
    {
        return;
    }

    // Remove by pointer comparison. Also prune any other stale entries while
    // we're iterating.
    RegisteredVolumes.RemoveAll([Volume](const TWeakObjectPtr<AVSpawnVolume>& Ref)
    {
        return !Ref.IsValid() || Ref.Get() == Volume;
    });

    UE_LOG(LogTemp, Verbose,
        TEXT("UVSpawnManager::UnregisterVolume  -  unregistered '%s'. Remaining: %d."),
        *Volume->GetName(), RegisteredVolumes.Num());
}


// =============================================================================
// SPAWN CONTROL
// =============================================================================

void UVSpawnManager::SpawnAllEligibleVolumes()
{
    PruneStaleVolumes();

    int32 SpawnedCount = 0;

    for (const TWeakObjectPtr<AVSpawnVolume>& WeakVolume : RegisteredVolumes)
    {
        AVSpawnVolume* Volume = WeakVolume.Get();
        if (!Volume)
        {
            continue;
        }

        // Only populate volumes that have no active enemies yet.
        // This prevents double-spawning if SpawnAllEligibleVolumes is called twice.
        if (Volume->GetActiveEnemyCount() > 0)
        {
            continue;
        }

        // CanSpawnNow() is checked inside SpawnEnemies()  -  we call it here
        // as an early-out to avoid the log noise of entering SpawnEnemies()
        // for volumes that clearly don't qualify.
        if (!Volume->CanSpawnNow())
        {
            continue;
        }

        Volume->SpawnEnemies();
        ++SpawnedCount;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVSpawnManager::SpawnAllEligibleVolumes  -  populated %d of %d volumes."),
        SpawnedCount, RegisteredVolumes.Num());
}

void UVSpawnManager::DespawnAllVolumes()
{
    PruneStaleVolumes();

    for (const TWeakObjectPtr<AVSpawnVolume>& WeakVolume : RegisteredVolumes)
    {
        if (AVSpawnVolume* Volume = WeakVolume.Get())
        {
            // DespawnAll() destroys enemy actors without triggering Die()
            // (no XP/gold awarded for despawned enemies  -  correct behavior for
            // chapter transitions and pre-combat sweep).
            Volume->DespawnAll();
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVSpawnManager::DespawnAllVolumes  -  despawned all volumes (%d total)."),
        RegisteredVolumes.Num());
}

void UVSpawnManager::TriggerChapterTransitionRespawn()
{
    PruneStaleVolumes();

    int32 RespawnedCount = 0;

    for (const TWeakObjectPtr<AVSpawnVolume>& WeakVolume : RegisteredVolumes)
    {
        AVSpawnVolume* Volume = WeakVolume.Get();
        if (!Volume)
        {
            continue;
        }

        // Never respawn permanently defeated volumes  -  this covers all boss zones
        // that have already been cleared, even if their RespawnCondition was not Never.
        if (Volume->IsPermanentlyDefeated())
        {
            continue;
        }

        // Only volumes set to chapter-transition respawn qualify.
        if (Volume->RespawnCondition != EVRespawnCondition::OnChapterTransition)
        {
            continue;
        }

        // Boss zones never respawn, even if tagged OnChapterTransition.
        // GDD rule: boss defeats are permanent story events.
        if (Volume->bIsBossZone)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVSpawnManager::TriggerChapterTransitionRespawn  -  boss zone '%s' "
                     "has RespawnCondition=OnChapterTransition. Boss zones should use "
                     "RespawnCondition=Never. Skipping respawn."),
                *Volume->GetName());
            continue;
        }

        Volume->SpawnEnemies();
        ++RespawnedCount;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVSpawnManager::TriggerChapterTransitionRespawn  -  respawned %d volumes."),
        RespawnedCount);
}

void UVSpawnManager::TriggerPlayerDistanceRespawn(FVector PlayerLocation)
{
    PruneStaleVolumes();

    for (const TWeakObjectPtr<AVSpawnVolume>& WeakVolume : RegisteredVolumes)
    {
        AVSpawnVolume* Volume = WeakVolume.Get();
        if (!Volume)
        {
            continue;
        }

        if (Volume->IsPermanentlyDefeated())
        {
            continue;
        }

        if (Volume->RespawnCondition != EVRespawnCondition::OnPlayerDistance)
        {
            continue;
        }

        // Only respawn if the player is far enough away that the enemies won't
        // appear to "pop in" while still visible.
        const float DistanceSq = FVector::DistSquared(PlayerLocation,
                                                       Volume->GetActorLocation());
        const float ThresholdSq = ValdruunConstants::SpawnPlayerExitRadius
                                  * ValdruunConstants::SpawnPlayerExitRadius;

        if (DistanceSq < ThresholdSq)
        {
            // Player is still nearby  -  don't respawn yet.
            continue;
        }

        // Only respawn if the volume is currently empty (all enemies were killed).
        if (Volume->GetActiveEnemyCount() > 0)
        {
            continue;
        }

        Volume->SpawnEnemies();
    }
}

void UVSpawnManager::NotifyVolumeCleared(AVSpawnVolume* ClearedVolume)
{
    if (!ClearedVolume)
    {
        return;
    }

    // Broadcast to any listeners (VDungeonZone progress, achievements, etc.)
    OnSpawnVolumeCleared.Broadcast(ClearedVolume);
}


// =============================================================================
// QUERY
// =============================================================================

int32 UVSpawnManager::GetTotalActiveEnemyCount() const
{
    int32 Total = 0;

    for (const TWeakObjectPtr<AVSpawnVolume>& WeakVolume : RegisteredVolumes)
    {
        if (const AVSpawnVolume* Volume = WeakVolume.Get())
        {
            Total += Volume->GetActiveEnemyCount();
        }
    }

    return Total;
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVSpawnManager::PruneStaleVolumes()
{
    // Remove entries whose actor has been garbage-collected or destroyed.
    // This keeps RegisteredVolumes clean even when levels are streamed in/out.
    RegisteredVolumes.RemoveAll([](const TWeakObjectPtr<AVSpawnVolume>& Ref)
    {
        return !Ref.IsValid();
    });
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVSpawnManager::HandleChapterTransition(int32 OldChapter, int32 NewChapter)
{
    UE_LOG(LogTemp, Log,
        TEXT("UVSpawnManager::HandleChapterTransition  -  chapter %d → %d. "
             "Despawning all, then triggering chapter respawn."),
        OldChapter, NewChapter);

    // First despawn  -  chapter transition loads a new level.
    // Enemies in the old level will be cleaned up by EndPlay, but volumes that
    // persist across level streams should be cleared explicitly.
    DespawnAllVolumes();

    // Respawn all OnChapterTransition volumes in the new chapter context.
    // (This will be a no-op for volumes that CanSpawnNow() returns false
    // due to chapter gate  -  the new chapter may unlock new enemy variants.)
    TriggerChapterTransitionRespawn();
}

void UVSpawnManager::HandleFlowStateChanged(EVGameFlowState OldState,
                                            EVGameFlowState NewState)
{
    // Despawn all world enemies before entering combat (they shouldn't be active
    // during the battle screen) or before chapter transitions.
    const bool bEnteringCombat         = (NewState == EVGameFlowState::Combat);
    const bool bEnteringChapterChange  = (NewState == EVGameFlowState::ChapterTransition);

    if (bEnteringCombat || bEnteringChapterChange)
    {
        DespawnAllVolumes();
    }
}
