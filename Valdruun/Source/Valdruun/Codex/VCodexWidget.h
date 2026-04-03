#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VCodexData.h"
#include "VCodexCategoryData.h"
#include "VCodexWidget.generated.h"


// Forward declarations — full includes in .cpp only.
class UVCodexManager;


// =============================================================================
// WIDGET
// =============================================================================

/**
 * UVCodexWidget
 *
 * Abstract UUserWidget for the Codex / Lore Encyclopedia screen.
 *
 * LAYOUT OVERVIEW
 * ────────────────
 * The Codex has three visual panels:
 *
 *   [Left] Category Tabs (vertical list of 9 EVCodexCategory tabs)
 *          Each tab shows CategoryIcon + CategoryName + "X/Y" progress counter.
 *          Accent color from CategoryColor used on the active tab underline.
 *
 *   [Center] Entry List
 *          Scrollable list of all entries in the active category.
 *          Unlocked entries: full color thumbnail + title.
 *          Locked non-secret entries: silhouette (LockedThumbnail) + "???".
 *          Secret locked entries: NOT shown.
 *          Search mode overrides this list with cross-category results.
 *
 *   [Right] Detail View
 *          Shows the selected entry's full data when unlocked:
 *            - CategoryHeaderArt (per-entry override, or category default)
 *            - EntryThumbnail (full color)
 *            - Title + Content (full lore text)
 *            - UnlockParticleSystem plays when the entry was just unlocked
 *              (triggered by the new-while-open callback path)
 *          When a locked entry is selected:
 *            - LockedThumbnail (silhouette)
 *            - Title shows "???"
 *            - Content area shows hint text or nothing
 *
 * SEARCH MODE
 * ────────────
 * When the search bar is non-empty, the center list is replaced by
 * SearchEntries() results (cross-category, unlocked only, case-insensitive).
 * The category tabs remain visible but do not filter during search mode.
 * Clearing the search bar returns to the active category's entry list.
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Create BP_VCodexWidget (child of UVCodexWidget, Abstract = false).
 * Implement all BlueprintImplementableEvents.
 * Assign this widget class as the Codex screen widget in the HUD or pause menu.
 *
 * INTEGRATION
 * ────────────
 * Open: Call OpenCodex() (or AddToViewport directly from HUD).
 * Close: Call CloseCodex() from close button — fires OnCodexClosed.
 * OnEntryUnlocked delegate from VCodexManager is bound in NativeConstruct
 * and unbound in NativeDestruct, so the entry list auto-refreshes if a
 * flag fires while the Codex is open.
 *
 * GDD reference: § 1 (Vethran), § 3 (Seraphveil), § 4 (Religions), § 5 (Magic)
 * Phase 24 — Codex / Lore System
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VALDRUUN_API UVCodexWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // OPEN / CLOSE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Opens the Codex screen.
     * Caches the VCodexManager subsystem, fires OnCodexOpened, and populates
     * the category tabs and entry list for the default category (Kingdoms).
     * Call this before AddToViewport, or from the widget's Construct event.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void OpenCodex();

    /**
     * Closes the Codex screen.
     * Fires OnCodexClosed, then calls RemoveFromParent.
     * Safe to call from the close button binding in Blueprint.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void CloseCodex();


    // ─────────────────────────────────────────────────────────────────────
    // NAVIGATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Switches the active category tab.
     * Clears the search bar, re-populates the entry list for the new category,
     * clears the detail view selection, and fires OnCategoryChanged.
     *
     * @param NewCategory  The category tab the player clicked.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void SelectCategory(EVCodexCategory NewCategory);

    /**
     * Selects an entry from the center list and shows it in the detail view.
     * If the entry is unlocked: fires OnEntrySelected with full data.
     * If the entry is locked (non-secret): fires OnLockedEntrySelected.
     * Only call this with EntryIDs returned by GetCurrentEntryList() —
     * do not call with secret locked entries (they are never in the list).
     *
     * @param EntryID  The EntryID of the clicked entry.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void SelectEntry(FName EntryID);

    /**
     * Clears the current detail view selection.
     * Fires OnDetailViewCleared. Called automatically when the category changes.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void ClearDetailSelection();


    // ─────────────────────────────────────────────────────────────────────
    // SEARCH
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called from the Blueprint search bar's OnTextChanged event.
     * If the keyword is non-empty: enters search mode, fires OnSearchModeEntered
     * with cross-category results. Widget enforces a 2-character minimum
     * before querying — shorter strings return an empty list.
     * If the keyword is empty: exits search mode, fires OnSearchModeExited and
     * restores the active category's entry list.
     *
     * @param Keyword  The current text in the search bar.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void HandleSearchTextChanged(const FString& Keyword);

    /**
     * Clears the search bar and exits search mode.
     * Fires OnSearchModeExited and restores the active category entry list.
     * Blueprint calls this when the player presses the clear (X) button.
     */
    UFUNCTION(BlueprintCallable, Category = "Codex")
    void ClearSearch();


    // ─────────────────────────────────────────────────────────────────────
    // QUERY HELPERS
    // Used by Blueprint to populate lists and counters.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the entry list to display in the center panel.
     * In normal mode: GetEntriesByCategory(ActiveCategory) — includes non-secret locked.
     * In search mode: SearchEntries(CurrentSearchKeyword).
     * Blueprint calls this after OnCategoryChanged or OnSearchModeEntered/Exited
     * to rebuild the scrollable list.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    TArray<UVCodexData*> GetCurrentEntryList() const;

    /**
     * Returns the category display data for the given category.
     * Used to populate tab icons, header art, and category descriptions.
     * Returns nullptr if no CategoryData asset is assigned (logs a warning).
     *
     * @param Category  The category to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    UVCodexCategoryData* GetCategoryData(EVCodexCategory Category) const;

    /**
     * Returns the progress text for a given category tab: "X / Y".
     * X = GetCategoryUnlockedCount(), Y = GetCategoryTotalCount().
     * Used on each tab to show the player how many entries they've found.
     *
     * @param Category  The category to format progress for.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    FText GetCategoryProgressText(EVCodexCategory Category) const;

    /**
     * Returns the overall progress text across all categories: "X / Y".
     * Used in the Codex header to show total lore completion.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    FText GetTotalProgressText() const;

    /**
     * Returns true if the given entry is unlocked.
     * Widget uses this to decide whether to render the entry normally or as a
     * silhouette. Entries that are both locked and secret are never in the list,
     * so this is only called for entries that ARE in the list.
     *
     * @param EntryID  The EntryID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    bool IsEntryUnlocked(FName EntryID) const;

    /**
     * Returns true if the Codex is currently in search mode (non-empty keyword).
     * Blueprint uses this to show/hide the search results header and "X" button.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    bool IsInSearchMode() const { return bInSearchMode; }

    /**
     * Returns the currently active category.
     * Used by Blueprint to highlight the correct tab.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    EVCodexCategory GetActiveCategory() const { return ActiveCategory; }

    /**
     * Returns the currently selected entry ID.
     * NAME_None if nothing is selected.
     * Used by Blueprint to highlight the correct list item.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    FName GetSelectedEntryID() const { return SelectedEntryID; }

    /**
     * Returns the header art texture to display at the top of the detail view
     * for the given entry. Checks UVCodexData::CategoryHeaderArt first
     * (per-entry override), then falls back to UVCodexCategoryData::CategoryHeaderArt.
     * Returns nullptr if neither is set (Blueprint shows a solid color fallback).
     *
     * @param Entry  The entry whose detail view is being shown.
     */
    UFUNCTION(BlueprintPure, Category = "Codex")
    UTexture2D* GetDetailHeaderArt(const UVCodexData* Entry) const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // All visual output goes through these — C++ drives timing and data,
    // Blueprint handles widget layout, animations, and UMG bindings.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the Codex is fully initialized and ready to display.
     * Blueprint should show the Codex panel and set initial focus
     * to the first category tab.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Codex")
    void OnCodexOpened();

    /**
     * Fires just before RemoveFromParent in CloseCodex().
     * Blueprint plays the close animation here.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Codex")
    void OnCodexClosed();

    /**
     * Fires when a category tab is selected (including on initial open).
     * Blueprint should highlight the new tab, update the category header art,
     * and rebuild the center entry list using GetCurrentEntryList().
     *
     * @param NewCategory      The newly active category.
     * @param CategoryData     Display data for the new category (icon, color, description).
     * @param UnlockedCount    How many entries the player has unlocked in this category.
     * @param TotalCount       Total entries in this category (designer-declared).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Codex")
    void OnCategoryChanged(EVCodexCategory NewCategory, UVCodexCategoryData* CategoryData,
                           int32 UnlockedCount, int32 TotalCount);

    /**
     * Fires when an unlocked entry is selected for the detail view.
     * Blueprint populates the right panel with full entry data.
     *
     * @param SelectedEntry  The selected lore entry data asset.
     * @param HeaderArt      The header art texture to display (may be null).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Codex")
    void OnEntrySelected(UVCodexData* SelectedEntry, UTexture2D* HeaderArt);

    /**
     * Fires when a locked (non-secret) entry is selected.
     * Blueprint shows the silhouette and "???" title in the detail view.
     * The Content area should be empty or show a generic "undiscovered" message.
     *
     * @param LockedEntry  The locked entry's data asset (provides LockedThumbnail).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Codex")
    void OnLockedEntrySelected(UVCodexData* LockedEntry);

    /**
     * Fires when ClearDetailSelection() is called (e.g., on category change).
     * Blueprint hides the detail panel or shows a default state.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Codex")
    void OnDetailViewCleared();

    /**
     * Fires when search mode is entered (keyword.Len() >= 2).
     * Blueprint replaces the entry list with search results from GetCurrentEntryList().
     * The category tabs remain visible but do not filter in search mode.
     *
     * @param Keyword        The current search string.
     * @param ResultCount    How many entries matched the search.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Codex")
    void OnSearchModeEntered(const FString& Keyword, int32 ResultCount);

    /**
     * Fires when search mode is exited (keyword cleared or ClearSearch called).
     * Blueprint restores the normal category entry list.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Codex")
    void OnSearchModeExited();

    /**
     * Fires when a new entry is unlocked while the Codex is open.
     * Blueprint plays a brief "new entry" flash on the entry in the center list
     * and updates the category tab progress counter.
     *
     * If the newly unlocked entry is in the currently visible category,
     * Blueprint should rebuild the entry list so it appears.
     * If it's in a different category, Blueprint can show a subtle glow on
     * that category's tab.
     *
     * @param NewlyUnlockedEntry  The data asset for the newly unlocked entry.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Codex")
    void OnNewEntryUnlockedWhileOpen(UVCodexData* NewlyUnlockedEntry);


protected:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget overrides
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches the VCodexManager subsystem reference and binds
     * HandleEntryUnlocked to VCodexManager::OnEntryUnlocked.
     * Called automatically by UMG when the widget is constructed.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds HandleEntryUnlocked from VCodexManager::OnEntryUnlocked.
     * Prevents stale delegate callbacks after RemoveFromParent.
     * Called automatically by UMG when the widget is destroyed.
     */
    virtual void NativeDestruct() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached subsystem reference set in NativeConstruct.
     * TObjectPtr is safe here — GameInstanceSubsystems outlive all widgets.
     */
    UPROPERTY()
    TObjectPtr<UVCodexManager> CachedCodexMgr = nullptr;

    /** Currently active category tab. Defaults to Kingdoms on open. */
    EVCodexCategory ActiveCategory = EVCodexCategory::Kingdoms;

    /** The EntryID currently shown in the detail view. NAME_None = nothing selected. */
    FName SelectedEntryID = NAME_None;

    /** True while the search bar has a valid (>= 2 char) keyword. */
    bool bInSearchMode = false;

    /** The current search keyword. Stored so GetCurrentEntryList() can re-query. */
    FString CurrentSearchKeyword;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VCodexManager::OnEntryUnlocked in NativeConstruct.
     * When a new entry is unlocked while this widget is on screen,
     * fires OnNewEntryUnlockedWhileOpen so Blueprint can refresh.
     *
     * @param UnlockedEntryID  The EntryID that was just unlocked.
     */
    UFUNCTION()
    void HandleEntryUnlocked(FName UnlockedEntryID);
};
