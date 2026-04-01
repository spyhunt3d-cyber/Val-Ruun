#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VCurrencyWidget.generated.h"


// Forward declarations.
class UVCurrencyManager;


// =============================================================================
// CURRENCY WIDGET
// =============================================================================

/**
 * UVCurrencyWidget
 *
 * A small, persistent HUD overlay that displays the player's current Gold
 * and Unveiled Marks balances in the exploration view.
 *
 * BEHAVIOUR:
 * ──────────
 * • Always visible during exploration — sits in the top-right corner of the
 *   exploration HUD (Brenden places it in the HUD Blueprint layout).
 * • Hidden during combat — call SetCurrencyVisible(false) from VGameFlowManager.
 * • Pulses briefly when either balance changes:
 *     Positive delta → gold pulse animation (brighter, scale up briefly).
 *     Negative delta → red flash animation (short desaturate flash).
 *
 * LAYOUT (implemented in Blueprint):
 * ────────────────────────────────────
 * Left side:  Coin icon + gold amount text ("1,240 g")
 * Right side: Guild mark icon + Unveiled Marks text ("17 UM")
 *             Hidden if UnveiledMarks == 0 AND player is not yet Iron rank
 *             (it would confuse players who haven't found the guild).
 *
 * BINDING:
 * ────────
 * NativeConstruct binds to VCurrencyManager::OnGoldChanged and
 * OnUnveiledMarksChanged. The delegates fire whenever a transaction occurs,
 * so the display always stays current without polling.
 *
 * FORMAT:
 * ───────
 * Gold amounts are formatted with thousands separators (FText::AsNumber).
 * Unveiled Marks show raw integer (never large enough to need separators).
 *
 * GDD reference: § 8.1 — Currency
 */
UCLASS(Abstract)
class VALDRUUN_API UVCurrencyWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches VCurrencyManager and binds both currency delegates.
     * Fires an initial display refresh so the widget shows current values
     * at construction rather than waiting for a transaction to occur.
     */
    virtual void NativeConstruct() override;

    /**
     * Unbinds both currency delegates before the widget is destroyed.
     * Prevents stale callbacks if the widget is torn down mid-session.
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // VISIBILITY CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Show or hide the currency display.
     * Call with false when entering combat, true when returning to exploration.
     * Uses SetVisibility (Collapsed when hidden to prevent layout interference).
     *
     * @param bVisible  True = show, False = hide (collapsed).
     */
    UFUNCTION(BlueprintCallable, Category = "Currency Widget")
    void SetCurrencyVisible(bool bVisible);

    /**
     * Returns true if the currency display is currently visible.
     */
    UFUNCTION(BlueprintPure, Category = "Currency Widget")
    bool IsCurrencyVisible() const { return bIsVisible; }


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current gold balance formatted for display.
     * Uses FText::AsNumber with culture-appropriate thousands separators.
     * Example: 12500 → "12,500"
     *
     * Blueprint binds this to a text block via a getter, or reads it from
     * the OnGoldDisplayUpdated event.
     */
    UFUNCTION(BlueprintPure, Category = "Currency Widget")
    FText GetGoldDisplayText() const;

    /**
     * Returns the current Unveiled Marks balance as display text.
     * Raw integer — no thousands separator (values stay under 9,999 in practice).
     * Returns "0" if no inventory is registered.
     */
    UFUNCTION(BlueprintPure, Category = "Currency Widget")
    FText GetUnveiledMarksDisplayText() const;

    /**
     * Returns true if the Unveiled Marks section should be visible.
     * Hidden until the player first earns Unveiled Marks (balance > 0) OR
     * until they are Iron rank (UnveiledRank >= 1) — checked via VGuildPost.
     *
     * Prevents new players from being confused by a "UM" counter they
     * haven't unlocked yet.
     */
    UFUNCTION(BlueprintPure, Category = "Currency Widget")
    bool ShouldShowUnveiledMarks() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the gold balance changes.
     * Blueprint reads GetGoldDisplayText() to update the text block, and
     * plays either a positive pulse or a spend flash depending on Delta sign.
     *
     * @param NewAmount  New gold total.
     * @param Delta      Positive = gold was added. Negative = gold was spent.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Currency Widget")
    void OnGoldDisplayUpdated(int32 NewAmount, int32 Delta);

    /**
     * Fired when the Unveiled Marks balance changes.
     * Blueprint updates the marks text block and optionally plays a teal
     * shimmer animation (distinctive from the gold pulse).
     *
     * @param NewAmount  New Unveiled Marks total.
     * @param Delta      Positive = marks added. Negative = marks spent.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Currency Widget")
    void OnUnveiledMarksDisplayUpdated(int32 NewAmount, int32 Delta);

    /**
     * Fired from SetCurrencyVisible() whenever the visibility state changes.
     * Blueprint plays a slide-in or slide-out animation.
     *
     * @param bNowVisible  True if the widget just became visible.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Currency Widget")
    void OnCurrencyVisibilityChanged(bool bNowVisible);


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VCurrencyManager::OnGoldChanged in NativeConstruct.
     * Fires OnGoldDisplayUpdated on the Blueprint side.
     */
    UFUNCTION()
    void HandleGoldChanged(int32 NewAmount, int32 Delta);

    /**
     * Bound to VCurrencyManager::OnUnveiledMarksChanged in NativeConstruct.
     * Fires OnUnveiledMarksDisplayUpdated on the Blueprint side.
     */
    UFUNCTION()
    void HandleUnveiledMarksChanged(int32 NewAmount, int32 Delta);


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached VCurrencyManager — set in NativeConstruct. */
    TObjectPtr<UVCurrencyManager> CachedCurrencyMgr;

    /** True when the widget is currently shown. */
    bool bIsVisible = true;
};
