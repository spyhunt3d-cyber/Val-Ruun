#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTutorialData.h"
#include "VTutorialLogWidget.generated.h"


// Forward declaration — full type only needed in the .cpp
class UVTutorialManager;


// =============================================================================
// STRUCTS
// =============================================================================

/**
 * FVLogEntryDisplay
 *
 * Flat struct passed to Blueprint to populate one row in the Tutorial Log list.
 * Blueprint creates one list entry widget per struct in the array returned by
 * OnLogPopulated().
 */
USTRUCT(BlueprintType)
struct FVLogEntryDisplay
{
    GENERATED_BODY()

    /** Unique ID of this log entry. Stored so the row widget can call MarkEntryRead(). */
    UPROPERTY(BlueprintReadOnly, Category = "Tutorial")
    FName TutorialID;

    /** Short title shown in the list row. */
    UPROPERTY(BlueprintReadOnly, Category = "Tutorial")
    FText Title;

    /**
     * Full body text shown in the detail panel when the row is selected.
     * 3–6 sentences in Elder Bram's voice.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Tutorial")
    FText BodyText;

    /**
     * Elder Bram's citation line shown below the body text in the detail panel.
     * e.g. "— Elder Bram, Hearthpost Chronicles"
     * May be empty if no citation was authored.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Tutorial")
    FText ElderBramCitation;

    /** Voice line ID. Blueprint passes this to VAudioManager when the detail panel opens. */
    UPROPERTY(BlueprintReadOnly, Category = "Tutorial")
    FName VoiceLineID;

    /**
     * Category label for the detail panel header and the category filter chips.
     * Blueprint converts EVTutorialCategory to a display string.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Tutorial")
    EVTutorialCategory Category = EVTutorialCategory::Combat;

    /**
     * True if this entry was unlocked since the last time the log was opened.
     * Blueprint shows a glowing "New" badge on the row.
     * Cleared by MarkEntryRead().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Tutorial")
    bool bIsNew = false;
};


// =============================================================================
// WIDGET
// =============================================================================

/**
 * UVTutorialLogWidget
 *
 * The Tutorial Log screen accessible from the pause menu.
 * Displays all 17 Elder Bram Tutorial Log entries with:
 *   - Category filter chips (All / Combat / World / Economy / Characters / Story / Accessibility)
 *   - Text search field
 *   - Per-entry "New" badge for entries unlocked since last open
 *   - Detail panel with full body text, Elder Bram citation, and voice playback
 *
 * HOW IT POPULATES
 * ─────────────────
 * 1. Blueprint opens the widget and calls PopulateLog(All).
 * 2. C++ queries UVTutorialManager::GetUnlockedLogEntries(Category) and builds
 *    a TArray<FVLogEntryDisplay> from the results.
 * 3. OnLogPopulated(Entries) fires → Blueprint clears the list and rebuilds it.
 * 4. Player changes category → Blueprint calls PopulateLog(NewCategory).
 * 5. Player types in the search field → Blueprint calls SetSearchText(Query).
 * 6. Player selects a row → Blueprint calls NotifyEntrySelected(TutorialID).
 * 7. Player presses the voice playback button → Blueprint calls NotifyVoiceRequested().
 * 8. Widget closes → Blueprint calls MarkAllEntriesRead().
 *
 * GDD reference: § 16 — Firstaria Opening & Tutorial
 * Phase 62 — Tutorial System
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVTutorialLogWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // POPULATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the log list with unlocked entries, optionally filtered by category.
     * Also applies the current search text filter if one is set.
     * Fires OnLogPopulated(Entries).
     *
     * @param Category  Which category to show. EVTutorialCategory::All shows everything.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Log")
    void PopulateLog(EVTutorialCategory Category = EVTutorialCategory::All);

    /**
     * Set a text search filter. Filters by entry title AND body text (case-insensitive).
     * Calling this automatically re-populates with the current category and new search.
     * Pass an empty string to clear the filter.
     *
     * @param SearchText  The text to filter by. Empty = no filter.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Log")
    void SetSearchText(const FText& SearchText);

    /**
     * Clear the category filter and search text, then re-populate with all entries.
     * Equivalent to calling PopulateLog(All) + SetSearchText("").
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Log")
    void ClearAllFilters();


    // ─────────────────────────────────────────────────────────────────────
    // ENTRY INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player selects a log row in the list.
     * C++ fires OnEntrySelected(EntryData) so Blueprint can populate
     * the detail panel with the full entry text.
     *
     * @param TutorialID  The ID of the selected log entry.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Log")
    void NotifyEntrySelected(FName TutorialID);

    /**
     * Called when the player presses the voice playback button in the detail panel.
     * C++ fires OnVoicePlaybackRequested(VoiceLineID) → Blueprint routes it to
     * VAudioManager or VDialogueManager to play the voiced Elder Bram line.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Log")
    void NotifyVoiceRequested();

    /**
     * Mark a single log entry as read (clears its "New" badge).
     * Called when the player selects an entry in the list.
     * The "new" state is tracked in a local TSet — it resets when the widget
     * is next opened (only entries unlocked since the LAST open are marked new).
     *
     * @param TutorialID  The entry to mark as read.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Log")
    void MarkEntryRead(FName TutorialID);

    /**
     * Mark all currently displayed entries as read.
     * Call this when the widget closes so no stale "New" badges appear next session.
     */
    UFUNCTION(BlueprintCallable, Category = "Tutorial|Log")
    void MarkAllEntriesRead();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the currently active category filter.
     * Useful for Blueprint to highlight the correct category chip button.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial|Log")
    EVTutorialCategory GetActiveCategory() const { return ActiveCategory; }

    /**
     * Returns the current search filter text.
     * Useful for Blueprint to restore the search field contents.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial|Log")
    FText GetSearchText() const { return ActiveSearchText; }

    /**
     * Returns how many unlocked entries exist for the given category.
     * Blueprint uses this to show a count badge on each category chip.
     *
     * @param Category  The category to count. EVTutorialCategory::All returns total.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial|Log")
    int32 GetEntryCountForCategory(EVTutorialCategory Category) const;

    /**
     * Returns true if the entry with this ID has been unlocked AND not yet read.
     *
     * @param TutorialID  The entry to check.
     */
    UFUNCTION(BlueprintPure, Category = "Tutorial|Log")
    bool IsEntryNew(FName TutorialID) const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after PopulateLog() or SetSearchText() rebuilds the display list.
     * Blueprint clears the list panel and creates one row widget per entry.
     *
     * @param Entries        The filtered, sorted array of entries to display.
     * @param TotalUnlocked  Total unlocked entries (regardless of current filter).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Tutorial|Log")
    void OnLogPopulated(const TArray<FVLogEntryDisplay>& Entries, int32 TotalUnlocked);

    /**
     * Fires when an entry row is selected.
     * Blueprint populates the detail panel (title, body, citation, voice button).
     *
     * @param EntryData  The full data for the selected entry.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Tutorial|Log")
    void OnEntrySelected(const FVLogEntryDisplay& EntryData);

    /**
     * Fires when the player presses the voice playback button.
     * Blueprint calls VAudioManager or VDialogueManager to play the voice line.
     *
     * @param VoiceLineID  The audio asset ID to play. May be NAME_None if the
     *                     entry has no voice line — Blueprint checks before playing.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Tutorial|Log")
    void OnVoicePlaybackRequested(FName VoiceLineID);


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Currently active category filter. Defaults to All. */
    EVTutorialCategory ActiveCategory = EVTutorialCategory::All;

    /** Currently active text search filter. Empty = no filter. */
    FText ActiveSearchText;

    /** The tutorial entry currently selected in the detail panel. May be NAME_None. */
    FName SelectedEntryID = NAME_None;

    /**
     * Set of entry IDs that have been newly unlocked since this widget was last opened.
     * Entries are added when the widget opens and are marked read by MarkEntryRead().
     * Cleared entirely by MarkAllEntriesRead().
     */
    TSet<FName> NewEntrySinceLastOpen;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build the FVLogEntryDisplay array from the manager's unlocked entries,
     * applying the current category filter and search text.
     *
     * @param Category    Category to filter by.
     * @param SearchText  Text to filter by (empty = no filter).
     * @return            Sorted array of display structs ready for Blueprint.
     */
    TArray<FVLogEntryDisplay> BuildDisplayList(
        EVTutorialCategory Category, const FText& SearchText) const;

    /**
     * Convert a UVTutorialData pointer to a FVLogEntryDisplay struct.
     * Marks bIsNew based on NewEntrySinceLastOpen membership.
     *
     * @param Data  Source data asset. Must be valid (caller checks).
     * @return      Populated display struct.
     */
    FVLogEntryDisplay MakeDisplayEntry(const UVTutorialData* Data) const;
};
