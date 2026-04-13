#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/VItemData.h"
#include "VLoreItemReaderWidget.generated.h"

/**
 * UVLoreItemReaderWidget
 *
 * Multi-page parchment reader for readable lore items (Phase 81).
 *
 * WHY THIS EXISTS
 * ────────────────
 * Lore items (books, letters, scrolls) can carry up to 20 pages of text
 * (defined via UVItemData::ReadableContent + AdditionalPages). This widget
 * presents them in a styled parchment reader with page-turn navigation and
 * an optional auto-advance timer for shorter single-page notes.
 *
 * OPEN FLOW
 * ──────────
 * 1. Caller gets a readable UVItemData* from inventory.
 * 2. Caller calls OpenReader(ItemData) on this widget.
 * 3. The widget fires OnReaderOpened(Title, Author, bHasMultiplePages) BIE.
 * 4. Blueprint animates the parchment in, shows Title and Author header.
 * 5. Blueprint calls GetCurrentPageText() to populate the body text widget.
 * 6. Player presses next/prev or dismiss.
 *
 * PAGE MODEL
 * ───────────
 * Page 1 = UVItemData::ReadableContent.
 * Pages 2–N = UVItemData::AdditionalPages[0..N-2].
 * CurrentPage is 1-indexed (first page = 1).
 * PageCount = UVItemData::PageCount (validated to match AdditionalPages.Num() + 1).
 *
 * GDD reference: Phase 81
 */
UCLASS(Abstract)
class VGAME_API UVLoreItemReaderWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // OPEN / CLOSE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the parchment reader for the given lore item.
     * Validates that ItemData is non-null and bIsReadable == true before
     * populating. Returns early with a log warning on invalid input.
     *
     * Fires OnReaderOpened(Title, Author, bHasMultiplePages) BIE.
     */
    UFUNCTION(BlueprintCallable, Category = "Lore Reader")
    void OpenReader(UVItemData* ItemData);

    /**
     * Close the reader and clear all cached data.
     * Fires OnReaderClosed() BIE.
     * Blueprint should call RemoveFromParent() inside OnReaderClosed.
     */
    UFUNCTION(BlueprintCallable, Category = "Lore Reader")
    void CloseReader();

    // ─────────────────────────────────────────────────────────────────────
    // PAGE NAVIGATION — called from Blueprint button bindings
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Advance to the next page. No-op if already on the last page.
     * Fires OnPageTurned(NewPage, TotalPages) BIE.
     */
    UFUNCTION(BlueprintCallable, Category = "Lore Reader")
    void GoToNextPage();

    /**
     * Go back to the previous page. No-op if already on page 1.
     * Fires OnPageTurned(NewPage, TotalPages) BIE.
     */
    UFUNCTION(BlueprintCallable, Category = "Lore Reader")
    void GoToPreviousPage();

    /**
     * Jump directly to a specific page number (1-indexed).
     * Clamps to [1, PageCount] silently.
     * Fires OnPageTurned(NewPage, TotalPages) BIE.
     */
    UFUNCTION(BlueprintCallable, Category = "Lore Reader")
    void GoToPage(int32 TargetPage);

    // ─────────────────────────────────────────────────────────────────────
    // PAGE CONTENT QUERIES — BlueprintPure, called from Blueprint Tick
    //                         or after OnPageTurned
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Text body of the current page.
     * Returns ReadableContent for page 1; AdditionalPages[Index] for later pages.
     * Returns FText::GetEmpty() if no item is loaded.
     */
    UFUNCTION(BlueprintPure, Category = "Lore Reader")
    FText GetCurrentPageText() const;

    /** Current 1-indexed page number. Returns 0 if no item is loaded. */
    UFUNCTION(BlueprintPure, Category = "Lore Reader")
    int32 GetCurrentPage() const { return CurrentPage; }

    /** Total page count for the current item. Returns 0 if no item is loaded. */
    UFUNCTION(BlueprintPure, Category = "Lore Reader")
    int32 GetTotalPages() const { return TotalPages; }

    /** Normalized progress [0.0, 1.0]: (CurrentPage-1) / max(TotalPages-1, 1). */
    UFUNCTION(BlueprintPure, Category = "Lore Reader")
    float GetPageProgress() const;

    /** True when the reader is on the last page (or single-page item). */
    UFUNCTION(BlueprintPure, Category = "Lore Reader")
    bool IsOnLastPage() const { return (CurrentPage >= TotalPages); }

    /** True when the reader is on page 1. */
    UFUNCTION(BlueprintPure, Category = "Lore Reader")
    bool IsOnFirstPage() const { return (CurrentPage <= 1); }

    /**
     * True if the current page can be auto-dismissed after a delay.
     * Returns true only when all conditions are met:
     *   - Item is loaded
     *   - TotalPages == 1 (short notes only — multi-page items never auto-dismiss)
     *   - bAutoAdvanceEnabled is true (set via EnableAutoAdvance)
     */
    UFUNCTION(BlueprintPure, Category = "Lore Reader")
    bool CanAutoAdvance() const;

    // ─────────────────────────────────────────────────────────────────────
    // AUTO-ADVANCE (optional — short single-page notes only)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Enable the auto-dismiss timer for short notes.
     * Only effective when TotalPages == 1 — calling this on a multi-page
     * item is a safe no-op with a developer warning.
     *
     * @param DelaySeconds  How long to display the page before auto-closing.
     *                      Clamped to [0.5, 30.0] seconds.
     */
    UFUNCTION(BlueprintCallable, Category = "Lore Reader")
    void EnableAutoAdvance(float DelaySeconds);

    /**
     * Cancel a pending auto-advance timer without closing the reader.
     * Blueprint calls this when the player interacts with the page (press to hold).
     */
    UFUNCTION(BlueprintCallable, Category = "Lore Reader")
    void CancelAutoAdvance();

    /**
     * Normalized progress [0.0, 1.0] of the auto-dismiss countdown.
     * Returns 0.0 when no timer is active. Blueprint can use this to
     * drive a countdown indicator bar.
     */
    UFUNCTION(BlueprintPure, Category = "Lore Reader")
    float GetAutoAdvanceProgress() const;

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS — Blueprint handles visuals
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when OpenReader() completes. Blueprint animates the parchment in
     * and sets the title/author header widgets.
     *
     * @param Title         The readable document's title.
     * @param Author        Author credit line (may be empty).
     * @param bMultiPage    True when TotalPages > 1 — show navigation arrows.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Lore Reader")
    void OnReaderOpened(const FText& Title, const FText& Author, bool bMultiPage);

    /**
     * Fires when the page changes (GoToNextPage, GoToPreviousPage, GoToPage).
     * Blueprint updates the body text widget with GetCurrentPageText() and
     * animates the page-turn effect.
     *
     * @param NewPage    New 1-indexed page number.
     * @param TotalPgs   Total page count.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Lore Reader")
    void OnPageTurned(int32 NewPage, int32 TotalPgs);

    /**
     * Fires when CloseReader() is called, or when the auto-advance timer fires.
     * Blueprint plays the close animation and calls RemoveFromParent().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Lore Reader")
    void OnReaderClosed();

protected:

    virtual void NativeDestruct() override;

private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The currently open lore item. Null when reader is closed. */
    UPROPERTY()
    TObjectPtr<UVItemData> CachedItemData;

    /** Current 1-indexed page number. 0 when no item is loaded. */
    int32 CurrentPage = 0;

    /** Total pages for the current item. 0 when no item is loaded. */
    int32 TotalPages = 0;

    // ─────────────────────────────────────────────────────────────────────
    // AUTO-ADVANCE STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Whether auto-advance has been activated for this open session. */
    bool bAutoAdvanceEnabled = false;

    /** Target delay in seconds before auto-close fires. */
    float AutoAdvanceDelay = 0.0f;

    /** Elapsed time since auto-advance was enabled. */
    float AutoAdvanceElapsed = 0.0f;

    /** Timer handle for the auto-advance close callback. */
    FTimerHandle AutoAdvanceTimerHandle;

    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /** Internal page-change helper — clamps, updates state, fires BIE. */
    void ApplyPageChange(int32 NewPage);

    /** Called by the auto-advance timer — closes the reader. */
    UFUNCTION()
    void HandleAutoAdvanceTimer();
};
