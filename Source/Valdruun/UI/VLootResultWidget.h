#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/VLootManager.h"    // For FVLootResult
#include "VLootResultWidget.generated.h"


// Forward declarations.
class UVLootManager;


// =============================================================================
// LOOT RESULT WIDGET
// =============================================================================

/**
 * UVLootResultWidget
 *
 * The post-combat reward screen — shown after every battle.
 * Displays all items, gold, and Unveiled Marks that dropped during the fight.
 *
 * LAYOUT:
 * ───────
 * The widget contains a scrollable list of drop entries, one per enemy defeated.
 * Each entry shows:
 *   - The enemy name ("dropped by Nullspawn")
 *   - Each item with quantity and icon ("Nullite Shard ×3")
 *   - Gold amount for that enemy
 *   - Unveiled Marks (shown only if > 0)
 *
 * A totals row at the bottom shows: Total Gold | Total Items | Total Marks.
 *
 * DISPLAY MODE — INCREMENTAL vs FULL:
 * ────────────────────────────────────
 * bIncrementalMode = true (default during combat):
 *   The widget appends one enemy's loot row as each enemy falls.
 *   VLootManager::OnLootGranted binds to AppendLootEntry().
 *
 * bIncrementalMode = false (opened from reward screen after all enemies dead):
 *   PopulateFromBattleSummary() fills all rows at once from GetBattleLootSummary().
 *
 * DISMISSAL:
 * ──────────
 * The player confirms the screen via OnContinuePressed() — this clears
 * VLootManager::PendingBattleLoot and removes the widget from the viewport.
 *
 * Z-order: LootResultWidgetZOrder (18) — above HUD, below achievements.
 *
 * GDD reference: § 8.1 — Economy (post-combat reward flow)
 */
UCLASS(Abstract)
class VALDRUUN_API UVLootResultWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VLootManager and binds to OnLootGranted when in incremental mode.
     * Called automatically by UMG when the widget is constructed.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds OnLootGranted before the widget is destroyed.
     * Prevents stale delegate callbacks if the widget is closed while
     * enemies are still dying.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // POPULATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fills the reward list from VLootManager's accumulated battle summary.
     * Call this when opening the widget AFTER all combat has ended
     * (non-incremental mode).
     * Fires OnAllEntriesPopulated() after filling all rows.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot Widget")
    void PopulateFromBattleSummary();

    /**
     * Appends one enemy's loot entry to the reward list.
     * Called automatically via OnLootGranted delegate in incremental mode.
     * Blueprint adds the entry row to the scroll box and plays an appear
     * animation.
     *
     * @param Result  The loot result for the enemy that just died.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot Widget")
    void AppendLootEntry(const FVLootResult& Result);


    // ─────────────────────────────────────────────────────────────────────
    // DISMISSAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player presses the Continue button on the reward screen.
     * Clears VLootManager::PendingBattleLoot and removes this widget.
     * Also fires OnLootResultDismissed() BlueprintImplementableEvent.
     */
    UFUNCTION(BlueprintCallable, Category = "Loot Widget")
    void OnContinuePressed();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the running total gold for the totals row display.
     * Sums across all appended entries so far.
     */
    UFUNCTION(BlueprintPure, Category = "Loot Widget")
    int32 GetDisplayTotalGold() const { return DisplayTotalGold; }

    /**
     * Returns the running total Unveiled Marks for the totals row.
     */
    UFUNCTION(BlueprintPure, Category = "Loot Widget")
    int32 GetDisplayTotalUnveiledMarks() const { return DisplayTotalUnveiledMarks; }

    /**
     * Returns all results currently displayed in the widget.
     * Blueprint uses this to rebuild the full list after a layout refresh.
     */
    UFUNCTION(BlueprintPure, Category = "Loot Widget")
    TArray<FVLootResult> GetDisplayedResults() const { return DisplayedResults; }

    /**
     * Returns true if the widget has at least one entry row.
     * Used to decide whether to show the totals row.
     */
    UFUNCTION(BlueprintPure, Category = "Loot Widget")
    bool HasAnyLoot() const { return DisplayedResults.Num() > 0; }

    /**
     * Returns true if any enemy dropped Unveiled Marks this battle.
     * Used to show or hide the Unveiled Marks total row.
     */
    UFUNCTION(BlueprintPure, Category = "Loot Widget")
    bool HasAnyUnveiledMarks() const { return DisplayTotalUnveiledMarks > 0; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when AppendLootEntry() is called.
     * Blueprint adds the result as a new row to the scroll box.
     * Parameters are provided for convenience — Blueprint also has GetDisplayedResults().
     *
     * @param Result   The loot result for the newly added row.
     * @param TotalGoldSoFar  Running gold total after this entry.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loot Widget")
    void OnEntryAppended(const FVLootResult& Result, int32 TotalGoldSoFar);

    /**
     * Fired when PopulateFromBattleSummary() finishes adding all rows.
     * Blueprint shows the completed widget (end-of-battle mode).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loot Widget")
    void OnAllEntriesPopulated();

    /**
     * Fired when the player confirms the reward screen (Continue pressed).
     * Blueprint plays a close animation, then calls RemoveFromParent().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loot Widget")
    void OnLootResultDismissed();


    // ─────────────────────────────────────────────────────────────────────
    // INCREMENTAL MODE SETTING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * When true, the widget binds to VLootManager::OnLootGranted and appends
     * rows incrementally as enemies die during combat.
     * When false (default), use PopulateFromBattleSummary() after combat ends.
     * Set this in Blueprint before AddToViewport() is called.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot Widget")
    bool bIncrementalMode = false;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** All results currently displayed in the widget — source of truth for the list. */
    TArray<FVLootResult> DisplayedResults;

    /** Running gold total across all displayed entries. Updated in AppendLootEntry. */
    int32 DisplayTotalGold = 0;

    /** Running Unveiled Marks total. Updated in AppendLootEntry. */
    int32 DisplayTotalUnveiledMarks = 0;

    /** Cached VLootManager reference — set in NativeConstruct. */
    TObjectPtr<UVLootManager> CachedLootManager;
};
