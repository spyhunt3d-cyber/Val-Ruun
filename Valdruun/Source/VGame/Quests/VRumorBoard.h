#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VRumorData.h"
#include "VRumorBoard.generated.h"

// Forward declarations — full headers in .cpp only.
class UVQuestManager;
class UVChapterStateMachine;

// Broadcast when the player reads a rumor from a city board.
// RumorID: the rumor that was just read. CityID: the city board it was on.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRumorRead, FName, RumorID, FName, CityID);

// Broadcast when reading a rumor causes a topic's threshold to be crossed,
// unlocking a Hidden Quest Chain. QuestFlag: the flag set in VQuestManager.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHiddenQuestUnlocked, FName, Topic, FName, QuestFlag);

// Broadcast when a city board is repopulated (after chapter transition or city entry).
// CityID: which city's board changed.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRumorBoardRefreshed, FName, CityID);


/**
 * UVRumorBoard
 *
 * A UGameInstanceSubsystem that manages all Rumor Boards across every city.
 *
 * WHAT IS A RUMOR BOARD (GDD § 18)?
 * ───────────────────────────────────
 * A Rumor Board is a notice board separate from the Guild Post commission board.
 * It displays vague lore fragments — overheard gossip, posted notices, unsigned notes.
 * The player reads them by interacting with the board. Rumors do NOT appear in the
 * quest journal and are never described as "quests."
 *
 * BOARD ROTATION
 * ──────────────
 * Each city shows RumorBoardSlotCount (3) rumors at a time (VGameConstants.h).
 * Boards rotate on chapter transitions via OnChapterChanged. The system clears
 * stale boards and the designer's Blueprint calls SetCityBoard() with new entries
 * for the incoming chapter. Boards can also be refreshed on first city visit.
 *
 * TOPIC THRESHOLD — HIDDEN QUEST CHAINS
 * ───────────────────────────────────────
 * Rumors are grouped by Topic. When the player has read RumorTopicUnlockThreshold
 * (3) rumors with the same Topic, VRumorBoard fires OnHiddenQuestUnlocked and sets
 * the relevant UnlocksQuestFlag in VQuestManager. The quest system picks this up
 * to make the Hidden Quest Chain available. Hidden quests never show on the main
 * board — they appear via a separate UI trigger (quest contact, anonymous note, etc).
 *
 * Each city is guaranteed to have at least one hidden quest chain seeded through
 * its rumor set (designer responsibility in DataAssets).
 *
 * RUMOR TEXT FORMAT
 * ──────────────────
 * Rumor text is authored in UVRumorData::RumorText as FText. It is always vague
 * and suggestive, never a direct quest description:
 *   "Foxfen scouts were seen near the deep jungle ridge again."
 *   "Someone tore pages from the Thymerel archive — the wet-ink kind."
 *
 * CHAPTER GATING
 * ────────────────
 * GetAvailableRumors() filters out rumors with RequiredChapter > current chapter.
 * This prevents spoiler content appearing before the story has established the context.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager serializes ReadRumorIDs (TSet<FName>) to preserve rumor history.
 *
 * GDD reference: § 18 — Guild System (Rumor Board)
 * Phase 54
 */
UCLASS()
class VGAME_API UVRumorBoard : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes with empty boards and no read history.
     * VSaveManager populates ReadRumorIDs on load via RestoreFromSaveData().
     * VChapterStateMachine::OnChapterChanged is bound here to auto-clear boards
     * on each chapter transition so designers can repopulate via SetCityBoard().
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Unbinds the chapter-changed delegate before destruction.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // BOARD MANAGEMENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Replace the complete rumor set for a city's board.
     * Called by game logic when entering a city or after a chapter transition.
     * Existing un-read rumors for this city are discarded; already-read rumor
     * history is preserved in ReadRumorIDs.
     *
     * Broadcasts OnRumorBoardRefreshed for the given city.
     *
     * @param CityID    The city whose board is being set.
     * @param NewRumors DataAssets to post on this board. Count is capped to
     *                  RumorBoardSlotCount (3) — extra entries are ignored.
     */
    UFUNCTION(BlueprintCallable, Category = "Rumor Board")
    void SetCityBoard(FName CityID, const TArray<UVRumorData*>& NewRumors);

    /**
     * Returns the DataAssets currently posted on a city's board.
     * Filters out rumors the player has already read AND rumors whose
     * RequiredChapter exceeds the current chapter index.
     * The returned array is what the Rumor Board UI widget displays.
     *
     * @param CityID     The city to query.
     * @return           Available (unread, chapter-gated) rumors on this board.
     */
    UFUNCTION(BlueprintPure, Category = "Rumor Board")
    TArray<UVRumorData*> GetAvailableRumors(FName CityID) const;

    /**
     * Returns ALL rumors on a city's board (read and unread), including
     * chapter-gated ones. Used by editor tools and debug views only.
     *
     * @param CityID  The city to query.
     */
    UFUNCTION(BlueprintPure, Category = "Rumor Board")
    TArray<UVRumorData*> GetAllBoardRumors(FName CityID) const;

    /**
     * Clear all boards for all cities.
     * Called internally on chapter transition so designers repopulate via SetCityBoard().
     * Can also be called from Blueprint to force a board reset.
     */
    UFUNCTION(BlueprintCallable, Category = "Rumor Board")
    void ClearAllBoards();


    // ─────────────────────────────────────────────────────────────────────
    // RUMOR READING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Record that the player has read a rumor.
     * Has no effect if the rumor has already been read (guard against double-fire).
     *
     * On first read:
     *   1. Adds RumorID to ReadRumorIDs.
     *   2. Sets a decision flag in VQuestManager: "RumorRead_<RumorID>" → 1.
     *      Allows quest scripts to check whether a specific rumor was seen.
     *   3. Calls CheckTopicThreshold() to test for Hidden Quest unlock.
     *   4. Broadcasts OnRumorRead.
     *
     * @param RumorID  The FName RumorID of the UVRumorData that was read.
     * @param CityID   The city board the player read it from (for the delegate).
     */
    UFUNCTION(BlueprintCallable, Category = "Rumor Board")
    void ReadRumor(FName RumorID, FName CityID);

    /**
     * Returns true if the player has already read this rumor.
     *
     * @param RumorID  The rumor to check.
     */
    UFUNCTION(BlueprintPure, Category = "Rumor Board")
    bool HasReadRumor(FName RumorID) const;

    /**
     * Returns how many rumors on the given Topic the player has read.
     * VRumorBoard counts across all cities — topic accumulation is global.
     *
     * @param Topic  The topic FName to count (e.g. "FoxfenClan").
     */
    UFUNCTION(BlueprintPure, Category = "Rumor Board")
    int32 GetReadRumorCountForTopic(FName Topic) const;

    /**
     * Returns all RumorIDs the player has read.
     * VSaveManager calls this to serialize ReadRumorIDs into the save file.
     */
    UFUNCTION(BlueprintPure, Category = "Rumor Board")
    TArray<FName> GetAllReadRumorIDs() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore rumor read history from a save file.
     * Called by VSaveManager when loading a game. Does NOT restore board contents —
     * those are re-set by the level when the player returns to each city.
     *
     * @param SavedReadRumorIDs  All rumor IDs the player had read at save time.
     */
    UFUNCTION(BlueprintCallable, Category = "Rumor Board")
    void RestoreFromSaveData(const TArray<FName>& SavedReadRumorIDs);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Broadcast when the player reads a rumor. UI removes it from the board display. */
    UPROPERTY(BlueprintAssignable, Category = "Rumor Board")
    FOnRumorRead OnRumorRead;

    /** Broadcast when a topic threshold triggers a Hidden Quest Chain unlock. */
    UPROPERTY(BlueprintAssignable, Category = "Rumor Board")
    FOnHiddenQuestUnlocked OnHiddenQuestUnlocked;

    /** Broadcast when a city board is repopulated via SetCityBoard(). */
    UPROPERTY(BlueprintAssignable, Category = "Rumor Board")
    FOnRumorBoardRefreshed OnRumorBoardRefreshed;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All rumor DataAssets currently posted on each city's board.
     * Key = CityID. Value = array of up to RumorBoardSlotCount rumor assets.
     * Cleared on chapter transition and repopulated by Blueprint/level designers.
     */
    // TMap<K,TArray<V>> cannot be a UPROPERTY. DataAsset refs kept alive by the DataRegistry.
    TMap<FName, TArray<TObjectPtr<UVRumorData>>> CityBoards;

    /**
     * RumorIDs the player has read.
     * TSet for O(1) HasReadRumor() lookups. Serialized as TArray for save/load.
     */
    UPROPERTY()
    TSet<FName> ReadRumorIDs;

    /**
     * Per-topic count of read rumors, updated by ReadRumor().
     * Used by CheckTopicThreshold() to detect when a topic crosses the unlock point.
     * Key = Topic. Value = count of distinct rumors read for that topic.
     */
    UPROPERTY()
    TMap<FName, int32> ReadCountByTopic;

    /**
     * Topics that have already triggered a Hidden Quest unlock.
     * Prevents re-firing OnHiddenQuestUnlocked if the player somehow reads a fourth
     * rumor on the same topic (e.g. after a board refresh adds a new one).
     */
    UPROPERTY()
    TSet<FName> UnlockedTopics;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called after ReadRumor() increments the topic count.
     * If the count has reached RumorTopicUnlockThreshold for the given topic
     * and the topic has not already been unlocked, searches all read rumor
     * DataAssets for any non-None UnlocksQuestFlag in that topic group and
     * sets them in VQuestManager, then broadcasts OnHiddenQuestUnlocked.
     *
     * @param Topic  The topic to check.
     */
    void CheckTopicThreshold(FName Topic);

    /**
     * Searches all city boards for a rumor DataAsset whose RumorID matches.
     * Returns nullptr if the rumor is not currently on any board.
     * Used by CheckTopicThreshold to iterate unlocksQuestFlag values.
     *
     * @param InRumorID  The rumor to find.
     */
    UVRumorData* FindRumorOnAnyBoard(FName InRumorID) const;

    /**
     * Handler bound to UVChapterStateMachine::OnChapterChanged.
     * Calls ClearAllBoards() so the board state resets at each chapter transition.
     * Blueprint-side logic then repopulates boards via SetCityBoard().
     *
     * @param OldChapterIndex  Chapter index before the transition (unused).
     * @param NewChapterIndex  Chapter index after the transition (unused).
     */
    UFUNCTION()
    void HandleChapterChanged(int32 OldChapterIndex, int32 NewChapterIndex);

    /**
     * Lazy accessor for UVQuestManager. Fetches from the game instance.
     * Returns nullptr (with error log) if the subsystem is unavailable.
     */
    UVQuestManager* GetQuestManager() const;

    /**
     * Returns the current chapter index from UVChapterStateMachine.
     * Returns 0 as a safe fallback if the subsystem is unavailable.
     */
    int32 GetCurrentChapterIndex() const;
};
