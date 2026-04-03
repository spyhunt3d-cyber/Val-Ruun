#include "VSpawnVolume.h"

// Components.
#include "Components/BoxComponent.h"

// Enemy actor classes  -  we forward-declare in the header; full include needed here
// because we call methods and cast to these types.
#include "AI/VEnemyCharacter.h"
#include "AI/VBossCharacter.h"
#include "AI/VEnemyData.h"

// The protagonist  -  we check OtherActor with Cast<> to detect player contact.
#include "Characters/VProtagonist.h"

// Subsystems we query during spawn condition checks and encounter initiation.
#include "Spawning/VSpawnManager.h"
#include "Spawning/VEncounterManager.h"
#include "World/VDifficultySubsystem.h"
#include "World/VTimeSubsystem.h"
#include "World/VLeyLineSubsystem.h"
#include "Quests/VQuestManager.h"

// UE5 primitives and math.
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Math/UnrealMathUtility.h"

// Constants  -  ValdruunConstants namespace.
#include "VGameConstants.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVSpawnVolume::AVSpawnVolume()
{
    // No ticking needed  -  this actor is entirely event-driven.
    // Spawning is triggered by VSpawnManager, not by per-frame updates.
    PrimaryActorTick.bCanEverTick = false;

    // ── SpawnZone box component ──
    // Root component defines the spawn area. Sized by the designer in the editor.
    // Only visible in the editor (ShowFlags.Volumes = true by default in PIE).
    SpawnZone = CreateDefaultSubobject<UBoxComponent>(TEXT("SpawnZone"));
    SetRootComponent(SpawnZone);

    // Overlap only  -  we don't need physics collision on the volume itself.
    // The enemy capsules handle physics; the box is just a boundary reference.
    SpawnZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    // Editor-only visual settings so the designer can see the zone bounds.
    SpawnZone->SetBoxExtent(FVector(500.0f, 500.0f, 200.0f));
    SpawnZone->ShapeColor = FColor(255, 140, 0, 128);  // Orange tint for spawn zones
}


// =============================================================================
// ACTOR LIFECYCLE
// =============================================================================

void AVSpawnVolume::BeginPlay()
{
    Super::BeginPlay();

    // Register with VSpawnManager so it can call SpawnEnemies() and DespawnAll()
    // on this volume during respawn triggers and chapter transitions.
    UGameInstance* GI = GetGameInstance();
    UVSpawnManager* SpawnMgr = GI ? GI->GetSubsystem<UVSpawnManager>() : nullptr;
    if (SpawnMgr)
    {
        SpawnMgr->RegisterVolume(this);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVSpawnVolume [%s]::BeginPlay  -  VSpawnManager not found. "
                 "This volume will not participate in managed respawn cycles."),
            *GetName());
    }
}

void AVSpawnVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Clean up: destroy all active enemies and unregister from VSpawnManager
    // so stale volume refs don't persist in the subsystem across level loads.
    DespawnAll();

    UGameInstance* GI = GetGameInstance();
    UVSpawnManager* SpawnMgr = GI ? GI->GetSubsystem<UVSpawnManager>() : nullptr;
    if (SpawnMgr)
    {
        SpawnMgr->UnregisterVolume(this);
    }

    Super::EndPlay(EndPlayReason);
}


// =============================================================================
// SPAWN / DESPAWN
// =============================================================================

void AVSpawnVolume::SpawnEnemies()
{
    // Guard: already permanently defeated (boss zone cleared, or manually marked).
    if (bPermanentlyDefeated)
    {
        return;
    }

    // Guard: conditions not currently met (chapter, Nullrift, time of day).
    if (!CanSpawnNow())
    {
        return;
    }

    // Guard: nothing configured  -  warn the designer.
    if (SpawnDataList.IsEmpty())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVSpawnVolume [%s]::SpawnEnemies  -  SpawnDataList is empty. "
                 "No enemies will spawn. Add at least one DA_Spawn_* entry."),
            *GetName());
        return;
    }

    // Notify Blueprint that spawning is about to begin (VFX hook).
    OnSpawnEnemiesStarted();

    // Track the enemies placed during this call so we can pass them to Blueprint.
    TArray<AVEnemyCharacter*> JustSpawned;

    // Keep spawning groups until we hit the MaxActiveEnemies cap.
    while (GetActiveEnemyCount() < MaxActiveEnemies)
    {
        // Pick a random entry from the weighted spawn list.
        UVSpawnData* ChosenData = SelectEnemyDataByWeight();
        if (!ChosenData)
        {
            // No eligible entries (all chapter-gated or invalid). Stop trying.
            break;
        }

        // Determine actual group size  -  random int in [MinGroupSize, MaxGroupSize].
        const int32 Min = FMath::Max(1, ChosenData->MinGroupSize);
        const int32 Max = FMath::Max(Min, ChosenData->MaxGroupSize);
        const int32 GroupCount = FMath::RandRange(Min, Max);

        // Spawn each member of the group.
        for (int32 i = 0; i < GroupCount; ++i)
        {
            // Respect the cap  -  don't exceed MaxActiveEnemies mid-group.
            if (GetActiveEnemyCount() >= MaxActiveEnemies)
            {
                break;
            }

            // Find a random world position inside the box.
            const FVector SpawnLocation = GetRandomSpawnPoint();
            const FRotator SpawnRotation = FRotator::ZeroRotator;

            // Configure the spawn so the actor places itself even if it overlaps
            // minor geometry (common for dungeon zones with uneven floors).
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride =
                ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

            // Spawn the actor using the designer-assigned Blueprint subclass.
            // This must be AVEnemyCharacter or a subclass (enforced by TSubclassOf).
            AVEnemyCharacter* Enemy = GetWorld()->SpawnActor<AVEnemyCharacter>(
                ChosenData->SpawnClass, SpawnLocation, SpawnRotation, Params);

            if (!Enemy)
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("AVSpawnVolume [%s]::SpawnEnemies  -  SpawnActor failed for "
                         "class '%s'. Skipping this member."),
                    *GetName(),
                    *ChosenData->SpawnClass->GetName());
                continue;
            }

            // Assign the data asset BEFORE BeginPlay fires so InitializeFromData()
            // reads the correct stats. (SpawnActor calls BeginPlay at the end of
            // the spawn  -  we must set EnemyDataAsset before or defer.)
            // Since SpawnActor runs BeginPlay synchronously in UE5, we must use
            // SpawnActorDeferred instead to set properties first.
            // However, since we're not deferring here for simplicity, we call
            // InitializeFromData() manually after the fact if needed.
            // NOTE: If EnemyDataAsset was set in the Blueprint default, BeginPlay
            // already ran InitializeFromData with that default. Override it here
            // with the volume's chosen data to support data-driven spawn pools.
            Enemy->EnemyDataAsset = ChosenData->EnemyDataRef;
            Enemy->InitializeFromData(ChosenData->EnemyDataRef);

            // Track this enemy in the active list.
            ActiveEnemies.Add(Enemy);
            JustSpawned.Add(Enemy);

            // ── Bind: enemy death tracking ──
            // When this enemy is destroyed (health reaches 0 → Die() → Destroy()),
            // HandleEnemyDestroyed removes it from ActiveEnemies.
            Enemy->OnDestroyed.AddDynamic(this, &AVSpawnVolume::HandleEnemyDestroyed);

            // ── Bind: player contact detection ──
            // When the protagonist overlaps the enemy's capsule, HandleEnemyContact
            // calls VEncounterManager::InitiateEncounter.
            if (UCapsuleComponent* Capsule = Enemy->GetCapsuleComponent())
            {
                Capsule->OnComponentBeginOverlap.AddDynamic(
                    this, &AVSpawnVolume::HandleEnemyContact);
            }
        }
    }

    // Notify Blueprint that spawning is complete with the list of placed actors.
    OnSpawnEnemiesComplete(JustSpawned);

    UE_LOG(LogTemp, Verbose,
        TEXT("AVSpawnVolume [%s]::SpawnEnemies  -  placed %d enemies. "
             "Active total: %d / %d."),
        *GetName(), JustSpawned.Num(), GetActiveEnemyCount(), MaxActiveEnemies);
}

void AVSpawnVolume::DespawnAll()
{
    // Destroy all alive enemies tracked by this volume.
    // We use IsValid() because TWeakObjectPtr entries may have already been
    // garbage-collected (enemy died naturally before DespawnAll was called).
    for (TWeakObjectPtr<AVEnemyCharacter>& WeakEnemy : ActiveEnemies)
    {
        if (AVEnemyCharacter* Enemy = WeakEnemy.Get())
        {
            // Destroy() triggers EndPlay on the enemy actor.
            // It does NOT call Die()  -  no XP or gold is granted for despawned enemies.
            // This is intentional: chapter transition should not reward the player.
            Enemy->Destroy();
        }
    }

    ActiveEnemies.Empty();
}

void AVSpawnVolume::MarkPermanentlyDefeated()
{
    if (bPermanentlyDefeated)
    {
        return;  // Already marked  -  no double-set
    }

    bPermanentlyDefeated = true;

    // Set the quest flag if the designer specified one for this boss zone.
    if (!BossDefeatFlagID.IsNone())
    {
        UGameInstance* GI = GetGameInstance();
        // VQuestManager is a GameInstanceSubsystem  -  use the standard accessor pattern.
        if (UVQuestManager* QuestMgr = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr)
        {
            QuestMgr->SetFlag(BossDefeatFlagID, 1);

            UE_LOG(LogTemp, Log,
                TEXT("AVSpawnVolume [%s]::MarkPermanentlyDefeated  -  set flag '%s' = 1."),
                *GetName(), *BossDefeatFlagID.ToString());
        }
    }

    // Fire Blueprint hook for door/barrier opening, victory fanfare, etc.
    OnVolumeCleared();

    UE_LOG(LogTemp, Log,
        TEXT("AVSpawnVolume [%s]::MarkPermanentlyDefeated  -  volume will not respawn."),
        *GetName());
}


// =============================================================================
// QUERY API
// =============================================================================

bool AVSpawnVolume::CanSpawnNow() const
{
    // Permanently defeated volumes never spawn again.
    if (bPermanentlyDefeated)
    {
        return false;
    }

    // Check SpawnDataList is not entirely empty.
    if (SpawnDataList.IsEmpty())
    {
        return false;
    }

    // Check Nullrift level condition via VLeyLineSubsystem.
    if (!IsNullriftConditionMet())
    {
        return false;
    }

    // Check time-of-day via VTimeSubsystem.
    if (!IsTimeOfDayAllowed())
    {
        return false;
    }

    // Check that at least one entry passes the chapter gate.
    // (SelectEnemyDataByWeight filters them  -  this is a fast pre-check.)
    UGameInstance* GI = GetGameInstance();
    UVDifficultySubsystem* DiffSub = GI ? GI->GetSubsystem<UVDifficultySubsystem>() : nullptr;
    const int32 CurrentChapter = DiffSub ? DiffSub->GetCurrentChapter() : 1;

    for (const TObjectPtr<UVSpawnData>& Entry : SpawnDataList)
    {
        if (!Entry)
        {
            continue;
        }
        if (Entry->RequiredChapter <= CurrentChapter
            && Entry->EnemyDataRef != nullptr
            && Entry->SpawnClass != nullptr)
        {
            // At least one valid entry exists  -  conditions met.
            return true;
        }
    }

    // All entries are chapter-gated or invalid.
    return false;
}

int32 AVSpawnVolume::GetActiveEnemyCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<AVEnemyCharacter>& WeakEnemy : ActiveEnemies)
    {
        // Only count entries that still point to a live actor.
        if (WeakEnemy.IsValid())
        {
            ++Count;
        }
    }
    return Count;
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

UVSpawnData* AVSpawnVolume::SelectEnemyDataByWeight() const
{
    // ── Step 1: Filter eligible entries ──
    // An entry is eligible if it has valid refs and its RequiredChapter is met.
    UGameInstance* GI = GetGameInstance();
    UVDifficultySubsystem* DiffSub = GI ? GI->GetSubsystem<UVDifficultySubsystem>() : nullptr;
    const int32 CurrentChapter = DiffSub ? DiffSub->GetCurrentChapter() : 1;

    TArray<UVSpawnData*> Eligible;
    float TotalWeight = 0.0f;

    for (const TObjectPtr<UVSpawnData>& Entry : SpawnDataList)
    {
        if (!Entry)
        {
            continue;  // Null asset in the array  -  designer error, skip silently
        }
        if (!Entry->EnemyDataRef)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("AVSpawnVolume [%s]  -  SpawnData '%s' has null EnemyDataRef. Skipping."),
                *GetName(), *Entry->GetName());
            continue;
        }
        if (!Entry->SpawnClass)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("AVSpawnVolume [%s]  -  SpawnData '%s' has null SpawnClass. Skipping."),
                *GetName(), *Entry->GetName());
            continue;
        }
        if (Entry->RequiredChapter > CurrentChapter)
        {
            // Chapter-gated  -  not available yet.
            continue;
        }

        // Clamp weight to a safe minimum so entries with 0 weight can't lock out the roll.
        const float SafeWeight = FMath::Max(0.01f, Entry->SpawnWeight);
        TotalWeight += SafeWeight;
        Eligible.Add(Entry);
    }

    if (Eligible.IsEmpty())
    {
        // No eligible entries after filtering. CanSpawnNow() should have caught
        // this, but handle defensively so SpawnEnemies() exits cleanly.
        return nullptr;
    }

    // ── Step 2: Weighted random selection ──
    // Roll a float in [0, TotalWeight) and iterate entries accumulating weights
    // until the roll is exceeded.
    float Roll = FMath::FRandRange(0.0f, TotalWeight);

    for (UVSpawnData* Entry : Eligible)
    {
        const float SafeWeight = FMath::Max(0.01f, Entry->SpawnWeight);
        Roll -= SafeWeight;
        if (Roll <= 0.0f)
        {
            return Entry;
        }
    }

    // Floating point edge case: return the last eligible entry.
    return Eligible.Last();
}

FVector AVSpawnVolume::GetRandomSpawnPoint() const
{
    // Get the world-space bounds of the spawn zone box.
    // CalcBounds gives us min/max extents in world space.
    const FBoxSphereBounds Bounds =
        SpawnZone->CalcBounds(SpawnZone->GetComponentTransform());

    // FMath::RandPointInBox picks a uniformly random point inside the box.
    return FMath::RandPointInBox(Bounds.GetBox());
}

bool AVSpawnVolume::IsTimeOfDayAllowed() const
{
    // Fail-open: if the time system is unavailable, don't block spawning.
    UGameInstance* GI = GetGameInstance();
    UVTimeSubsystem* TimeSub = GI ? GI->GetSubsystem<UVTimeSubsystem>() : nullptr;
    if (!TimeSub)
    {
        return true;
    }

    // Convert the current EVTimeZone to its bit index.
    // EVTimeZone::Dawn = 0, Day = 1, Dusk = 2, Night = 3
    // EVTimeOfDayMask uses the same ordinal as bit index:
    //   bit 0 = Dawn, bit 1 = Day, bit 2 = Dusk, bit 3 = Night
    const EVTimeZone CurrentZone = TimeSub->GetCurrentTimeZone();
    const int32 BitIndex = static_cast<int32>(CurrentZone);

    return (TimeOfDayMask & (1 << BitIndex)) != 0;
}

bool AVSpawnVolume::IsNullriftConditionMet() const
{
    // No zone ID set = skip the Nullrift check.
    if (ZoneID.IsNone())
    {
        return true;
    }

    // No threshold required = always spawn.
    if (NullriftThreshold <= 0.0f)
    {
        return true;
    }

    // Fail-open: if the subsystem is unavailable, don't block spawning.
    UGameInstance* GI = GetGameInstance();
    UVLeyLineSubsystem* LeySub = GI ? GI->GetSubsystem<UVLeyLineSubsystem>() : nullptr;
    if (!LeySub)
    {
        return true;
    }

    const float CurrentLevel = LeySub->GetZoneNullriftLevel(ZoneID);
    return CurrentLevel >= NullriftThreshold;
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void AVSpawnVolume::HandleEnemyDestroyed(AActor* DestroyedActor)
{
    // Remove this actor from the active list.
    // TRemoveAll removes all entries matching the predicate (there should be
    // exactly one, but TWeakObjectPtr comparison handles stale pointers safely).
    ActiveEnemies.RemoveAll([DestroyedActor](const TWeakObjectPtr<AVEnemyCharacter>& Ref)
    {
        // Compare by raw pointer  -  the weak ptr may still hold the address
        // even after the object is pending kill.
        return Ref.Get() == DestroyedActor || !Ref.IsValid();
    });

    UE_LOG(LogTemp, Verbose,
        TEXT("AVSpawnVolume [%s]::HandleEnemyDestroyed  -  active enemies now: %d."),
        *GetName(), GetActiveEnemyCount());

    // Boss zone check: if this is a boss zone and all enemies are gone,
    // mark the zone permanently defeated.
    if (bIsBossZone && GetActiveEnemyCount() == 0 && !bPermanentlyDefeated)
    {
        MarkPermanentlyDefeated();
    }
}

void AVSpawnVolume::HandleEnemyContact(UPrimitiveComponent* OverlappedComp,
                                       AActor* OtherActor,
                                       UPrimitiveComponent* OtherComp,
                                       int32 OtherBodyIndex,
                                       bool bFromSweep,
                                       const FHitResult& SweepResult)
{
    // Only trigger encounters when the protagonist makes contact  -  not for
    // companion or pet actors also walking around the overworld.
    if (!Cast<AVProtagonist>(OtherActor))
    {
        return;
    }

    // Validate encounter data before doing anything else.
    if (!EncounterData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVSpawnVolume [%s]::HandleEnemyContact  -  EncounterData is null. "
                 "Assign a DA_Encounter_* asset to this volume."),
            *GetName());
        return;
    }

    // Reach the encounter manager and start combat.
    UGameInstance* GI = GetGameInstance();
    UVEncounterManager* EncounterMgr = GI ? GI->GetSubsystem<UVEncounterManager>() : nullptr;
    if (!EncounterMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVSpawnVolume [%s]::HandleEnemyContact  -  VEncounterManager not found."),
            *GetName());
        return;
    }

    // Use the contact point as the battle center for camera positioning.
    // The overlapped component is the enemy's capsule  -  use its location.
    const FVector BattleCenter = OverlappedComp
        ? OverlappedComp->GetComponentLocation()
        : OtherActor->GetActorLocation();

    EncounterMgr->InitiateEncounter(EncounterData, BattleCenter);
}
