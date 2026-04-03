#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VBestiaryData.h"
#include "VBestiaryManager.h"
#include "VBestiaryWidget.generated.h"


// Forward declarations — we read from VQuestManager to gate True Ending lore.
class UVBestiaryManager;
class UVQuestManager;


// =============================================================================
// FILTER STATE STRUCT
// =============================================================================

/**
 * FVBestiaryFilterState
 *
 * Snapshot of the player's current bestiary filter selections.
 * Passed to GetFilteredEntries() when the widget refreshes its grid.
 * Stored on the widget between re-opens so the filter persists during a session.
 */
USTRUCT(BlueprintType)
struct FVBestiaryFilterState
{
    GENERATED_BODY()

    /**
     * Tier filter tab the player has selected.
     * EVEnemyTier::EX = "All Tiers" sentinel (no tier filter active).
     * VBestiaryManager::GetFilteredEntries() treats EX as "skip tier check".
     */
    UPROPERTY(BlueprintReadWrite, Category = "Filter")
    EVEnemyTier TierFilter = EVEnemyTier::EX;   // Default: All Tiers

    /**
     * Kingdom filter the player has selected.
     * NAME_None = "All Kingdoms" (no kingdom filter active).
     * Use VKingdomIDs namespace constants for specific kingdoms.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Filter")
    FName KingdomFilter = NAME_None;

    /**
     * Primary element filter.
     * EVElementType::None = "All Elements" (no element filter active).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Filter")
    EVElementType ElementFilter = EVElementType::None;

    /**
     * If true, the grid only shows unlocked entries (discovered enemies).
     * If false, locked entries appear as silhouettes in the grid.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Filter")
    bool bUnlockedOnly = false;
};


// =============================================================================
// WIDGET
// =============================================================================

/**
 * UVBestiaryWidget
 *
 * Abstract UUserWidget for the enemy bestiary screen.
 *
 * TWO DISPLAY MODES
 * ──────────────────
 * Grid Mode:   Shows all (or filtered) bestiary entries as thumbnail cards.
 *              Unlocked entries show the enemy portrait; locked entries show a silhouette.
 *              Player can filter by Tier, Kingdom, or Primary Element tabs.
 *
 * Detail Mode: Shows the full entry for one selected enemy.
 *              Includes: name, tier badge, element icons, Null Shield layout,
 *              lore text, location text, defeat counter, and (for Archons)
 *              phase names and boss display data.
 *              For Riftborn: shows the "before corruption" image and original creature type.
 *              Locked entries show "???" placeholders — detail view is still accessible.
 *
 * BLUEPRINT SETUP
 * ────────────────
 * Create BP_VBestiaryWidget (child of UVBestiaryWidget). All visual layout is in
 * Blueprint. C++ drives data, filtering, and state. Blueprint fires open/close
 * animations and builds the grid card widgets.
 *
 * VBestiaryWidget is opened from the pause menu or a dedicated HUD button.
 * It is NOT accessible during combat — VGameFlowManager gate this via Exploring state.
 *
 * GDD reference: § 3 — Enemy Design (bestiary section)
 * Phase 22 — Bestiary
 */
UCLASS(Abstract)
class VALDRUUN_API UVBestiaryWidget : public UUserWidget
{
    GENERATED_BODY()


public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches subsystem references and binds OnEntryUnlocked so the grid
     * refreshes if the player encounters a new enemy while the bestiary is open
     * (edge case: bestiary open via pause during exploration).
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds all delegate subscriptions to prevent dangling callbacks
     * after the widget is removed from the viewport.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // OPEN / CLOSE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Opens the bestiary in Grid Mode with the last-used filter state.
     * Queries BestiaryManager for all entries and fires OnBestiaryOpened()
     * so Blueprint can run the slide-in animation.
     * Should be called before AddToViewport().
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void OpenBestiary();

    /**
     * Closes the bestiary and fires OnBestiaryClosed() for the Blueprint
     * slide-out animation. Blueprint calls RemoveFromParent() when the
     * animation ends — this function does NOT remove the widget itself.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void CloseBestiary();


    // ─────────────────────────────────────────────────────────────────────
    // FILTER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Sets the active tier filter and refreshes the grid.
     * Pass EVEnemyTier::EX to clear the tier filter ("All Tiers" tab).
     *
     * @param NewTier  Tier to filter to, or EX to show all tiers.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void SetTierFilter(EVEnemyTier NewTier);

    /**
     * Sets the active kingdom filter and refreshes the grid.
     * Pass NAME_None to clear the kingdom filter ("All Kingdoms" tab).
     *
     * @param NewKingdom  Kingdom FName (from VKingdomIDs), or NAME_None.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void SetKingdomFilter(FName NewKingdom);

    /**
     * Sets the active element filter and refreshes the grid.
     * Pass EVElementType::None to clear the element filter ("All Elements" tab).
     *
     * @param NewElement  Element to filter to, or None to show all elements.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void SetElementFilter(EVElementType NewElement);

    /**
     * Toggles whether locked (silhouette) entries appear in the grid.
     * True = show only discovered enemies. False = show all (discovered + silhouettes).
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void SetUnlockedOnlyFilter(bool bUnlockedOnly);

    /**
     * Resets all filters to their default "no filter" state and refreshes the grid.
     * Blueprint calls this when the player presses the "Clear Filters" button.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void ClearAllFilters();

    /**
     * Returns a copy of the current filter state.
     * Blueprint reads this to sync the visual state of filter tab buttons.
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    FVBestiaryFilterState GetCurrentFilterState() const;


    // ─────────────────────────────────────────────────────────────────────
    // DETAIL VIEW
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Switches to Detail Mode showing the full entry for the given enemy.
     * Reads all data from BestiaryManager and the entry's assets, then fires
     * OnEntrySelected() so Blueprint populates the detail view layout.
     *
     * Locked entries are supported — the detail view shows "???" for the name
     * and a silhouette illustration, but is still navigable (teases the player).
     *
     * @param EnemyID  The EnemyID of the entry to display.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void ShowEntryDetail(FName EnemyID);

    /**
     * Returns to Grid Mode from Detail Mode.
     * Fires OnGridModeResumed() so Blueprint can animate the transition.
     */
    UFUNCTION(BlueprintCallable, Category = "Bestiary")
    void ReturnToGrid();

    /**
     * Returns true if the widget is currently in Detail Mode (showing a full entry).
     * Blueprint uses this to gate navigation input (e.g., Back button behavior).
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    bool IsInDetailMode() const;


    // ─────────────────────────────────────────────────────────────────────
    // PROGRESS QUERIES (used by widget header)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns "X / Y" discovery progress text for the bestiary header.
     * Format: "Enemies Discovered: 12 / 45"
     * Reads from BestiaryManager::GetUnlockedEntryCount() / GetTotalEntryCount().
     */
    UFUNCTION(BlueprintPure, Category = "Bestiary")
    FText GetDiscoveryProgressText() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // Blueprint implements the actual visual layout and animations.
    // C++ triggers them at the right moments.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the bestiary opens. Blueprint plays slide-in animation
     * and triggers the initial grid population.
     *
     * @param AllFilteredEntries  Entries to show in the initial grid (default filter).
     * @param UnlockedCount       Number of unlocked entries (for progress header).
     * @param TotalCount          Total registered entries (for progress header).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Bestiary")
    void OnBestiaryOpened(const TArray<UVBestiaryData*>& AllFilteredEntries,
                          int32 UnlockedCount,
                          int32 TotalCount);

    /**
     * Called when the bestiary closes. Blueprint plays slide-out animation.
     * Blueprint calls RemoveFromParent() when the animation finishes.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Bestiary")
    void OnBestiaryClosed();

    /**
     * Called whenever the filter changes (tier, kingdom, element, or unlocked-only toggle).
     * Blueprint rebuilds the grid with the new entry list.
     *
     * @param FilteredEntries  The entries that pass the current filter.
     * @param ActiveFilter     The current filter state, for syncing tab button visuals.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Bestiary")
    void OnFilterChanged(const TArray<UVBestiaryData*>& FilteredEntries,
                         const FVBestiaryFilterState& ActiveFilter);

    /**
     * Called when the player selects a grid entry to view in detail.
     * Blueprint populates the detail panel with data from the entry and manager.
     *
     * @param Entry            The bestiary data asset for the selected enemy.
     * @param bIsUnlocked      True = show full data; False = show silhouette + "???"
     * @param DefeatCount      How many times this enemy has been defeated this playthrough.
     * @param bShowTrueEndingLore  True = show TrueEndingLoreExtension (flag check passed).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Bestiary")
    void OnEntrySelected(UVBestiaryData* Entry,
                         bool bIsUnlocked,
                         int32 DefeatCount,
                         bool bShowTrueEndingLore);

    /**
     * Called when the player navigates back to the grid from a detail view.
     * Blueprint animates the transition back to the grid panel.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Bestiary")
    void OnGridModeResumed();

    /**
     * Called when a new bestiary entry is unlocked while this widget is open.
     * Blueprint flashes the newly unlocked card in the grid.
     *
     * @param NewEnemyID  The EnemyID of the entry that just unlocked.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Bestiary")
    void OnNewEntryUnlockedWhileOpen(FName NewEnemyID);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached pointer to the bestiary manager subsystem.
     * Set in NativeConstruct, cleared in NativeDestruct.
     * Never null after NativeConstruct (logs error and disables widget if null).
     */
    UPROPERTY()
    TObjectPtr<UVBestiaryManager> BestiaryManager;

    /**
     * Cached pointer to the quest manager, used to read decision flags
     * for the True Ending lore extension gate.
     */
    UPROPERTY()
    TObjectPtr<UVQuestManager> QuestManager;

    /**
     * Whether the widget is currently showing a detail entry (vs. the grid).
     * Drives IsInDetailMode() and gate Back button behavior in Blueprint.
     */
    bool bDetailModeActive = false;

    /**
     * The EnemyID of the entry currently shown in detail mode.
     * NAME_None when in grid mode.
     */
    FName CurrentDetailEnemyID = NAME_None;

    /**
     * The current filter state. Persists across grid refreshes and re-opens
     * within the same session. Reset to defaults on new session start.
     */
    FVBestiaryFilterState CurrentFilter;

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fetches filtered entries from BestiaryManager using CurrentFilter,
     * then fires OnFilterChanged() with the result and updated filter state.
     * Called by all filter-setter functions after updating CurrentFilter.
     */
    void RefreshGrid();

    /**
     * Checks whether the True Ending lore extension should be shown for an entry.
     * Returns true only if:
     *   1. The entry has a TrueEndingLoreExtension text (non-empty), AND
     *   2. TrueEndingFlagName is set, AND
     *   3. QuestManager->GetFlag(TrueEndingFlagName) >= TrueEndingFlagMinValue
     *
     * @param Entry  The bestiary data asset to evaluate.
     */
    bool ShouldShowTrueEndingLore(const UVBestiaryData* Entry) const;

    /**
     * Handler bound to VBestiaryManager::OnEntryUnlocked.
     * Calls OnNewEntryUnlockedWhileOpen() so Blueprint can animate the new card.
     *
     * @param UnlockedEnemyID  The EnemyID of the entry that was just unlocked.
     */
    UFUNCTION()
    void HandleEntryUnlocked(FName UnlockedEnemyID);
};
