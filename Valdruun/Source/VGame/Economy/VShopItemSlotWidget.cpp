#include "VShopItemSlotWidget.h"


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVShopItemSlotWidget::InitializeSlot(FName InItemID, int32 InPrice,
                                           bool bInCanAfford, bool bInIsAtMaxStack)
{
    // Store all slot data so accessors return correct values after construction.
    ItemID        = InItemID;
    Price         = InPrice;
    bCanAfford    = bInCanAfford;
    bIsAtMaxStack = bInIsAtMaxStack;

    // Notify Blueprint  -  it binds the item icon texture, display name, quantity
    // string, and price text using the stored state via the accessor functions above.
    OnSlotDataReady(InItemID, InPrice, bInCanAfford, bInIsAtMaxStack);
}

void UVShopItemSlotWidget::SetSelected(bool bInSelected)
{
    // No-op if state is already correct  -  prevents redundant highlight animations.
    if (bInSelected == bIsSelected)
    {
        return;
    }

    bIsSelected = bInSelected;

    // Notify Blueprint to play the highlight-on or highlight-off animation.
    OnSelectionChanged(bIsSelected);
}

void UVShopItemSlotWidget::SetNewThisVisit(bool bInNewThisVisit)
{
    // No-op if badge state is already correct.
    if (bInNewThisVisit == bNewThisVisit)
    {
        return;
    }

    bNewThisVisit = bInNewThisVisit;

    // Notify Blueprint to show or hide the "NEW" badge overlay.
    OnNewThisVisitChanged(bNewThisVisit);
}

void UVShopItemSlotWidget::SetCanAfford(bool bInCanAfford)
{
    // No-op if affordability state is unchanged  -  avoids color-flip artifacts.
    if (bInCanAfford == bCanAfford)
    {
        return;
    }

    bCanAfford = bInCanAfford;

    // Notify Blueprint to update the price text color.
    OnAffordabilityChanged(bCanAfford);
}


// =============================================================================
// INTERACTION
// =============================================================================

void UVShopItemSlotWidget::NativeOnSlotClicked()
{
    // Greyed-out slots (player owns the max stack) are non-interactive.
    // The blueprint button should be disabled in this state, but guard here
    // as a failsafe in case the Blueprint forgets to do so.
    if (bIsAtMaxStack)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVShopItemSlotWidget::NativeOnSlotClicked  -  slot '%s' is at max stack, ignoring click."),
            *ItemID.ToString());
        return;
    }

    // Guard against uninitialized slots (should not happen in normal flow).
    if (ItemID == NAME_None)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopItemSlotWidget::NativeOnSlotClicked  -  slot has no ItemID assigned. "
                 "Call InitializeSlot() before adding to viewport."));
        return;
    }

    // Broadcast to VShopWidget (or VTradeWidget) so it can update selection state
    // and populate the item detail popup.
    OnSlotClicked.Broadcast(ItemID);
}
