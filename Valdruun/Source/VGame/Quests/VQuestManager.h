#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VQuestData.h"
#include "VQuestManager.generated.h"

// Broadcast when a quest starts.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestStarted, FName, QuestID);

// Broadcast when a single objective within a quest is completed.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnObjectiveCompleted, FName, QuestID, FName, ObjectiveID);

// Broadcast when an entire quest finishes (all objectives done).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestCompleted, FName, QuestID);

// Broadcast when a decision flag changes value (e.g. major story choice made).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDecisionFlagChanged, FName, FlagName, int32, NewValue);

// Broadcast when the player changes which quest they are tracking on the HUD.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTrackedQuestChanged, FName, QuestID);


/**
 * FVQuestInstance
 *
 * The runtime state of a single active or completed quest.
 * Stored in VQuestManager's ActiveQuests array.
 *
 * QuestData is the static definition (DataAsset). CompletedObjectiveIDs tracks
 * runtime progress. When all ObjectiveIDs from QuestData are completed, the
 * quest is marked done and moved to CompletedQuests.
 */
USTRUCT(BlueprintType)
struct FVQuestInstance
{
    GENERATED_BODY()

    /**
     * The static DataAsset that defines this quest's objectives, rewards, and flags.
     * Set when StartQuest() creates the instance.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Quest")
    TObjectPtr<UVQuestData> QuestData = nullptr;

    /**
     * Which objectives in QuestData->ObjectiveIDs have been completed.
     * Stored as a TArray rather than TSet so it is Blueprint-accessible
     * and serializable without conversion.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Quest")
    TArray<FName> CompletedObjectiveIDs;

    /** True once all objectives are done. Set by VQuestManager::TryCompleteQuest(). */
    UPROPERTY(BlueprintReadOnly, Category = "Quest")
    bool bIsCompleted = false;

    /** Convenience: returns true if this instance holds valid quest data. */
    bool IsValid() const { return QuestData != nullptr; }
};


/**
 * UVQuestManager
 *
 * A UGameInstanceSubsystem that is the central hub for all quest state.
 * Lives for the entire game session so quest progress persists across levels.
 *
 * WHAT THIS MANAGES
 * ──────────────────
 * • Active quests (FVQuestInstance per running quest)
 * • Completed quest IDs (TSet for O(1) lookup)
 * • Decision flags (TMap<FName, int32>) — THE most critical data in the game
 *   These flags determine the True Ending path. Never clear them.
 * • First-city-visit tracking (fires auto-save once per city)
 *
 * DECISION FLAGS (ARCHITECTURE.md § 6)
 * ──────────────────────────────────────
 * Flags are simple key/int pairs that capture every major story choice.
 * Examples from the GDD:
 *   "MissingMiller_Choice"   → 0=arrested, 1=informant, 2=escaped
 *   "KaelBossFight_Path"     → 0=silent, 1=path B, 2=path C (True Ending), 3=path D
 *   "TrueEnding_Eligible"    → 0 or 1
 *   "KaelsEmber_Obtained"    → 0 or 1
 *
 * TRUE ENDING ELIGIBILITY
 * ────────────────────────
 * IsTrueEndingEligible() checks:
 *   • KaelBossFight_Path == 2  (Path C chosen)
 *   • KaelsEmber_Obtained == 1 (Kael's Ember in possession)
 *   • TrueEnding_Eligible == 1 (manually set by story event)
 *   Additional checks (companion Bond items, Noxvael dossier) are verified
 *   by VInventoryComponent and VApprovalSystem respectively.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager serializes:
 *   • CompletedQuests (TSet → TArray for serialization)
 *   • DecisionFlags (TMap<FName, int32>)
 *   • Active quest progress (FVQuestInstance array)
 *   • FirstCityVisits (TSet<FName>)
 *
 * GDD reference:       §§ 11.2, 5.1 — Decision Flags, Quest XP
 * ARCHITECTURE.md ref: § 6 — VQuestManager
 */
UCLASS()
class VGAME_API UVQuestManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes the quest manager with empty state.
     * VSaveManager will populate saved data via RestoreFromSaveData() on load.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // QUEST LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Start a quest by loading its DataAsset and creating a runtime instance.
     * No-op if the quest is already active or already completed.
     * Validates all PrerequisiteFlags before starting.
     * Broadcasts OnQuestStarted on success.
     *
     * Phase 6 TODO: look up UVQuestData via AssetManager by QuestID rather than
     * requiring the caller to pass the DataAsset. For now, the DataAsset is
     * passed directly.
     *
     * @param InQuestData  The DataAsset for the quest to start. Must not be null.
     * @return             True if the quest was started successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Quests")
    bool StartQuest(UVQuestData* InQuestData);

    /**
     * Checks whether a quest can be started right now.
     * Returns false if: the quest is already active, already complete, or any
     * prerequisite flag condition is not met.
     *
     * @param InQuestData  The DataAsset to check. Must not be null.
     * @return             True if StartQuest() would succeed.
     */
    UFUNCTION(BlueprintPure, Category = "Quests")
    bool CanStartQuest(const UVQuestData* InQuestData) const;

    /**
     * Mark a single quest objective as completed.
     * If all objectives in the quest are now done, auto-completes the quest
     * (applies rewards via FlagsSetOnComplete, broadcasts OnQuestCompleted).
     * No-op if the objective is already done or the quest isn't active.
     * Broadcasts OnObjectiveCompleted on success.
     *
     * @param QuestID     The quest containing the objective.
     * @param ObjectiveID The objective ID to mark complete.
     * @return            True if the objective was newly completed.
     */
    UFUNCTION(BlueprintCallable, Category = "Quests")
    bool CompleteObjective(FName QuestID, FName ObjectiveID);

    /**
     * Directly mark a quest as completed, bypassing objective checks.
     * Use this for quests that complete via a single script event rather
     * than incremental objectives (e.g. "Talk to Bram" quests).
     * Applies all FlagsSetOnComplete and broadcasts OnQuestCompleted.
     * No-op if the quest isn't currently active.
     *
     * @param QuestID  The quest to complete.
     * @return         True if the quest was completed.
     */
    UFUNCTION(BlueprintCallable, Category = "Quests")
    bool ForceCompleteQuest(FName QuestID);


    // ─────────────────────────────────────────────────────────────────────
    // QUEST QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns true if the quest is currently in the active quest list. */
    UFUNCTION(BlueprintPure, Category = "Quests")
    bool IsQuestActive(FName QuestID) const;

    /** Returns true if the quest has been completed (in CompletedQuests set). */
    UFUNCTION(BlueprintPure, Category = "Quests")
    bool IsQuestComplete(FName QuestID) const;

    /**
     * Returns the active quest instance for the given ID, or an invalid instance
     * if the quest is not currently active.
     * The caller should check FVQuestInstance::IsValid() before using the result.
     *
     * @param QuestID  The quest to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Quests")
    FVQuestInstance GetActiveQuestInstance(FName QuestID) const;

    /**
     * Returns all currently active quests.
     * VQuestJournalWidget calls this to populate the journal list.
     */
    UFUNCTION(BlueprintPure, Category = "Quests")
    TArray<FVQuestInstance> GetAllActiveQuests() const;

    /** Returns all completed quest IDs (for UI, save/load, and NG+ tracking). */
    UFUNCTION(BlueprintPure, Category = "Quests")
    TArray<FName> GetAllCompletedQuestIDs() const;

    // ─────────────────────────────────────────────────────────────────────
    // QUEST TRACKING (HUD PIN)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the quest currently pinned to the HUD tracker.
     * Pass NAME_None to clear the tracked quest.
     * Broadcasts OnTrackedQuestChanged so VQuestTrackerWidget refreshes.
     *
     * @param QuestID  The quest to track, or NAME_None to stop tracking.
     */
    UFUNCTION(BlueprintCallable, Category = "Quests")
    void SetTrackedQuest(FName QuestID);

    /**
     * Returns the QuestID currently pinned to the HUD tracker.
     * NAME_None if no quest is being tracked.
     */
    UFUNCTION(BlueprintPure, Category = "Quests")
    FName GetTrackedQuestID() const { return TrackedQuestID; }

    /**
     * Returns the UVQuestData DataAsset for the given active quest.
     * Returns nullptr if the quest is not currently active.
     *
     * @param QuestID  The active quest to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Quests")
    UVQuestData* GetQuestData(FName QuestID) const;

    /**
     * Returns the index of the first uncompleted objective in the given quest.
     * Returns 0 if the quest is not active or has no objectives.
     * Used by VQuestTrackerWidget to show the correct current objective text.
     *
     * @param QuestID  The active quest to query.
     */
    UFUNCTION(BlueprintPure, Category = "Quests")
    int32 GetActiveObjectiveIndex(FName QuestID) const;

    /**
     * Returns true if the given objective has been completed in the active quest.
     *
     * @param QuestID     The quest.
     * @param ObjectiveID The objective to check.
     */
    UFUNCTION(BlueprintPure, Category = "Quests")
    bool IsObjectiveComplete(FName QuestID, FName ObjectiveID) const;


    // ─────────────────────────────────────────────────────────────────────
    // DECISION FLAGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set a named decision flag to the given integer value.
     * Use this to record major story choices, boss dialogue paths, and
     * item possession flags (e.g. "KaelsEmber_Obtained" -> 1).
     *
     * All meaningful flag names are documented in ARCHITECTURE.md § 6.
     * Do NOT invent new flag names without updating that doc.
     *
     * @param FlagName  The unique identifier for this flag.
     * @param Value     The integer value to store (meaning is flag-specific).
     */
    UFUNCTION(BlueprintCallable, Category = "Decision Flags")
    void SetFlag(FName FlagName, int32 Value);

    /**
     * Returns the current value of a flag, or 0 if the flag has never been set.
     * A return of 0 always means "not set / default state."
     *
     * @param FlagName  The flag to query.
     * @return          The stored integer value, or 0 if not found.
     */
    UFUNCTION(BlueprintPure, Category = "Decision Flags")
    int32 GetFlag(FName FlagName) const;

    /**
     * Returns true if the flag has been explicitly set (exists in the map).
     * Use when 0 is a meaningful value (e.g. a flag that must have been set,
     * even if the player chose the "0" option).
     *
     * @param FlagName  The flag to check.
     */
    UFUNCTION(BlueprintPure, Category = "Decision Flags")
    bool HasFlag(FName FlagName) const;

    /**
     * Returns the full decision flags map for serialization by VSaveManager.
     * Do NOT modify the returned map — use SetFlag() for all writes.
     */
    UFUNCTION(BlueprintPure, Category = "Decision Flags")
    TMap<FName, int32> GetAllDecisionFlags() const;


    // ─────────────────────────────────────────────────────────────────────
    // TRUE ENDING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the player is currently eligible for the True Ending.
     *
     * True Ending requires ALL of:
     *   1. KaelBossFight_Path == 2  (Path C — the story-correct choice)
     *   2. KaelsEmber_Obtained == 1  (Kael's Ember key item obtained)
     *   3. TrueEnding_Eligible == 1  (set by the story at the correct moment)
     *
     * Additional checks (companion Bond items, Noxvael dossier delivered correctly)
     * must be verified separately via VApprovalSystem and VInventoryComponent.
     *
     * This is the most important flag check in the entire game. Read it carefully.
     */
    UFUNCTION(BlueprintPure, Category = "Decision Flags")
    bool IsTrueEndingEligible() const;


    // ─────────────────────────────────────────────────────────────────────
    // CITY VISIT TRACKING (Auto-Save Trigger)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Record that the player has visited a city for the first time.
     * Returns true if this was a new visit (auto-save should fire).
     * Returns false if the city was already visited (no auto-save needed).
     *
     * VSaveManager listens to this via OnFirstCityVisit to trigger auto-save.
     *
     * @param CityID  The city FName (from VCityIDs namespace in VTypes.h).
     * @return        True if this is the player's first visit to this city.
     */
    UFUNCTION(BlueprintCallable, Category = "Quests")
    bool RecordCityVisit(FName CityID);

    /**
     * Returns true if the player has previously visited this city.
     *
     * @param CityID  The city FName to check.
     */
    UFUNCTION(BlueprintPure, Category = "Quests")
    bool HasVisitedCity(FName CityID) const;

    /**
     * Returns all city IDs the player has visited for the first time.
     * VSaveManager calls this to serialize FirstCityVisits into the save file.
     */
    UFUNCTION(BlueprintPure, Category = "Quests")
    TArray<FName> GetAllFirstCityVisitIDs() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore all quest state from a save file.
     * Called by VSaveManager when loading a game.
     * Clears all current state before restoring.
     *
     * @param SavedCompletedQuests   Previously completed quest IDs.
     * @param SavedDecisionFlags     All decision flags from the save.
     * @param SavedCityVisits        Cities the player had already visited.
     */
    UFUNCTION(BlueprintCallable, Category = "Quests")
    void RestoreFromSaveData(const TArray<FName>& SavedCompletedQuests,
                             const TMap<FName, int32>& SavedDecisionFlags,
                             const TArray<FName>& SavedCityVisits);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Broadcast when a quest starts. VQuestJournalWidget adds the entry. */
    UPROPERTY(BlueprintAssignable, Category = "Quests")
    FOnQuestStarted OnQuestStarted;

    /** Broadcast when a single quest objective is checked off. */
    UPROPERTY(BlueprintAssignable, Category = "Quests")
    FOnObjectiveCompleted OnObjectiveCompleted;

    /** Broadcast when all objectives in a quest are complete. */
    UPROPERTY(BlueprintAssignable, Category = "Quests")
    FOnQuestCompleted OnQuestCompleted;

    /**
     * Broadcast when any decision flag is written via SetFlag().
     * VSaveManager listens to this to mark the save as dirty.
     */
    UPROPERTY(BlueprintAssignable, Category = "Decision Flags")
    FOnDecisionFlagChanged OnDecisionFlagChanged;

    /**
     * Broadcast when SetTrackedQuest() is called.
     * VQuestTrackerWidget binds to this to refresh the HUD pin immediately.
     * Payload is NAME_None when the tracked quest is cleared.
     */
    UPROPERTY(BlueprintAssignable, Category = "Quests")
    FOnTrackedQuestChanged OnTrackedQuestChanged;


private:

    /**
     * All currently in-progress quests.
     * VQuestManager does not keep completed quests here — they move to CompletedQuests.
     */
    UPROPERTY()
    TArray<FVQuestInstance> ActiveQuests;

    /**
     * The quest currently pinned to the HUD tracker.
     * NAME_None = no quest tracked. Set via SetTrackedQuest().
     * Not serialized — the tracker state is reset to NAME_None on each load
     * (player re-pins the quest they want to follow after loading).
     */
    FName TrackedQuestID = NAME_None;

    /**
     * Set of QuestIDs that have been fully completed.
     * TSet for O(1) IsQuestComplete() checks. Serialized as TArray for saves.
     */
    UPROPERTY()
    TSet<FName> CompletedQuests;

    /**
     * All major decision flags.
     * This is the single most important persistent data structure in Valdruun.
     * It determines ending paths, NPC reactions, and NG+ state.
     * Never clear this map. Only add or update entries via SetFlag().
     */
    UPROPERTY()
    TMap<FName, int32> DecisionFlags;

    /**
     * Cities the player has visited at least once.
     * Auto-save fires on the first visit to any new city (GDD § 11.1).
     */
    UPROPERTY()
    TSet<FName> FirstCityVisits;

    /**
     * Find the index of an active quest instance by QuestID.
     * Returns INDEX_NONE if the quest is not currently active.
     *
     * @param QuestID  The quest to find.
     */
    int32 FindActiveQuestIndex(FName QuestID) const;

    /**
     * Internal helper: apply all flag writes from FlagsSetOnComplete,
     * apply XP/gold rewards, and move the quest to CompletedQuests.
     * Called by both CompleteObjective() (when all objectives are done)
     * and ForceCompleteQuest().
     *
     * @param QuestIndex  Index into ActiveQuests of the quest to complete.
     */
    void FinalizeQuestCompletion(int32 QuestIndex);
};
