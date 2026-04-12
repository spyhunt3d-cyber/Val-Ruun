#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Companions/VTacticalAdvisorSystem.h"   // FVCombatAdvisory
#include "VCombatAdvisoryWidget.generated.h"

/**
 * UVCombatAdvisoryWidget
 *
 * Small HUD overlay (ZOrder CombatAdvisoryWidgetZOrder = 20) shown at the
 * start of a combat encounter with tactical context for the current enemy.
 *
 * Behaviour:
 *   • Auto-dismisses after CombatAdvisoryAutoDismissSeconds (5.0s) unless pinned.
 *   • The player can pin the widget to keep it up indefinitely.
 *   • Unpinning resumes the auto-dismiss timer from zero.
 *   • The widget only ticks while it is showing AND unpinned (tick guard).
 *
 * C++ owns the timer logic. Blueprint handles all visuals, animations,
 * and the pin/unpin toggle button.
 *
 * ZOrder: CombatAdvisoryWidgetZOrder (20) — below all menus; HUD layer only.
 *
 * Blueprint setup:
 *   Implement OnAdvisoryShown(Advisory) to populate the element icons and
 *   enemy name. Implement OnAdvisoryDismissed() to play fade-out and call
 *   RemoveFromParent(). Wire the pin button to TogglePin(). Bind the auto-
 *   dismiss progress bar to GetDismissProgress() each tick.
 *
 * Phase 72 — Companion Tactical Advisory & Zone Intelligence
 */
UCLASS(Abstract)
class VGAME_API UVCombatAdvisoryWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget overrides
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called each frame while bIsShowing AND !bIsPinned.
     * Advances the auto-dismiss timer. Tick is disabled at rest to have
     * zero overhead when the widget is not on screen.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the widget with advisory data for the current combat encounter
     * and begin the auto-dismiss countdown.
     *
     * @param Advisory  Data built by VTacticalAdvisorSystem::GetCombatAdvisory().
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Advisory")
    void ShowAdvisory(const FVCombatAdvisory& Advisory);

    /**
     * Dismiss the advisory immediately (countdown complete or player skipped).
     * Fires OnAdvisoryDismissed(). Blueprint should call RemoveFromParent()
     * inside that event.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Advisory")
    void DismissAdvisory();

    /**
     * Toggle the pin state. When pinned, the auto-dismiss timer pauses.
     * When unpinned, the timer resets to zero and resumes.
     * Fires OnPinStateChanged(bIsPinned).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Advisory")
    void TogglePin();

    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Normalized auto-dismiss progress [0.0–1.0].
     * 0.0 at show time; 1.0 when the timer fires.
     * Blueprint binds this to a progress bar fill each tick.
     * Returns 0.0 while pinned (timer is frozen).
     */
    UFUNCTION(BlueprintPure, Category = "Combat Advisory")
    float GetDismissProgress() const;

    /** True while the advisory is showing (between ShowAdvisory and DismissAdvisory). */
    UFUNCTION(BlueprintPure, Category = "Combat Advisory")
    bool IsShowing() const { return bIsShowing; }

    /** True while the advisory is pinned (auto-dismiss paused). */
    UFUNCTION(BlueprintPure, Category = "Combat Advisory")
    bool IsPinned() const { return bIsPinned; }

    /** The advisory data currently being shown. */
    UFUNCTION(BlueprintPure, Category = "Combat Advisory")
    const FVCombatAdvisory& GetCurrentAdvisory() const { return CurrentAdvisory; }

protected:

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when ShowAdvisory() is called.
     * Blueprint populates enemy name, element icons, and threat level indicator.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Advisory")
    void OnAdvisoryShown(const FVCombatAdvisory& Advisory);

    /**
     * Fired when the advisory is dismissed (timer expired or DismissAdvisory()).
     * Blueprint plays the fade-out animation and calls RemoveFromParent().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Advisory")
    void OnAdvisoryDismissed();

    /**
     * Fired when the pin state changes via TogglePin().
     * Blueprint shows/hides the pin icon and pauses/resumes the progress bar.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Advisory")
    void OnPinStateChanged(bool bNewPinnedState);

private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Advisory data currently displayed. */
    UPROPERTY(BlueprintReadOnly, Category = "Combat Advisory", meta = (AllowPrivateAccess = "true"))
    FVCombatAdvisory CurrentAdvisory;

    /** True between ShowAdvisory() and DismissAdvisory(). */
    UPROPERTY(BlueprintReadOnly, Category = "Combat Advisory", meta = (AllowPrivateAccess = "true"))
    bool bIsShowing = false;

    /**
     * True while the advisory is pinned by the player.
     * When pinned, NativeTick does NOT advance the timer.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Combat Advisory", meta = (AllowPrivateAccess = "true"))
    bool bIsPinned = false;

    /**
     * Elapsed seconds since ShowAdvisory() was called (or last pin was released).
     * Compared against CombatAdvisoryAutoDismissSeconds (5.0s) each tick.
     */
    float DismissElapsed = 0.0f;
};
