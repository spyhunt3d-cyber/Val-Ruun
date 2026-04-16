#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"          // EVQuestJournalTab, EVQuestSortFilter
#include "VQuestJournalWidget.generated.h"

// Forward declarations — full includes in .cpp
class UVQuestManager;

// ─────────────────────────────────────────────────────────────────────────────
// DATA STRUCTS
// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVQuestJournalEntry
 *
 * Flattened snapshot of one quest's state for display in VQuestJournalWidget.
 * Built from FVQuestInstance + UVQuestData at the moment the journal is opened
 * or the filter changes. Blueprint reads fields directly — no C++ computation
 * is required inside the widget.
 */
USTRUCT(BlueprintType)
struct FVQuestJournalEntry
{
    GENERATED_BODY()

    /** Unique quest ID — used to call SelectEntry() and SetTrackedQuest(). */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    FName QuestID;

    /** Localized display name shown in the quest list row. */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    FText DisplayName;

    /**
     * Text of the first incomplete objective, or a completion summary.
     * Gives the player a quick "what to do next" without opening the detail view.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    FText CurrentObjectiveText;

    /** City or region where the quest was received. */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    FText GuildCityOrigin;

    /** FName of the NPC who gave this quest (NAME_None for story quests). */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    FName QuestGiverNPCID;

    /** Tier 1–5 (Iron/Bronze/Silver/Gold/BlackMark). Used for sort-by-tier. */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    int32 QuestTier = 1;

    /** Quest category — drives sort-by-type. */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    bool bIsGuildCommission = false;

    /** True if this quest has a real-time expiry countdown. */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    bool bHasTimeLimit = false;

    /**
     * Remaining time in-game seconds (valid only when bHasTimeLimit = true).
     * VGuildQuestTimerWidget reads this to initialise its countdown.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    float TimeRemainingSeconds = 0.f;

    /** Total time limit when the quest was accepted (for percentage display). */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    float TotalTimeLimitSeconds = 0.f;

    /** For Completed/Failed quests: short sentence describing the outcome. */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    FText OutcomeText;

    /** Text preview of the quest's gold/XP rewards (shown in active rows). */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    FText RewardPreviewText;
};

/**
 * FVQuestObjectiveEntry
 *
 * One objective row for the detail panel shown when a quest is selected.
 * Blueprint uses bIsCompleted to render a checkmark or in-progress icon.
 */
USTRUCT(BlueprintType)
struct FVQuestObjectiveEntry
{
    GENERATED_BODY()

    /** ID of this objective — matches FName keys in VQuestData. */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    FName ObjectiveID;

    /** Localized text shown in the detail panel (e.g. "Speak to Elder Bram"). */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    FText ObjectiveText;

    /** True if CompleteObjective() has been called for this objective ID. */
    UPROPERTY(BlueprintReadOnly, Category = "Quest Journal")
    bool bIsCompleted = false;
};


// ─────────────────────────────────────────────────────────────────────────────
// WIDGET
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVQuestJournalWidget
 *
 * Full quest log for the pause menu. Shows Active / Completed / Narrative Log tabs.
 *
 * LAYOUT (implemented in Blueprint subclass)
 * ─────────────────────────────────────────────
 * Tab bar:      Active | Completed | Narrative Log
 * Quest list:   Scrollable, one VQuestJournalEntryWidget per quest.
 * Detail panel: Appears on SelectEntry(); shows all objectives + reward info.
 * Sort row:     Drop-down or button strip wired to SetSortFilter().
 *
 * DATA FLOW
 * ──────────
 * OpenJournal() → reads VQuestManager → fires OnJournalOpened with three lists.
 * SetActiveTab() → fires OnTabChanged; Blueprint swaps the visible list.
 * SelectEntry() → fires OnQuestEntrySelected with full objective detail.
 * SetTrackedQuest() → calls VQuestManager::SetTrackedQuest(); updates HUD tracker.
 * SetSortFilter() → re-sorts the active list in C++; fires OnFilteredListReady.
 * CloseJournal() → fires OnJournalClosed; Blueprint removes from viewport.
 *
 * Phase 84 — Quest Journal, Narrative Log
 * GDD reference: § 5.1 — Quest System
 */
UCLASS(Abstract)
class VGAME_API UVQuestJournalWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the journal and build all three entry lists.
     * Reads the live state from UVQuestManager — never caches between sessions.
     * Fires OnJournalOpened after building the lists.
     */
    UFUNCTION(BlueprintCallable, Category = "Quest Journal")
    void OpenJournal();

    /**
     * Close the journal and fire OnJournalClosed.
     * Blueprint plays the close animation, then calls RemoveFromParent.
     */
    UFUNCTION(BlueprintCallable, Category = "Quest Journal")
    void CloseJournal();


    // ─────────────────────────────────────────────────────────────────────
    // NAVIGATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Switch to the given tab.
     * Fires OnTabChanged so Blueprint shows the correct scroll list.
     *
     * @param NewTab  Active, Completed, or Log (Narrative).
     */
    UFUNCTION(BlueprintCallable, Category = "Quest Journal")
    void SetActiveTab(EVQuestJournalTab NewTab);

    /**
     * Select a quest and show its detail panel.
     * Builds the full objective list from VQuestManager and fires
     * OnQuestEntrySelected with the entry data and objective list.
     *
     * @param QuestID  Must exist in one of the three journal lists.
     */
    UFUNCTION(BlueprintCallable, Category = "Quest Journal")
    void SelectEntry(FName QuestID);

    /**
     * Mark a quest as the player's tracked quest.
     * Calls VQuestManager::SetTrackedQuest() then refreshes the HUD tracker.
     *
     * @param QuestID  The quest to track (NAME_None = clear tracking).
     */
    UFUNCTION(BlueprintCallable, Category = "Quest Journal")
    void SetTrackedQuest(FName QuestID);

    /**
     * Apply a sort/filter to the active quest list.
     * Rebuilds and re-sorts ActiveEntries, then fires OnFilteredListReady.
     *
     * @param Filter  Sort mode from EVQuestSortFilter.
     */
    UFUNCTION(BlueprintCallable, Category = "Quest Journal")
    void SetSortFilter(EVQuestSortFilter Filter);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the currently active tab. Blueprint uses this to restore state. */
    UFUNCTION(BlueprintPure, Category = "Quest Journal")
    EVQuestJournalTab GetActiveTab() const { return CurrentTab; }

    /** Returns the FName of the currently tracked quest (NAME_None if none). */
    UFUNCTION(BlueprintPure, Category = "Quest Journal")
    FName GetTrackedQuestID() const { return TrackedQuestID; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by OpenJournal() after all three lists are built.
     * Blueprint populates the scroll lists and restores the last active tab.
     *
     * @param ActiveQuests     In-progress quests (sorted by default order).
     * @param CompletedQuests  Finished quests (newest first).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Journal")
    void OnJournalOpened(const TArray<FVQuestJournalEntry>& ActiveQuests,
                         const TArray<FVQuestJournalEntry>& CompletedQuests);

    /**
     * Fired by CloseJournal().
     * Blueprint plays the close animation, then calls RemoveFromParent.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Journal")
    void OnJournalClosed();

    /**
     * Fired by SetActiveTab().
     * Blueprint toggles visibility between the Active list, Completed list,
     * and Narrative Log panel.
     *
     * @param NewTab  The tab now selected.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Journal")
    void OnTabChanged(EVQuestJournalTab NewTab);

    /**
     * Fired by SelectEntry().
     * Blueprint populates the detail panel on the right side of the journal.
     *
     * @param Entry       Full journal entry for the selected quest.
     * @param Objectives  All objectives (completed and pending) for detail display.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Journal")
    void OnQuestEntrySelected(const FVQuestJournalEntry& Entry,
                              const TArray<FVQuestObjectiveEntry>& Objectives);

    /**
     * Fired by SetSortFilter() after the active list is re-sorted.
     * Blueprint rebuilds the Active scroll list from the new order.
     *
     * @param SortedActiveQuests  Active entries in the new sorted order.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Journal")
    void OnFilteredListReady(const TArray<FVQuestJournalEntry>& SortedActiveQuests);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build a FVQuestJournalEntry from a live FVQuestInstance.
     * Reads objective text and reward preview from the DataAsset.
     */
    FVQuestJournalEntry BuildEntryFromInstance(const struct FVQuestInstance& Instance) const;

    /**
     * Build the full objective entry list for a selected quest.
     * Pairs each ObjectiveID with its display text and completion flag.
     */
    TArray<FVQuestObjectiveEntry> BuildObjectiveList(const struct FVQuestInstance& Instance) const;

    /**
     * Apply CurrentSortFilter to ActiveEntries, returning a sorted copy.
     * Does not modify ActiveEntries — sorting is non-destructive.
     */
    TArray<FVQuestJournalEntry> SortEntries(const TArray<FVQuestJournalEntry>& Entries) const;

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached reference to the quest manager. Set in NativeConstruct. */
    UPROPERTY()
    TObjectPtr<UVQuestManager> CachedQuestMgr;

    /** Snapshot of active quest entries built by OpenJournal(). */
    TArray<FVQuestJournalEntry> ActiveEntries;

    /** Snapshot of completed quest entries built by OpenJournal(). */
    TArray<FVQuestJournalEntry> CompletedEntries;

    /** Currently visible tab (Active by default). */
    EVQuestJournalTab CurrentTab = EVQuestJournalTab::Active;

    /** Current sort/filter applied to the Active list. */
    EVQuestSortFilter CurrentSortFilter = EVQuestSortFilter::Default;

    /** FName of the quest currently set as the HUD tracker target. */
    FName TrackedQuestID = NAME_None;
};
