#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VConfirmationDialogWidget.generated.h"

// Fired when the player presses Confirm.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnConfirmationConfirmed);

// Fired when the player presses Cancel or dismisses the dialog.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnConfirmationCancelled);


/**
 * UVConfirmationDialogWidget
 *
 * A generic reusable modal popup that presents a title, description,
 * optional cost display, Confirm button, and Cancel button.
 *
 * USAGE
 * ─────
 * All callers follow the same pattern:
 *   1. Call ShowDialog() with the appropriate strings and cost.
 *   2. Bind OnConfirmed / OnCancelled before or after ShowDialog().
 *   3. On Confirm: perform the action. On Cancel: do nothing.
 *   4. In both cases, HideDialog() is called automatically.
 *
 * CALLERS
 * ───────
 *   • VInnRestSequenceWidget    — cost = gold, Waystone charges shown separately
 *   • VFastTravelWidget         — cost = Waystone charge count
 *   • Shop purchase confirmation — cost = gold
 *   • Quit to main menu confirm  — no cost display
 *
 * INPUT BLOCKING
 * ──────────────
 * While visible, the dialog sets focus to itself and the Background Blur
 * (or dimming panel) behind it blocks all other widget interaction.
 * Blueprint must ensure the Blur/Overlay is present in the widget hierarchy.
 *
 * CONTROLLER SUPPORT
 * ──────────────────
 * Default focused button is Confirm. B / Circle cancels.
 * Blueprint handles button focus per platform.
 *
 * GDD reference: § 3.5 — Fast Travel (cost confirmation)
 * GDD reference: § 7.4 — Inn System (rest confirmation)
 * Phase 55
 */
UCLASS(Abstract)
class VGAME_API UVConfirmationDialogWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SHOW / HIDE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the dialog and make it visible.
     * Fires OnDialogShown for Blueprint to animate in and grab input focus.
     *
     * @param InTitle        Bold header text (e.g. "Rest at this inn?").
     * @param InDescription  Body text below the title (e.g. "Full HP/MP restore.").
     * @param InCostLabel    Short cost label (e.g. "Cost: 100g").
     *                       Pass FText::GetEmpty() to hide the cost row entirely.
     * @param InCostAmount   Numeric cost for display (e.g. 100 for 100g).
     *                       Ignored when InCostLabel is empty.
     * @param bPlayerCanAfford True if the player has enough to pay InCostAmount.
     *                       When false, the Confirm button is greyed out in Blueprint
     *                       and OnConfirmed will never fire.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialog")
    void ShowDialog(const FText& InTitle,
                    const FText& InDescription,
                    const FText& InCostLabel,
                    int32 InCostAmount,
                    bool bPlayerCanAfford);

    /**
     * Hide the dialog without triggering any delegate.
     * Called by NotifyConfirmed() and NotifyCancel() after broadcasting,
     * or externally to dismiss the dialog programmatically (e.g. if the
     * player enters combat while the dialog is open).
     */
    UFUNCTION(BlueprintCallable, Category = "Dialog")
    void HideDialog();


    // ─────────────────────────────────────────────────────────────────────
    // BUTTON EVENTS (called by Blueprint button bindings)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player activates the Confirm button.
     * Broadcasts OnConfirmed then calls HideDialog().
     * No-op if bPlayerCanAfford was false when ShowDialog() was called.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialog")
    void NotifyConfirmed();

    /**
     * Called by Blueprint when the player activates the Cancel button,
     * presses B/Circle, or presses Escape.
     * Broadcasts OnCancelled then calls HideDialog().
     */
    UFUNCTION(BlueprintCallable, Category = "Dialog")
    void NotifyCancelled();


    // ─────────────────────────────────────────────────────────────────────
    // CACHED DISPLAY STATE (read by Blueprint in OnDialogShown)
    // ─────────────────────────────────────────────────────────────────────

    /** Bold header text shown at the top of the dialog panel. */
    UPROPERTY(BlueprintReadOnly, Category = "Dialog")
    FText DialogTitle;

    /** Longer description shown below the title. */
    UPROPERTY(BlueprintReadOnly, Category = "Dialog")
    FText DialogDescription;

    /**
     * Short label for the cost row (e.g. "Cost: 100g" or "Cost: 1 Waystone charge").
     * Empty = hide the cost row entirely.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Dialog")
    FText CostLabel;

    /** Numeric cost value for additional display logic (e.g. colour the text red if unaffordable). */
    UPROPERTY(BlueprintReadOnly, Category = "Dialog")
    int32 CostAmount = 0;

    /**
     * True when the player can afford the dialog's cost.
     * Blueprint greys out the Confirm button and prevents NotifyConfirmed()
     * from executing when this is false.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Dialog")
    bool bCanAfford = true;

    /** True while the dialog is open. Guards against duplicate show/hide calls. */
    UPROPERTY(BlueprintReadOnly, Category = "Dialog")
    bool bIsOpen = false;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when the player presses Confirm and bCanAfford is true.
     * Caller binds this to execute the action (deduct gold, start rest, etc.).
     */
    UPROPERTY(BlueprintAssignable, Category = "Dialog")
    FVOnConfirmationConfirmed OnConfirmed;

    /**
     * Broadcast when the player presses Cancel or the dialog is dismissed
     * without confirmation. Caller binds this if it needs to clean up state.
     */
    UPROPERTY(BlueprintAssignable, Category = "Dialog")
    FVOnConfirmationCancelled OnCancelled;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by ShowDialog() after all UPROPERTY fields are populated.
     * Blueprint populates text blocks, sets Confirm button enabled state
     * from bCanAfford, plays the modal enter animation, and sets focus.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialog")
    void OnDialogShown();

    /**
     * Fired by HideDialog(). Blueprint plays the modal exit animation.
     * Must restore input focus to the previous widget (e.g. the inn menu).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialog")
    void OnDialogHidden();
};
