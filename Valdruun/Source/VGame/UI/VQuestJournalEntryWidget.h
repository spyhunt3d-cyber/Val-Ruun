#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/VQuestJournalWidget.h"   // FVQuestJournalEntry
#include "VQuestJournalEntryWidget.generated.h"

/**
 * UVQuestJournalEntryWidget
 *
 * One row in the VQuestJournalWidget scroll list.
 * Blueprint subclass drives visuals (name text, tier icon, timer bar, selected glow).
 * C++ provides InitEntry() which fires OnEntryInitialized with all the data
 * the row needs to render itself.
 *
 * TIMER SUPPORT
 * ─────────────
 * If the entry has bHasTimeLimit = true, Blueprint spawns a VGuildQuestTimerWidget
 * as a child element of this row. The FVQuestJournalEntry already contains
 * TimeRemainingSeconds and TotalTimeLimitSeconds for that purpose.
 *
 * Phase 84 — Quest Journal, Narrative Log
 */
UCLASS(Abstract)
class VGAME_API UVQuestJournalEntryWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;

    /**
     * Initialise this row with the supplied journal entry data.
     * Must be called immediately after the widget is created (before AddChild).
     * Fires OnEntryInitialized so Blueprint can populate text and icon bindings.
     *
     * @param InEntry    The quest data snapshot for this row.
     * @param bTracked   True if this is the currently tracked quest (shows tracker icon).
     */
    UFUNCTION(BlueprintCallable, Category = "Quest Journal")
    void InitEntry(const FVQuestJournalEntry& InEntry, bool bTracked = false);

    /**
     * Update the "tracked" indicator without re-initializing the whole row.
     * Called by VQuestJournalWidget when the player changes the tracked quest.
     *
     * @param bTracked  True to show tracker icon; false to hide it.
     */
    UFUNCTION(BlueprintCallable, Category = "Quest Journal")
    void SetTrackedState(bool bTracked);

    /**
     * Returns the QuestID this row was initialized with.
     * VQuestJournalWidget uses this to find which entry was clicked.
     */
    UFUNCTION(BlueprintPure, Category = "Quest Journal")
    FName GetQuestID() const { return CachedEntry.QuestID; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by InitEntry(). Blueprint binds all text blocks and icon states here.
     *
     * @param Entry    The full quest journal entry for this row.
     * @param bTracked True if the player is currently tracking this quest.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Journal")
    void OnEntryInitialized(const FVQuestJournalEntry& Entry, bool bTracked);

    /**
     * Fired by SetTrackedState(). Blueprint toggles the tracker pin icon visibility.
     *
     * @param bTracked  The new tracked state.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Journal")
    void OnTrackedStateChanged(bool bTracked);

    /**
     * Fired when the player clicks this row.
     * VQuestJournalWidget's Blueprint parent listens here and calls
     * UVQuestJournalWidget::SelectEntry(GetQuestID()).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Journal")
    void OnEntryClicked();


private:

    /**
     * Snapshot of the quest entry data used to initialise this row.
     * Retained so GetQuestID() can return the correct value without extra lookups.
     */
    FVQuestJournalEntry CachedEntry;
};
