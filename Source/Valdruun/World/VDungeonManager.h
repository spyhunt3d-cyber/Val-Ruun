#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VDungeonManager.generated.h"

// Forward declarations — full includes in VDungeonManager.cpp.
class UVDungeonData;
class UVWaystoneSubsystem;
class UVQuestManager;
class UVSaveManager;
class UVValdruunSaveGame;


// =============================================================================
// PER-DUNGEON RUNTIME STATE
// =============================================================================

/**
 * FVDungeonRunState
 *
 * The live (in-memory) progress record for one dungeon.
 * VDungeonManager keeps one entry per dungeon that the player has interacted with.
 * On save, these are packed into FVDungeonProgressEntry (VValdruunSaveGame.h).
 * On load, they are restored from FVDungeonProgressEntry records.
 *
 * Using TArray<FName> (not TSet) for all collections because:
 *   1. Counts are small (max ~10 encounters, ~3 chests, ~3 puzzles per dungeon).
 *   2. TArray<FName> serializes cleanly into save structs without conversion.
 *   3. UPROPERTY TSet is supported in UE5 but TArray is simpler for this scale.
 */
USTRUCT(BlueprintType)
struct FVDungeonRunState
{
    GENERATED_BODY()

    /**
     * Ordered list of checkpoint beacon IDs activated this run (and on previous runs).
     * The last entry is the player's most recently activated checkpoint — the one
     * used for party-wipe teleport (Phase 65 VBeaconActor implementation).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
    TArray<FName> ActivatedCheckpoints;

    /**
     * EncounterIDs of enemy groups that have been defeated.
     * Defeated groups do not respawn on dungeon re-entry.
     * Matches EncounterID on FVEnemySpawnEntry in AVDungeonZone.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
    TArray<FName> ClearedEnemyGroups;

    /**
     * ChestIDs of hidden chests that have been opened.
     * Opened chests remain open permanently — they are not restocked on re-entry.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
    TArray<FName> OpenedChests;

    /**
     * PuzzleIDs of puzzles that have been solved.
     * Solved puzzles stay solved — doors stay open, Seal Locks stay broken.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
    TArray<FName> PuzzlesSolved;

    /** True once the dungeon boss has been defeated. Never resets. */
    UPROPERTY(BlueprintReadOnly, Category = "Dungeon")
    bool bBossDefeated = false;
};


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when a dungeon boss is defeated.
 * Blueprint binds this to play a post-boss story beat (GDD § 9.2) and to
 * show the boss defeated banner over the zone transition widget.
 *
 * @param DungeonID  FName of the dungeon whose boss was just defeated.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnDungeonBossDefeated,
    FName, DungeonID);

/**
 * Broadcast when the player activates a dungeon checkpoint beacon for the first time.
 * Blueprint binds this to play the pillar glow-up animation and show the
 * "Checkpoint Activated" toast notification.
 *
 * @param DungeonID  The dungeon containing the checkpoint.
 * @param BeaconID   The specific checkpoint beacon that was activated.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnDungeonCheckpointActivated,
    FName, DungeonID,
    FName, BeaconID);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVDungeonManager
 *
 * A GameInstanceSubsystem that tracks per-dungeon progress across the entire game.
 *
 * WHAT THIS MANAGES
 * ──────────────────
 * • Per-dungeon state: activated checkpoints, cleared enemy groups, opened chests,
 *   solved puzzles, and boss defeat flag.
 * • State persists on dungeon re-entry — cleared enemies do NOT respawn, opened
 *   chests remain open, and solved puzzles remain solved across sessions.
 * • Boss defeat triggers an auto-save via VSaveManager::NotifyBossDefeated().
 * • Checkpoint activation unlocks the beacon in VWaystoneSubsystem and marks the
 *   save dirty so progress is not lost if the player exits without a manual save.
 *
 * HOW TO USE
 * ───────────
 * Battle manager Blueprint calls:
 *   NotifyEnemyGroupCleared(DungeonID, EncounterID) — after each encounter ends.
 *   NotifyBossDefeated(DungeonID) — after the boss fight reward screen dismisses.
 *
 * AVDungeonCheckpointActor calls:
 *   NotifyCheckpointActivated(DungeonID, BeaconID) — on first player interaction.
 *
 * Level Blueprint calls:
 *   NotifyChestOpened(DungeonID, ChestID) — when a hidden chest is opened.
 *   NotifyPuzzleSolved(DungeonID, PuzzleID) — when a Seal Lock or puzzle is solved.
 *
 * HUD / Blueprint queries:
 *   IsEnemyGroupCleared(DungeonID, EncounterID) — to skip already-cleared enemies.
 *   IsChestOpened(DungeonID, ChestID) — to keep opened chests empty.
 *   IsBossDefeated(DungeonID) — to suppress repeated boss encounters.
 *   GetLastActivatedCheckpoint(DungeonID) — for party-wipe teleport (Phase 65).
 *
 * RELATIONSHIP TO VDUNGEONZONE
 * ─────────────────────────────
 * AVDungeonZone tracks session-level runtime state (bIsCleared, bHasBeenEntered).
 * VDungeonManager tracks cross-session persistent state (cleared groups, boss
 * defeated, etc.). When a dungeon level reloads, AVDungeonZone starts fresh while
 * VDungeonManager's records remain. Blueprint re-applies persisted state at BeginPlay
 * by calling IsBossDefeated / IsEnemyGroupCleared on VDungeonManager.
 *
 * GDD reference: § 9 — Dungeon Design Standards, § 14 — Dungeon Zones & Bosses
 * Phase 37 — Dungeon Manager
 */
UCLASS()
class VALDRUUN_API UVDungeonManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cache references to VWaystoneSubsystem, VQuestManager, and VSaveManager
     * so they are immediately available when notification calls arrive.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Clears all cached subsystem references. Does NOT reset DungeonRunStates —
     * the save system is responsible for persisting state before shutdown.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // NOTIFICATION API — called by battle manager, checkpoint actor, and level BP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Record that the player has activated a dungeon checkpoint beacon.
     * If the beacon has not been activated before (for this DungeonID + BeaconID
     * combination), this function:
     *   1. Adds the BeaconID to this dungeon's ActivatedCheckpoints list.
     *   2. Calls VWaystoneSubsystem::UnlockBeacon(BeaconID) to register fast travel.
     *   3. Calls VQuestManager::SetFlag("Checkpoint_<DungeonID>_<BeaconID>", 1)
     *      so quest logic can check "has player found the mid-point beacon?"
     *   4. Calls VSaveManager::MarkDirty() so the checkpoint is not lost on exit.
     *   5. Broadcasts OnCheckpointActivated.
     * No-op if the beacon was already activated this run or in a previous session.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     * @param BeaconID   Unique ID of the checkpoint beacon (must match the ID used
     *                   in the level and VWaystoneSubsystem::IsBeaconUnlocked()).
     */
    UFUNCTION(BlueprintCallable, Category = "Dungeon")
    void NotifyCheckpointActivated(FName DungeonID, FName BeaconID);

    /**
     * Record that an enemy group encounter has been cleared.
     * Cleared groups do not respawn when the dungeon level is reloaded.
     * Level Blueprint reads IsEnemyGroupCleared() on BeginPlay to skip
     * already-defeated encounters.
     *
     * Also calls VSaveManager::MarkDirty() so progress is preserved.
     *
     * @param DungeonID   FName matching UVDungeonData::DungeonID.
     * @param EncounterID Matches FVEnemySpawnEntry::EncounterID in AVDungeonZone.
     */
    UFUNCTION(BlueprintCallable, Category = "Dungeon")
    void NotifyEnemyGroupCleared(FName DungeonID, FName EncounterID);

    /**
     * Record that a hidden chest has been opened.
     * Opened chests remain open permanently; level Blueprint reads IsChestOpened()
     * on BeginPlay to show chests in their post-open state.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     * @param ChestID    Designer-assigned unique ID on the chest actor in the level.
     */
    UFUNCTION(BlueprintCallable, Category = "Dungeon")
    void NotifyChestOpened(FName DungeonID, FName ChestID);

    /**
     * Record that a dungeon puzzle (Seal Lock, Mirror Test, Resonance Chamber)
     * has been solved. Solved puzzles stay solved on re-entry — locked doors
     * remain open, destroyed Seal Locks stay destroyed.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     * @param PuzzleID   Designer-assigned unique ID for this puzzle in the level.
     */
    UFUNCTION(BlueprintCallable, Category = "Dungeon")
    void NotifyPuzzleSolved(FName DungeonID, FName PuzzleID);

    /**
     * Record that the dungeon's boss has been defeated.
     * This is the most significant dungeon event — it:
     *   1. Sets bBossDefeated = true in the run state for this dungeon.
     *   2. Calls VQuestManager::SetFlag("DungeonBossDefeated_<DungeonID>", 1).
     *   3. If bNullriftPuzzleRequired is true in the DungeonData, also sets
     *      "NullAnchorExposed_<DungeonID>" to 1 (boss defeat = Anchor accessible).
     *   4. Calls VSaveManager::NotifyBossDefeated() — triggers an immediate auto-save.
     *   5. Broadcasts OnDungeonBossDefeated.
     * No-op with a Verbose log if the boss was already defeated.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     */
    UFUNCTION(BlueprintCallable, Category = "Dungeon")
    void NotifyBossDefeated(FName DungeonID);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY API — read by Blueprint and level systems to restore dungeon state
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the given checkpoint beacon has been activated in this dungeon.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     * @param BeaconID   The checkpoint beacon to check.
     */
    UFUNCTION(BlueprintPure, Category = "Dungeon")
    bool IsCheckpointActivated(FName DungeonID, FName BeaconID) const;

    /**
     * Returns true if the given enemy group encounter has been cleared.
     * Level Blueprint calls this on BeginPlay to skip already-defeated encounters.
     *
     * @param DungeonID   FName matching UVDungeonData::DungeonID.
     * @param EncounterID Matches FVEnemySpawnEntry::EncounterID in AVDungeonZone.
     */
    UFUNCTION(BlueprintPure, Category = "Dungeon")
    bool IsEnemyGroupCleared(FName DungeonID, FName EncounterID) const;

    /**
     * Returns true if the given chest has already been opened.
     * Level Blueprint calls this on BeginPlay to set the chest into its opened visual state.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     * @param ChestID    Designer-assigned unique ID for the chest actor.
     */
    UFUNCTION(BlueprintPure, Category = "Dungeon")
    bool IsChestOpened(FName DungeonID, FName ChestID) const;

    /**
     * Returns true if the given puzzle has been solved.
     * Level Blueprint calls this on BeginPlay to skip already-solved puzzle sequences.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     * @param PuzzleID   Designer-assigned unique ID for this puzzle.
     */
    UFUNCTION(BlueprintPure, Category = "Dungeon")
    bool IsPuzzleSolved(FName DungeonID, FName PuzzleID) const;

    /**
     * Returns true if the dungeon's boss has been defeated.
     * Level Blueprint calls this on BeginPlay to suppress the boss encounter
     * if the player returns to a dungeon they have already cleared.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     */
    UFUNCTION(BlueprintPure, Category = "Dungeon")
    bool IsBossDefeated(FName DungeonID) const;

    /**
     * Returns the BeaconID of the most recently activated checkpoint in this dungeon.
     * Phase 65 (VBeaconActor) uses this for party-wipe teleport — the player
     * respawns at the last beacon they touched, not at the dungeon entrance.
     * Returns NAME_None if no checkpoint has been activated in this dungeon.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     */
    UFUNCTION(BlueprintPure, Category = "Dungeon")
    FName GetLastActivatedCheckpoint(FName DungeonID) const;

    /**
     * Returns the full run state for a dungeon, or an empty FVDungeonRunState
     * if the dungeon has not been entered yet.
     * Blueprint can use this to populate a dungeon status screen.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     */
    UFUNCTION(BlueprintPure, Category = "Dungeon")
    FVDungeonRunState GetDungeonRunState(FName DungeonID) const;

    /**
     * Returns true if the player has entered this dungeon at least once
     * (i.e. a run state entry exists for it).
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     */
    UFUNCTION(BlueprintPure, Category = "Dungeon")
    bool HasEnteredDungeon(FName DungeonID) const;

    /**
     * Returns the number of dungeon bosses that have been defeated across all 9
     * dungeons. Used by the achievement system to check "All Archons Defeated".
     */
    UFUNCTION(BlueprintPure, Category = "Dungeon")
    int32 GetDefeatedBossCount() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Write all current run states into the save game object so VSaveManager
     * can serialize them. Called by VSaveManager::CollectSaveData() before writing.
     *
     * @param SaveGame  The save game object to populate. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Dungeon|Save")
    void SaveToSaveGame(UVValdruunSaveGame* SaveGame) const;

    /**
     * Restore all run states from the save game object after a load.
     * Called by VSaveManager::DistributeLoadedData() after a successful load.
     * Clears all current run states before restoring — the save file is authoritative.
     *
     * @param SaveGame  The loaded save game object to read from. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Dungeon|Save")
    void LoadFromSaveGame(const UVValdruunSaveGame* SaveGame);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a dungeon boss is defeated.
     * Blueprint binds this to play the post-boss story beat and show the
     * boss-defeated banner in the zone transition widget.
     */
    UPROPERTY(BlueprintAssignable, Category = "Dungeon")
    FVOnDungeonBossDefeated OnDungeonBossDefeated;

    /**
     * Broadcast when a checkpoint beacon is activated for the first time.
     * Blueprint binds this to show the "Checkpoint Activated" toast and trigger
     * the pillar glow animation on the AVDungeonCheckpointActor.
     */
    UPROPERTY(BlueprintAssignable, Category = "Dungeon")
    FVOnDungeonCheckpointActivated OnCheckpointActivated;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Get (or create) the run state record for the given dungeon.
     * If no record exists yet (first time entering this dungeon), an empty
     * FVDungeonRunState is created and inserted into DungeonRunStates before returning.
     * The returned reference is mutable — callers write directly to the state.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     * @return           Mutable reference to the run state for this dungeon.
     */
    FVDungeonRunState& GetOrCreateRunState(FName DungeonID);

    /**
     * Read-only accessor for a dungeon's run state.
     * Returns nullptr if this dungeon has not been entered yet (no record exists).
     * Prefer GetOrCreateRunState() on write paths, FindRunState() on read paths.
     *
     * @param DungeonID  FName matching UVDungeonData::DungeonID.
     * @return           Const pointer to the run state, or nullptr.
     */
    const FVDungeonRunState* FindRunState(FName DungeonID) const;

    /**
     * Resolve a DungeonID to its UVDungeonData asset.
     * Returns nullptr if VZoneManager has no zone registered for this dungeon,
     * or if the zone's DungeonData is not set. Logs a Verbose message when null.
     * Used by NotifyBossDefeated() to check bNullriftPuzzleRequired.
     *
     * @param DungeonID  FName to look up.
     * @return           The dungeon's data asset, or nullptr.
     */
    UVDungeonData* FindDungeonData(FName DungeonID) const;

    // ─────────────────────────────────────────────────────────────────────
    // CACHED SUBSYSTEM REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached VWaystoneSubsystem — used by NotifyCheckpointActivated to register
     * the beacon for fast travel. Cached at Initialize() to avoid repeated
     * GetSubsystem<> calls on the hot notification path.
     */
    TWeakObjectPtr<UVWaystoneSubsystem> CachedWaystoneSubsystem;

    /**
     * Cached VQuestManager — used to set boss-defeated and checkpoint quest flags.
     */
    TWeakObjectPtr<UVQuestManager> CachedQuestManager;

    /**
     * Cached VSaveManager — used to call MarkDirty() after state changes and
     * NotifyBossDefeated() after a boss is killed.
     */
    TWeakObjectPtr<UVSaveManager> CachedSaveManager;


    // ─────────────────────────────────────────────────────────────────────
    // RUNTIME STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Per-dungeon progress records. Keyed by DungeonID (FName).
     * Only dungeons that have been entered at least once appear here.
     * Persisted via SaveToSaveGame() / LoadFromSaveGame().
     *
     * UPROPERTY so UE5's garbage collector tracks FVDungeonRunState's UPROPERTY
     * FName arrays correctly during reflection operations.
     */
    UPROPERTY()
    TMap<FName, FVDungeonRunState> DungeonRunStates;
};
