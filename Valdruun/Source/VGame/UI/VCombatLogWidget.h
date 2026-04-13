#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/VCombatTextLog.h"
#include "VCombatLogWidget.generated.h"

// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVCombatLogWidget
 *
 * Abstract HUD widget that displays the scrollable combat text log.
 * Binds to UVCombatTextLog::OnCombatLogUpdated to refresh automatically
 * whenever a new entry is pushed.
 *
 * Scroll controls:
 *   NotifyScrollUp()   — scrolls the window back in time (older entries)
 *   NotifyScrollDown() — scrolls toward newest entries
 *   NotifyScrollToNewest() — jumps to the most recent entry
 *
 * Blueprint implements:
 *   OnLogRefreshed(Entries, bCanScrollUp, bCanScrollDown) — rebuild the
 *       visible row list from the provided array
 *   OnScrollIndicatorChanged(bCanScrollUp, bCanScrollDown) — update
 *       the scroll arrow visibility/enabled state
 *
 * Pattern: Owned and created by VHUD (or the battle manager Blueprint).
 * ZOrder: CombatLogWidgetZOrder (32) — above hotbar (30), below quest tracker (35).
 *
 * Create:   NewObject<BP_VCombatLogWidget>(VHUD)
 * Lifecycle: SetCombatLog(Log) → widget refreshes automatically via delegate →
 *            ClearCombatLog() at combat end.
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVCombatLogWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─── Log Assignment ───────────────────────────────────────────────────────

    /**
     * Binds the widget to a UVCombatTextLog instance.
     * Immediately refreshes the displayed entries.
     * Called by the battle manager Blueprint at combat start.
     *
     * @param InLog  The combat log for this encounter. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "CombatLog|Widget")
    void SetCombatLog(UVCombatTextLog* InLog);

    /**
     * Releases the binding to the current log.
     * Called at combat end before the log is destroyed.
     */
    UFUNCTION(BlueprintCallable, Category = "CombatLog|Widget")
    void ClearCombatLog();

    // ─── Scroll Controls ──────────────────────────────────────────────────────

    /** Blueprint input bindings call these to scroll the log window. */

    /** Scroll the visible window back in time (toward older entries). */
    UFUNCTION(BlueprintCallable, Category = "CombatLog|Widget")
    void NotifyScrollUp();

    /** Scroll the visible window toward the newest entry. */
    UFUNCTION(BlueprintCallable, Category = "CombatLog|Widget")
    void NotifyScrollDown();

    /** Jump the window directly to the newest entry. */
    UFUNCTION(BlueprintCallable, Category = "CombatLog|Widget")
    void NotifyScrollToNewest();

    // ─── Queries ──────────────────────────────────────────────────────────────

    /** True if there are older entries above the current visible window. */
    UFUNCTION(BlueprintPure, Category = "CombatLog|Widget")
    bool CanScrollUp() const;

    /** True if the window is not already at the newest entry. */
    UFUNCTION(BlueprintPure, Category = "CombatLog|Widget")
    bool CanScrollDown() const;

    /** Current scroll offset (0 = newest). Blueprint may display this as a position label. */
    UFUNCTION(BlueprintPure, Category = "CombatLog|Widget")
    int32 GetScrollOffset() const;

    /** Total number of entries stored in the log. */
    UFUNCTION(BlueprintPure, Category = "CombatLog|Widget")
    int32 GetEntryCount() const;

    // ─── Blueprint Events ─────────────────────────────────────────────────────

    /**
     * Called whenever the visible entry window changes (new push or scroll).
     * Blueprint rebuilds the row list from Entries.
     *
     * @param Entries        The current visible window (up to CombatLogMaxVisibleEntries items).
     * @param bCanScrollUp   True if there are older entries above the window.
     * @param bCanScrollDown True if the window is not already at newest.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "CombatLog|Widget")
    void OnLogRefreshed(const TArray<FVCombatLogEntry>& Entries,
                        bool bCanScrollUp, bool bCanScrollDown);

    /**
     * Called after a scroll operation completes (but NOT after a new push —
     * use OnLogRefreshed for both). Blueprint updates scroll-arrow enabled states.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "CombatLog|Widget")
    void OnScrollIndicatorChanged(bool bCanScrollUp, bool bCanScrollDown);

protected:

    // ─── UUserWidget ──────────────────────────────────────────────────────────

    /**
     * Removes the OnCombatLogUpdated binding on widget destruction.
     * Prevents callbacks into a GC'd widget object.
     */
    virtual void NativeDestruct() override;

private:

    /** The combat log instance this widget is currently displaying. */
    UPROPERTY()
    TObjectPtr<UVCombatTextLog> CachedLog;

    /** True when a log has been assigned. Guards against null-log scroll calls. */
    bool bLogBound = false;

    /**
     * Bound to UVCombatTextLog::OnCombatLogUpdated.
     * Rebuilds the visible window and fires OnLogRefreshed.
     * Must have UFUNCTION() — required for dynamic delegate binding.
     */
    UFUNCTION()
    void HandleCombatLogUpdated();

    /** Internal helper — fires both OnLogRefreshed and (when bScrollOnly) OnScrollIndicatorChanged. */
    void RefreshDisplay(bool bScrollOnly);
};
