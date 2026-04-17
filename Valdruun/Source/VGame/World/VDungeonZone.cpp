#include "VDungeonZone.h"

// GameFramework pawn include  -  used to identify whether an overlapping actor
// is the player pawn when the zone boundary trigger fires.
#include "GameFramework/Pawn.h"

// Phase 98: lock gate — check VQuestManager quest flag before allowing zone entry.
#include "Quests/VQuestManager.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVDungeonZone::AVDungeonZone()
{
    // DungeonZone does not need per-frame logic  -  all behavior is event-driven:
    // overlap events for zone entry, and calls from Blueprint for encounters/beacons.
    PrimaryActorTick.bCanEverTick = false;

    // Create the zone bounding box component and make it the root.
    // Designers resize this in the editor to cover the zone's walkable area.
    ZoneBoundingBox = CreateDefaultSubobject<UBoxComponent>(TEXT("ZoneBoundingBox"));
    ZoneBoundingBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
    ZoneBoundingBox->SetGenerateOverlapEvents(true);

    // Make the bounding box the root so the zone's transform is the box center.
    SetRootComponent(ZoneBoundingBox);
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void AVDungeonZone::BeginPlay()
{
    Super::BeginPlay();

    // Validate required identity fields  -  designers can forget to set these.
    if (DungeonID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVDungeonZone [%s]: BeginPlay  -  DungeonID is not set. "
                 "Zone entry and cleared events will fire with NAME_None as DungeonID. "
                 "Set DungeonID in the Details panel."),
            *GetName());
    }

    if (ZoneName.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVDungeonZone [%s]: BeginPlay  -  ZoneName is not set. "
                 "The HUD will display an empty zone name. Set ZoneName in the Details panel."),
            *GetName());
    }

    // Bind the overlap event so we detect when the player walks into this zone.
    // OnZoneBoundaryOverlap checks whether the overlapping actor is a player pawn
    // before doing anything  -  other actors (enemies, projectiles) are ignored.
    ZoneBoundingBox->OnComponentBeginOverlap.AddDynamic(
        this, &AVDungeonZone::OnZoneBoundaryOverlap);

    UE_LOG(LogTemp, Verbose,
        TEXT("AVDungeonZone [%s]: Ready  -  DungeonID='%s', ZoneIndex=%d, ZoneName='%s', "
             "Beacons=%d, SpawnEntries=%d."),
        *GetName(),
        *DungeonID.ToString(),
        ZoneIndex,
        *ZoneName.ToString(),
        CheckpointBeaconTags.Num(),
        EnemySpawnEntries.Num());
}


// =============================================================================
// GAMEPLAY EVENTS
// =============================================================================

void AVDungeonZone::NotifyFirstRoomEntered()
{
    // Single-fire guard — only broadcast on the very first call this session.
    // The player can walk back through Zone 0 multiple times (backtracking, missed loot);
    // the advisory should only appear once at dungeon entrance.
    if (bFirstRoomEntered)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AVDungeonZone [%s]: NotifyFirstRoomEntered  -  Already fired this session. Ignoring."),
            *GetName());
        return;
    }

    bFirstRoomEntered = true;

    UE_LOG(LogTemp, Log,
        TEXT("AVDungeonZone [%s]: First room entered  -  DungeonID='%s', ZoneIndex=%d. "
             "Broadcasting OnFirstRoomEntered for tactical advisory."),
        *GetName(), *DungeonID.ToString(), ZoneIndex);

    // VHUD binds to this delegate and calls ShowCombatAdvisory(DungeonID).
    // The advisory presents zone threat level and party match state for this dungeon.
    OnFirstRoomEntered.Broadcast(DungeonID);
}

void AVDungeonZone::NotifyBeaconActivated(FName BeaconTag)
{
    // Validate that this beacon belongs to this zone.
    if (!CheckpointBeaconTags.Contains(BeaconTag))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVDungeonZone [%s]: NotifyBeaconActivated('%s')  -  "
                 "BeaconTag is not registered in CheckpointBeaconTags. "
                 "Add it to the array in the editor if this beacon is part of this zone."),
            *GetName(), *BeaconTag.ToString());
        // Still proceed  -  we don't want to block the beacon if the array was just misconfigured.
    }

    // No-op if this beacon was already activated this session.
    if (ActivatedBeaconTags.Contains(BeaconTag))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AVDungeonZone [%s]: NotifyBeaconActivated('%s')  -  Already activated this session. Ignoring."),
            *GetName(), *BeaconTag.ToString());
        return;
    }

    // Mark the beacon as activated for this session.
    ActivatedBeaconTags.Add(BeaconTag);

    UE_LOG(LogTemp, Log,
        TEXT("AVDungeonZone [%s]: Checkpoint Beacon '%s' activated (Zone: '%s')."),
        *GetName(), *BeaconTag.ToString(), *ZoneName.ToString());

    // Broadcast the delegate.
    // VWaystoneSubsystem::UnlockBeacon(BeaconTag) and VSaveManager auto-save
    // are triggered by subsystem listeners  -  VDungeonZone does not call them directly.
    OnCheckpointBeaconActivated.Broadcast(BeaconTag, ZoneName);
}

void AVDungeonZone::NotifyEncounterDefeated(FName EncounterID)
{
    // Find the encounter entry by ID and mark it as defeated.
    bool bFoundEntry = false;

    for (FVEnemySpawnEntry& Entry : EnemySpawnEntries)
    {
        if (Entry.EncounterID == EncounterID)
        {
            if (!Entry.bIsDefeated)
            {
                Entry.bIsDefeated = true;

                UE_LOG(LogTemp, Log,
                    TEXT("AVDungeonZone [%s]: Encounter '%s' defeated (Required=%s)."),
                    *GetName(),
                    *EncounterID.ToString(),
                    Entry.bRequiredForClear ? TEXT("yes") : TEXT("no"));
            }

            bFoundEntry = true;
            break;
        }
    }

    if (!bFoundEntry)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVDungeonZone [%s]: NotifyEncounterDefeated('%s')  -  "
                 "EncounterID not found in EnemySpawnEntries. "
                 "Make sure the encounter's ID matches the entry in the Details panel."),
            *GetName(), *EncounterID.ToString());
        return;
    }

    // Check if all required encounters are now defeated.
    // This internally fires OnDungeonZoneCleared if the zone is fully cleared.
    CheckAllEncountersCleared();
}

bool AVDungeonZone::AreAllRequiredEncountersDefeated() const
{
    // Iterate all spawn entries. If any required entry is not yet defeated, return false.
    for (const FVEnemySpawnEntry& Entry : EnemySpawnEntries)
    {
        if (Entry.bRequiredForClear && !Entry.bIsDefeated)
        {
            return false;
        }
    }

    // All required encounters are defeated (or there are none  -  empty dungeons are "clear").
    return true;
}


// =============================================================================
// INTERNAL
// =============================================================================

void AVDungeonZone::OnZoneBoundaryOverlap(UPrimitiveComponent* OverlappedComponent,
                                          AActor*              OtherActor,
                                          UPrimitiveComponent* OtherComp,
                                          int32                OtherBodyIndex,
                                          bool                 bFromSweep,
                                          const FHitResult&    SweepResult)
{
    // Only react to the player pawn, not enemies or projectiles.
    if (!OtherActor || !Cast<APawn>(OtherActor))
    {
        return;
    }

    // Only react to the LOCAL player's pawn  -  check via the first player controller.
    // This avoids reacting to companion pawns that might also overlap the trigger.
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        if (PC->GetPawn() != OtherActor)
        {
            return;
        }
    }

    // ── Phase 98: Quest-flag lock gate ─────────────────────────────────────────
    // If bIsLocked is set, require the unlock flag to be non-zero before entering.
    // Blueprint is responsible for showing "locked door" feedback if blocked.
    if (bIsLocked && LockFlagID != NAME_None)
    {
        UVQuestManager* QM = GetWorld()
            ? GetWorld()->GetGameInstance()
                ? GetWorld()->GetGameInstance()->GetSubsystem<UVQuestManager>()
                : nullptr
            : nullptr;

        if (!QM || QM->GetFlag(LockFlagID) == 0)
        {
            // Flag not set  -  zone is still locked.  Notify Blueprint so it can play
            // a "locked" response (door shake, VO hint, etc.) without entering.
            OnDungeonZoneLocked(ZoneName, LockFlagID);
            UE_LOG(LogTemp, Log,
                TEXT("AVDungeonZone [%s]: Entry blocked — zone '%s' is locked (flag='%s')."),
                *GetName(), *ZoneName.ToString(), *LockFlagID.ToString());
            return;
        }
    }

    // Broadcast the zone-entered delegate so the HUD and subsystems can react.
    // Broadcast every time the player enters (not just the first time) so
    // the HUD can re-display the zone name after fast travel or a re-entry.
    OnDungeonZoneEntered.Broadcast(ZoneName, ZoneIndex);

    // For the first entry only, fire the Blueprint event so zone-intro visuals play.
    if (!bHasBeenEntered)
    {
        bHasBeenEntered = true;

        UE_LOG(LogTemp, Log,
            TEXT("AVDungeonZone [%s]: Player entered zone '%s' (DungeonID='%s', ZoneIndex=%d) for the first time."),
            *GetName(), *ZoneName.ToString(), *DungeonID.ToString(), ZoneIndex);

        // Implement in Blueprint to play the zone-name title card and ambient audio swap.
        OnZoneFirstEntered(ZoneName);
    }
}

void AVDungeonZone::CheckAllEncountersCleared()
{
    // Guard: do nothing if the zone is already marked cleared.
    if (bIsCleared)
    {
        return;
    }

    // Check via the public query function.
    if (!AreAllRequiredEncountersDefeated())
    {
        return;
    }

    // All required encounters are down  -  mark the zone as cleared.
    bIsCleared = true;

    UE_LOG(LogTemp, Log,
        TEXT("AVDungeonZone [%s]: Zone '%s' is fully cleared (DungeonID='%s', ZoneIndex=%d)."),
        *GetName(), *ZoneName.ToString(), *DungeonID.ToString(), ZoneIndex);

    // Broadcast the cleared delegate.
    // VQuestManager listens to set the "ZoneCleared_<ZoneName>" quest flag.
    OnDungeonZoneCleared.Broadcast(ZoneName);

    // Notify Blueprint for the ley-line restoration visual and audio sting.
    OnZoneFullyCleared();
}
