#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VMemoryStoneData.h"
#include "VMemoryStoneManager.generated.h"


// Forward declarations — full includes in .cpp only.
// All save structs are defined in VValdruunSaveGame.h per project convention.
class UVValdruunSaveGame;


// =============================================================================
// DELEGATE DECLARATIONS
// =============================================================================

/**
 * Fired when the player collects a Memory Stone for the first time.
 * VMemoryStoneWidget binds this to refresh the gallery.
 * VHUD can bind this to flash a "Memory Stone Collected" notification.
 *
 * @param CollectedStoneID  The StoneID of the newly collected stone.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnMemoryStoneCollected, FName, CollectedStoneID);

/**
 * Fired when playback of a Memory Stone begins.
 * HUD can use this to hide HUD elements during playback.
 *
 * @param PlayingStoneID  The StoneID of the stone being played.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnMemoryStonePlaybackStarted, FName, PlayingStoneID);

/**
 * Fired once when all 31 Memory Stones have been collected.
 * VAchievementManager binds this to unlock the Unveiled Archive achievement.
 * The NG+ manager will also bind this to flag the bonus content for unlock.
 * Fires at most once per playthrough — not re-fired on load.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnAllMemoryStonesCollected);


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVMemoryStoneManager
 *
 * Game instance subsystem that manages all 31 Memory Stones in Valdruun.
 *
 * RESPONSIBILITIES
 * ─────────────────
 * • Tracks which stones have been collected (found in the world).
 * • Tracks which collected stones have been played back at least once.
 * • Drives playback via VCinematicManager::PlayCinematic().
 * • Sets lore flags (VQuestManager) and triggers VSevenfoldTracker on playback.
 * • Checks for all-31 collection and fires OnAllMemoryStonesCollected once.
 * • Saves and loads collection/played state through FVWorldSaveData.
 *
 * HOW COLLECTION WORKS
 * ─────────────────────
 * A stone actor in the world calls CollectStone(StoneID) when the player
 * touches it (via VInteractionComponent or trigger volume).
 * CollectStone() adds the stone to CollectedStones, fires OnStoneCollected,
 * and checks if all 31 are now collected.
 *
 * HOW PLAYBACK WORKS
 * ───────────────────
 * VMemoryStoneWidget calls PlayStone(StoneID) when the player presses Play.
 * PlayStone() validates the stone is collected, calls
 * VCinematicManager::PlayCinematic(Data->PlaybackContent), marks the stone
 * as played in PlayedStones, sets SetsFlag if assigned, and fires
 * VSevenfoldTracker if bTriggersSevenfoldMotif is true.
 *
 * SAVE INTEGRATION
 * ─────────────────
 * CollectedStones → FVWorldSaveData::MemoryStonesCollected (already in save game).
 * PlayedStones    → FVWorldSaveData::MemoryStonesPlayed (added Phase 23).
 * VSaveManager calls SaveToSaveGame() and LoadFromSaveGame() during save/load.
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Create BP_VMemoryStoneManager (child of UVMemoryStoneManager).
 * In class defaults, assign all 31 StoneDataAssets entries.
 * Bind OnAllMemoryStonesCollected → notify VAchievementManager.
 *
 * GDD reference: § 1 — The Vethran Civilization (Memory Stones)
 * Phase 23 — Memory Stone System
 */
UCLASS()
class VALDRUUN_API UVMemoryStoneManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UPROPERTY: DESIGNER-ASSIGNED DATA ASSETS
    // Set in the Blueprint subclass's class defaults — same pattern as
    // VExperienceManager::LevelUpDataAssets, VBestiaryManager::BestiaryDataAssets.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All 31 Memory Stone data assets.
     * Assign every DA_MemoryStone_01 through DA_MemoryStone_31 here in
     * BP_VMemoryStoneManager class defaults.
     * Order in this array does NOT matter — the manager builds an internal map
     * from StoneID and sorts by SequenceNumber on demand.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory Stones")
    TArray<TObjectPtr<UVMemoryStoneData>> StoneDataAssets;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when a stone is collected for the first time.
     * Bind from Blueprint HUD or widget to show a collection notification.
     */
    UPROPERTY(BlueprintAssignable, Category = "Memory Stones")
    FVOnMemoryStoneCollected OnStoneCollected;

    /**
     * Fires when a stone playback begins.
     * Bind from Blueprint HUD to hide HUD elements during playback.
     */
    UPROPERTY(BlueprintAssignable, Category = "Memory Stones")
    FVOnMemoryStonePlaybackStarted OnStonePlaybackStarted;

    /**
     * Fires once when all 31 stones have been collected (not played — collected).
     * VAchievementManager and NG+ manager bind to this.
     */
    UPROPERTY(BlueprintAssignable, Category = "Memory Stones")
    FVOnAllMemoryStonesCollected OnAllMemoryStonesCollected;


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Builds the StoneID → UVMemoryStoneData lookup map from StoneDataAssets.
     * Logs warnings for null or empty-ID entries.
     * Called automatically by the subsystem system when the game instance starts.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Called when the game instance shuts down.
     * No cleanup needed — the lookup map is freed automatically.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // COLLECTION API
    // Called by in-world stone actors / trigger volumes when the player
    // touches a Memory Stone for the first time.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Records that the player has collected a Memory Stone.
     * If this is the first collection, adds it to CollectedStones and fires
     * OnStoneCollected. Subsequent calls for an already-collected stone are silent.
     * Also checks if this brings the total to MemoryStoneTotal (31) and fires
     * OnAllMemoryStonesCollected if so (fires at most once per playthrough).
     *
     * @param StoneID  The StoneID of the collected stone. Must not be None.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Stones")
    void CollectStone(FName StoneID);


    // ─────────────────────────────────────────────────────────────────────
    // PLAYBACK API
    // Called by VMemoryStoneWidget when the player selects Play.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Plays back a collected Memory Stone via VCinematicManager.
     *
     * Steps:
     *   1. Validates StoneID is collected (logs error and returns if not).
     *   2. Looks up UVMemoryStoneData; logs error if asset is null.
     *   3. Validates PlaybackContent is set; logs error if null.
     *   4. Fires OnStonePlaybackStarted(StoneID).
     *   5. Calls VCinematicManager::PlayCinematic(Data->PlaybackContent).
     *   6. Marks the stone as played (adds to PlayedStones).
     *   7. If SetsFlag is set AND this is the first playback, calls
     *      VQuestManager::SetFlag(SetsFlag, 1).
     *   8. If bTriggersSevenfoldMotif, calls
     *      VSevenfoldTracker::NotifyMotifAppearance(Data->MotifScene).
     *
     * Note: Stones that have already been played can be replayed freely —
     *       PlayedStones tracks first-play for the unplayed indicator only.
     *       VQuestManager flag is only set once (check before calling SetFlag).
     *
     * @param StoneID  The StoneID to play. Must already be in CollectedStones.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Stones")
    void PlayStone(FName StoneID);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY API
    // Used by VMemoryStoneWidget and the gallery system.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the player has collected this stone.
     * Uncollected stones show as silhouettes in the gallery.
     *
     * @param StoneID  The StoneID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stones")
    bool IsStoneCollected(FName StoneID) const;

    /**
     * Returns true if the player has played this stone at least once.
     * Played stones do not show the UnplayedIndicatorIcon glow in the gallery.
     *
     * @param StoneID  The StoneID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stones")
    bool IsstonePlayed(FName StoneID) const;

    /**
     * Returns the data asset for the given StoneID.
     * Returns nullptr if StoneID is not registered (logs a warning).
     * Widget uses this to populate the detail view when a stone is selected.
     *
     * @param StoneID  The StoneID to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stones")
    UVMemoryStoneData* GetStoneData(FName StoneID) const;

    /**
     * Returns all 31 registered stone data assets sorted by SequenceNumber (ascending).
     * VMemoryStoneWidget calls this once to build the full gallery grid in narrative order.
     * Uncollected entries are included — the widget decides display mode (silhouette vs normal).
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stones")
    TArray<UVMemoryStoneData*> GetAllStonesOrdered() const;

    /**
     * Returns only the stones the player has collected so far, sorted by SequenceNumber.
     * Convenience method for progress counters and export to other systems.
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stones")
    TArray<UVMemoryStoneData*> GetCollectedStonesOrdered() const;

    /**
     * Returns the number of stones the player has collected (0–31).
     * Paired with MemoryStoneTotal constant for progress display.
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stones")
    int32 GetCollectedCount() const;

    /**
     * Returns true if the player has collected all 31 Memory Stones.
     * Equivalent to GetCollectedCount() >= MemoryStoneTotal, but checks
     * the constant from VGameConstants.h so the widget doesn't need it.
     */
    UFUNCTION(BlueprintPure, Category = "Memory Stones")
    bool AreAllStonesCollected() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD
    // Called by VSaveManager during CollectSaveData() and DistributeLoadedData().
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Copies CollectedStones (TSet → TArray) and PlayedStones into the save game.
     * CollectedStones → SaveGame->WorldData.MemoryStonesCollected
     * PlayedStones    → SaveGame->WorldData.MemoryStonesPlayed
     *
     * @param SaveGame  Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Stones")
    void SaveToSaveGame(UVValdruunSaveGame* SaveGame) const;

    /**
     * Restores CollectedStones and PlayedStones from a loaded save game.
     * Does NOT re-fire OnStoneCollected or OnAllMemoryStonesCollected —
     * those were already seen before saving.
     * Sets bAllStonesCollectedEventFired = true if 31 collected on load
     * so the event cannot double-fire in the same session.
     *
     * @param SaveGame  Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Stones")
    void LoadFromSaveGame(const UVValdruunSaveGame* SaveGame);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * StoneID → UVMemoryStoneData* map built from StoneDataAssets in Initialize().
     * O(1) lookup — avoids linear scans on every CollectStone() / PlayStone() call.
     * Not serialized — rebuilt from the data assets every boot.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVMemoryStoneData>> StoneMap;

    /**
     * Set of StoneIDs the player has collected in this playthrough.
     * Serialized via FVWorldSaveData::MemoryStonesCollected.
     */
    TSet<FName> CollectedStones;

    /**
     * Set of StoneIDs the player has played at least once in this playthrough.
     * Drives the unplayed indicator glow in the gallery.
     * Serialized via FVWorldSaveData::MemoryStonesPlayed.
     */
    TSet<FName> PlayedStones;

    /**
     * Guards against firing OnAllMemoryStonesCollected more than once per session.
     * Set to true when the event fires, and also when LoadFromSaveGame() finds
     * all 31 already collected (so load does not re-fire the event).
     */
    bool bAllStonesCollectedEventFired = false;
};
