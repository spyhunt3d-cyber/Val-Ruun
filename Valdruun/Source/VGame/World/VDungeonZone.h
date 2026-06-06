#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "VDungeonZone.generated.h"


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATES
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Fired when a player pawn overlaps the zone's bounding box trigger.
 * Listeners: VWaystoneSubsystem (to log zone visit), VHUD (to display zone name).
 *
 * @param ZoneName   Human-readable name of the zone just entered.
 * @param ZoneIndex  Index of this zone within the parent dungeon (0-based).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDungeonZoneEntered, FName, ZoneName, int32, ZoneIndex);

/**
 * Fired once — the first time the player steps into Zone 0 of a dungeon (ZoneIndex == 0).
 * VHUD binds here to call ShowCombatAdvisory() for the entrance tactical brief.
 * The single-fire guard (bFirstRoomEntered) prevents re-firing on re-entry.
 *
 * Phase 72 — Zone Intelligence tactical advisory.
 *
 * @param DungeonID  The dungeon the player just entered (from AVDungeonZone::DungeonID).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFirstRoomEntered, FName, DungeonID);

/**
 * Fired when all EnemyEncounterIDs in this zone have been defeated.
 * Listeners: VQuestManager (to set "ZoneCleared_<ZoneName>" flag), VGameFlowManager.
 *
 * @param ZoneName  The zone that was just fully cleared.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDungeonZoneCleared, FName, ZoneName);

/**
 * Fired when the player activates a Checkpoint Beacon inside this zone.
 * Listeners: VWaystoneSubsystem (UnlockBeacon), VSaveManager (auto-save trigger).
 *
 * @param BeaconTag   The tag name of the beacon actor that was activated.
 * @param ZoneName    The zone the beacon belongs to.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCheckpointBeaconActivated, FName, BeaconTag, FName, ZoneName);


// ─────────────────────────────────────────────────────────────────────────────
// STRUCTS
// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVEnemySpawnEntry
 *
 * Describes one enemy spawn volume within a dungeon zone.
 * Placed by designers in the editor — the volume tag identifies the UBoxComponent
 * or trigger on the map, and EncounterID links to the DT_Enemies entry.
 *
 * Phase 14 TODO: When VEnemySpawnManager is implemented, it reads this array
 * from VDungeonZone and populates the spawn volume with the correct enemy groups.
 */
USTRUCT(BlueprintType)
struct FVEnemySpawnEntry
{
    GENERATED_BODY()

    /**
     * Tag name that identifies which BoxComponent in the level represents this volume.
     * Set the component's Tag in the editor to match this FName.
     * Example: "SpawnVolume_A", "SpawnVolume_Boss"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
    FName VolumeTag;

    /**
     * The encounter/enemy group to spawn inside this volume.
     * Matches a row in DT_Enemies (Phase 48 DataTable — fill in the editor).
     * Example: "Encounter_CorruptedKnights", "Encounter_NullriftHusk"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
    FName EncounterID;

    /**
     * Whether this enemy group is required to be defeated for the zone to count as cleared.
     * Set to false for optional encounters (wandering patrols, secret rooms).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
    bool bRequiredForClear = true;

    /**
     * True once this encounter has been defeated this run.
     * Set by NotifyEncounterDefeated(). Checked by CheckAllEncountersCleared().
     * NOT serialized — dungeons reset on re-entry (save system tracks visited zones via flags).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Spawn")
    bool bIsDefeated = false;
};


/**
 * AVDungeonZone
 *
 * An AActor placed in a level to define one section of a dungeon.
 * A dungeon is made up of multiple AVDungeonZone actors chained by ZoneIndex.
 *
 * WHAT THIS ACTOR DOES
 * ─────────────────────
 * 1. ZONE DETECTION — The ZoneBoundingBox triggers OnZoneEntered when the
 *    player walks in. This fires the OnDungeonZoneEntered delegate so the
 *    HUD can display the zone name and the waystone system can log the visit.
 *
 * 2. CHECKPOINT BEACONS — The CheckpointBeaconTags array lists all beacon
 *    actors inside this zone. When the player interacts with a beacon,
 *    Blueprint calls NotifyBeaconActivated(). This fires the delegate so
 *    VWaystoneSubsystem can unlock the fast-travel point and VSaveManager
 *    can trigger an auto-save.
 *
 * 3. ENEMY SPAWNING — EnemySpawnEntries defines spawn volumes and encounter
 *    groups. Phase 14 (VEnemySpawnManager) reads this array to populate
 *    enemies. When all required encounters are defeated, the zone is cleared.
 *
 * 4. ZONE CLEARED — When all required encounters in EnemySpawnEntries are
 *    defeated (via NotifyEncounterDefeated), the OnDungeonZoneCleared delegate
 *    fires. VQuestManager listens to this to set quest flags.
 *
 * HOW TO PLACE A ZONE IN THE EDITOR
 * ────────────────────────────────────
 * 1. Place an AVDungeonZone actor in the level.
 * 2. Set DungeonID, ZoneIndex, and ZoneName in the Details panel.
 * 3. Size the ZoneBoundingBox component to cover the zone's walkable area.
 * 4. Add beacon actor tag names to CheckpointBeaconTags.
 * 5. Fill EnemySpawnEntries with volume tags and encounter IDs.
 *
 * GDD reference:       § 16 — Dungeons and Zones
 * ARCHITECTURE.md ref: § 5 — World / VDungeonZone
 */
UCLASS()
class VGAME_API AVDungeonZone : public AActor
{
    GENERATED_BODY()

public:

    AVDungeonZone();

protected:

    /**
     * Registers the zone bounding box overlap callback.
     * Validates required fields (DungeonID, ZoneName) and logs warnings for empties.
     */
    virtual void BeginPlay() override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // ZONE IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The dungeon this zone belongs to.
     * Multiple zones share the same DungeonID and are ordered by ZoneIndex.
     * Example: "Dungeon_NullcroftVault", "Dungeon_SealedChapterHalls"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
    FName DungeonID;

    /**
     * Position of this zone within its dungeon (0-based).
     * Zone 0 is the dungeon entrance. Final zone contains the boss or anchor.
     * Used to order zones and determine progression gates.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone",
        meta = (ClampMin = "0"))
    int32 ZoneIndex = 0;

    /**
     * Human-readable name displayed in the HUD when the player enters.
     * Also used as the key for quest flag lookups ("ZoneCleared_<ZoneName>").
     * Example: "Forsaken Antechamber", "Null Sanctum", "The Shattered Bridge"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
    FName ZoneName;

    /**
     * If true, the zone is locked until a prerequisite flag is set.
     * Phase 98: entry gated by VQuestManager::GetFlag(LockFlagID) != 0 in
     * OnZoneBoundaryOverlap. Fires OnDungeonZoneLocked BIE when the player
     * attempts to enter while locked.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
    bool bIsLocked = false;

    /**
     * The quest flag that must be set for this zone to become accessible.
     * Ignored if bIsLocked is false.
     * Example: "SealedChapter_Key_Obtained"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone",
        meta = (EditCondition = "bIsLocked"))
    FName LockFlagID;

    /**
     * If true, the player cannot use "Make Camp" while inside this dungeon zone.
     * Default true — most dungeon zones forbid camping to maintain tension.
     * Set false on safe-room zones (e.g. checkpointed antechambers, hub floors).
     * Checked by UVCampRestSystem::CanRest() before the camp menu is shown.
     *
     * Phase 108 — Camp Rest System
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone")
    bool bForbidCampRest = true;


    // ─────────────────────────────────────────────────────────────────────
    // ZONE BOUNDING BOX
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Box trigger that detects when the player enters this zone.
     * Overlap with a Pawn fires OnZoneBoundaryOverlap → OnDungeonZoneEntered delegate.
     * Size this to cover the entire walkable area of the zone in the editor.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UBoxComponent> ZoneBoundingBox;


    // ─────────────────────────────────────────────────────────────────────
    // CHECKPOINT BEACONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Tag names of all Checkpoint Beacon actors inside this zone.
     * Each tag identifies an actor in the level — typically a BP_CheckpointBeacon.
     * When the player interacts with a beacon, the Blueprint calls
     * NotifyBeaconActivated(BeaconTag) to fire the OnCheckpointBeaconActivated delegate.
     *
     * VWaystoneSubsystem::UnlockBeacon(BeaconTag) is called in response,
     * and VSaveManager triggers an auto-save.
     *
     * Example entries: "Beacon_Antechamber", "Beacon_MidPoint", "Beacon_BossEntry"
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoints")
    TArray<FName> CheckpointBeaconTags;

    /**
     * Tags of beacons that have been activated during this dungeon run.
     * Reset when the dungeon is re-entered (not serialized — VWaystoneSubsystem
     * tracks persistent beacon state in save data).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Checkpoints")
    TSet<FName> ActivatedBeaconTags;


    // ─────────────────────────────────────────────────────────────────────
    // ENEMY SPAWN VOLUMES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All enemy encounter volumes within this zone.
     * Each entry links a volume tag (BoxComponent in the level) to an encounter ID.
     * Phase 14: VEnemySpawnManager reads this array to populate spawn volumes.
     *
     * Encounters with bRequiredForClear = true contribute to the zone-cleared check.
     * Call NotifyEncounterDefeated(EncounterID) from Blueprint when a fight ends.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemies")
    TArray<FVEnemySpawnEntry> EnemySpawnEntries;


    // ─────────────────────────────────────────────────────────────────────
    // RUNTIME STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True once all required encounters in this zone have been defeated.
     * Set automatically by CheckAllEncountersCleared() and never reset mid-run.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Zone")
    bool bIsCleared = false;

    /**
     * True once the player has entered this zone at least once this session.
     * Set by the bounding box overlap event.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Zone")
    bool bHasBeenEntered = false;


    // ─────────────────────────────────────────────────────────────────────
    // GAMEPLAY EVENTS (called from Blueprint or external systems)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Call this from Blueprint when the player interacts with a Checkpoint Beacon.
     * Marks the beacon as activated and fires OnCheckpointBeaconActivated.
     *
     * VWaystoneSubsystem::UnlockBeacon() is called in response by the subsystem
     * listener — VDungeonZone does not call it directly (avoids circular dependency).
     *
     * @param BeaconTag  The tag of the beacon that was activated. Must be in CheckpointBeaconTags.
     */
    UFUNCTION(BlueprintCallable, Category = "Checkpoints")
    void NotifyBeaconActivated(FName BeaconTag);

    /**
     * Call this from Blueprint when an enemy encounter is defeated.
     * Marks the encounter as defeated and checks if all required encounters are cleared.
     * If the zone is now fully cleared, fires OnDungeonZoneCleared.
     *
     * @param EncounterID  Must match an EncounterID in EnemySpawnEntries.
     */
    UFUNCTION(BlueprintCallable, Category = "Enemies")
    void NotifyEncounterDefeated(FName EncounterID);

    /**
     * Returns true if all required encounters in this zone are defeated.
     * Can be called at any time to poll zone-cleared state.
     */
    UFUNCTION(BlueprintPure, Category = "Zone")
    bool AreAllRequiredEncountersDefeated() const;

    /**
     * Call from Blueprint when the player first enters dungeon Zone 0 (the entrance room).
     * Fires OnFirstRoomEntered(DungeonID) exactly once per session — subsequent calls
     * are no-ops (guarded by bFirstRoomEntered).
     *
     * VHUD binds to OnFirstRoomEntered and calls ShowCombatAdvisory() in response
     * so the player receives a Zone Intelligence brief at the dungeon entrance.
     *
     * Only meaningful on zones where ZoneIndex == 0. Calling on other zones is harmless
     * (the single-fire guard ensures at most one advisory per dungeon entrance).
     *
     * Phase 72 — Zone Intelligence tactical advisory.
     */
    UFUNCTION(BlueprintCallable, Category = "Zone")
    void NotifyFirstRoomEntered();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the player first enters the zone's bounding box.
     * Bind in Blueprint or subsystems to react to zone entry
     * (HUD zone name display, first-visit flag, ambient audio swap).
     */
    UPROPERTY(BlueprintAssignable, Category = "Zone")
    FOnDungeonZoneEntered OnDungeonZoneEntered;

    /**
     * Fires when all required encounters in the zone are defeated.
     * Bind in Blueprint or VQuestManager to set zone-cleared quest flags.
     */
    UPROPERTY(BlueprintAssignable, Category = "Zone")
    FOnDungeonZoneCleared OnDungeonZoneCleared;

    /**
     * Fires when a Checkpoint Beacon is activated by the player.
     * Bind in VWaystoneSubsystem and VSaveManager.
     */
    UPROPERTY(BlueprintAssignable, Category = "Checkpoints")
    FOnCheckpointBeaconActivated OnCheckpointBeaconActivated;

    /**
     * Fires once — the first time NotifyFirstRoomEntered() is called on this zone actor.
     * VHUD binds here to call ShowCombatAdvisory() for the entrance tactical brief.
     * The guard flag bFirstRoomEntered prevents re-firing on dungeon re-entry.
     *
     * Phase 72 — Zone Intelligence tactical advisory.
     */
    UPROPERTY(BlueprintAssignable, Category = "Zone")
    FOnFirstRoomEntered OnFirstRoomEntered;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player enters this zone for the first time.
     * Implement in Blueprint to play the zone-name flyout animation and
     * swap ambient audio tracks.
     *
     * @param InZoneName  The display name of this zone.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Zone")
    void OnZoneFirstEntered(FName InZoneName);

    /**
     * Called when the zone is fully cleared (all required encounters defeated).
     * Implement in Blueprint to play a "zone cleared" visual effect (e.g., ley line
     * glowing back to life, Nullrift receding) and a brief audio sting.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Zone")
    void OnZoneFullyCleared();

    /**
     * Called when the player tries to enter a locked zone before the unlock flag is set.
     * Implement in Blueprint to play a "locked door" response — door rattle animation,
     * ambient VO hint, or a UI prompt explaining the lock condition.
     *
     * @param InZoneName   Display name of the locked zone.
     * @param InLockFlagID The quest flag required to unlock this zone.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Zone")
    void OnDungeonZoneLocked(FName InZoneName, FName InLockFlagID);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Single-fire guard for NotifyFirstRoomEntered().
     * Set to true on the first call; prevents OnFirstRoomEntered from broadcasting
     * more than once if the player re-enters Zone 0 mid-dungeon.
     *
     * NOT serialized — resets to false on dungeon re-entry alongside bHasBeenEntered.
     */
    bool bFirstRoomEntered = false;

    /**
     * Overlap callback bound to ZoneBoundingBox in BeginPlay.
     * Fires when any Pawn enters the zone trigger volume.
     * Checks if the overlapping actor is the player pawn before reacting.
     */
    UFUNCTION()
    void OnZoneBoundaryOverlap(UPrimitiveComponent* OverlappedComponent,
                               AActor*              OtherActor,
                               UPrimitiveComponent* OtherComp,
                               int32                OtherBodyIndex,
                               bool                 bFromSweep,
                               const FHitResult&    SweepResult);

    /**
     * Evaluates whether all required encounters are defeated.
     * If they are and the zone isn't already marked cleared, broadcasts
     * OnDungeonZoneCleared and fires OnZoneFullyCleared().
     * Called internally by NotifyEncounterDefeated().
     */
    void CheckAllEncountersCleared();
};
