#include "VConfirmationDialogWidget.h"


// =============================================================================
// SHOW / HIDE
// =============================================================================

void UVConfirmationDialogWidget::ShowDialog(
    const FText& InTitle,
    const FText& InDescription,
    const FText& InCostLabel,
    int32 InCostAmount,
    bool bPlayerCanAfford)
{
    // Guard against showing the dialog when it is already open.
    if (bIsOpen)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VConfirmationDialogWidget::ShowDialog — dialog already open. "
                    "Call HideDialog() before showing a new one."));
        return;
    }

    // Cache all display state before Blueprint reads it.
    DialogTitle       = InTitle;
    DialogDescription = InDescription;
    CostLabel         = InCostLabel;
    CostAmount        = InCostAmount;
    bCanAfford        = bPlayerCanAfford;
    bIsOpen           = true;

    // Blueprint populates text blocks, handles Confirm button greying, and animates in.
    OnDialogShown();
}

void UVConfirmationDialogWidget::HideDialog()
{
    if (!bIsOpen)
    {
        return;
    }

    bIsOpen = false;

    // Blueprint plays exit animation and restores input focus.
    OnDialogHidden();
}


// =============================================================================
// BUTTON EVENTS
// =============================================================================

void UVConfirmationDialogWidget::NotifyConfirmed()
{
    // Guard: do nothing if the player cannot afford the cost.
    // Blueprint should also grey the button, but C++ enforces the rule.
    if (!bCanAfford)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VConfirmationDialogWidget::NotifyConfirmed — player cannot afford "
                    "this action. Confirm ignored."));
        return;
    }

    // Guard against confirming a closed dialog (e.g., double-press).
    if (!bIsOpen)
    {
        return;
    }

    // Broadcast before hiding so listeners can read the dialog's state if needed.
    OnConfirmed.Broadcast();

    // Close the dialog after broadcasting.
    HideDialog();
}

void UVConfirmationDialogWidget::NotifyCancelled()
{
    if (!bIsOpen)
    {
        return;
    }

    // Broadcast cancel before hiding so callers can clean up state.
    OnCancelled.Broadcast();

    HideDialog();
}
