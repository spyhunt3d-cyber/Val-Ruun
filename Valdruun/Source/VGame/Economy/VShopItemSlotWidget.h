#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VShopItemSlotWidget.generated.h"


// =============================================================================
// DELEGATE
// =============================================================================

/**
 * Broadcast when this slot is clicked by the player.
 * VShopWidget (or VTradeWidget) binds to this to drive selection state.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnShopSlotClicked,
    FName, ItemID);


// =============================================================================
// SHOP ITEM SLOT WIDGET
// =============================================================================

/**
 * UVShopItemSlotWidget
 *
 * A single row in either the shop buy panel or the player sell panel.
 * Displays the item icon, display name, quantity available/owned, and price.
 *
 * VISUAL STATES (Blueprint implements these; C++ drives the data)
 * ─────────────────────────────────────────────────────────────────
 * bCanAfford = false     → price text shown in red (can't buy this item)
 * bIsAtMaxStack = true   → entire slot greyed out (inventory full for this item)
 * bIsSelected = true     → slot highlighted (ring or underline per art direction)
 * bIsNewThisVisit = true → "NEW" badge shown — Fettlewick VTradeWidget only
 *
 * USAGE PATTERN
 * ─────────────
 * 1. VShopWidget calls InitializeSlot(ItemID, Price, bCanAfford, bIsAtMaxStack).
 * 2. Blueprint's OnSlotDataReady event populates icon, name, quantity, price text.
 * 3. Blueprint's Button widget OnClicked calls NativeOnSlotClicked().
 * 4. NativeOnSlotClicked broadcasts OnSlotClicked(ItemID) → VShopWidget::SelectShopItem.
 *
 * GDD reference: § 8.2 — Economy, shop display
 * Phase 29 — Shop Transaction System
 */
UCLASS(Abstract)
class VALDRUUN_API UVShopItemSlotWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate this slot with item data.
     * Call once per slot when building the shop or sell panel list.
     * Fires OnSlotDataReady BlueprintImplementableEvent after storing values.
     *
     * @param InItemID        DataTable row key — stored for delegate payload.
     * @param InPrice         Gold price to display (buy price or sell price).
     * @param bInCanAfford    False = player cannot afford; Blueprint shows red price.
     * @param bInIsAtMaxStack True = player's stack is full; slot is non-interactive.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop Slot")
    void InitializeSlot(FName InItemID, int32 InPrice, bool bInCanAfford, bool bInIsAtMaxStack);

    /**
     * Mark this slot as the currently selected item.
     * VShopWidget deselects the previous slot before selecting the new one.
     * No-op if state is unchanged. Fires OnSelectionChanged.
     *
     * @param bInSelected  True = selected (highlight on), False = deselected.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop Slot")
    void SetSelected(bool bInSelected);

    /**
     * Show or hide the "New this visit" badge.
     * Called by VTradeWidget for Fettlewick's rotating unique stock.
     * Standard shop slots never call this — badge stays hidden.
     * No-op if state is unchanged. Fires OnNewThisVisitChanged.
     *
     * @param bInNewThisVisit  True = badge visible.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop Slot")
    void SetNewThisVisit(bool bInNewThisVisit);

    /**
     * Update whether the price appears affordable (used after gold changes).
     * VShopWidget calls this after a purchase refreshes the can-afford states.
     * Fires OnAffordabilityChanged.
     *
     * @param bInCanAfford  True = player can currently afford this slot's price.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop Slot")
    void SetCanAfford(bool bInCanAfford);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the item ID this slot represents (set by InitializeSlot). */
    UFUNCTION(BlueprintPure, Category = "Shop Slot")
    FName GetItemID() const { return ItemID; }

    /** Returns the price this slot was initialized with (buy or sell price). */
    UFUNCTION(BlueprintPure, Category = "Shop Slot")
    int32 GetPrice() const { return Price; }

    /**
     * True if the player can currently afford this item (buy panel only).
     * Re-checked after every gold transaction via SetCanAfford().
     */
    UFUNCTION(BlueprintPure, Category = "Shop Slot")
    bool CanAfford() const { return bCanAfford; }

    /**
     * True if the player's inventory is at the stack cap for this item.
     * Non-interactive — NativeOnSlotClicked() early-outs when this is true.
     */
    UFUNCTION(BlueprintPure, Category = "Shop Slot")
    bool IsAtMaxStack() const { return bIsAtMaxStack; }

    /** True if this slot is the currently active selection. */
    UFUNCTION(BlueprintPure, Category = "Shop Slot")
    bool IsSelected() const { return bIsSelected; }

    /** True when this item is flagged as new for the current merchant visit. */
    UFUNCTION(BlueprintPure, Category = "Shop Slot")
    bool IsNewThisVisit() const { return bNewThisVisit; }


    // ─────────────────────────────────────────────────────────────────────
    // INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint's Button widget OnClicked event when the player clicks
     * this slot. Broadcasts OnSlotClicked(ItemID) unless the slot is at max stack.
     * Blueprint Button → OnClicked → NativeOnSlotClicked().
     */
    UFUNCTION(BlueprintCallable, Category = "Shop Slot")
    void NativeOnSlotClicked();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired immediately after InitializeSlot() completes.
     * Blueprint binds icon, name, quantity, and price text here.
     * All display params passed for convenience — avoids separate accessor calls.
     *
     * @param InItemID        The item this slot represents.
     * @param InPrice         Gold price (0 until Phase 48 DataTable integration).
     * @param bInCanAfford    False = show red price text.
     * @param bInIsAtMaxStack True = grey out the slot.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop Slot")
    void OnSlotDataReady(FName InItemID, int32 InPrice, bool bInCanAfford, bool bInIsAtMaxStack);

    /**
     * Fired when SetSelected() changes the selection state.
     * Blueprint plays the highlight-on or highlight-off animation.
     *
     * @param bNowSelected  True = slot became selected.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop Slot")
    void OnSelectionChanged(bool bNowSelected);

    /**
     * Fired when SetNewThisVisit() changes the badge state.
     * Blueprint shows or hides the "NEW" badge overlay on this slot.
     *
     * @param bNowNew  True = badge should be visible.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop Slot")
    void OnNewThisVisitChanged(bool bNowNew);

    /**
     * Fired when SetCanAfford() changes the affordability state.
     * Blueprint switches the price text color (red = can't afford, normal = can).
     *
     * @param bNowAffordable  True = price text should be normal color.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop Slot")
    void OnAffordabilityChanged(bool bNowAffordable);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when the player clicks this slot (and it is interactive).
     * VShopWidget binds to all slots' OnSlotClicked to route selection.
     */
    UPROPERTY(BlueprintAssignable, Category = "Shop Slot")
    FVOnShopSlotClicked OnSlotClicked;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Item ID stored during InitializeSlot — payload for OnSlotClicked. */
    FName ItemID = NAME_None;

    /** Buy price or sell price stored during InitializeSlot. */
    int32 Price = 0;

    /** False when the player's gold is insufficient for this item (buy panel). */
    bool bCanAfford = true;

    /** True when the player's inventory is full for this item — slot is locked. */
    bool bIsAtMaxStack = false;

    /** True while this slot is the active selection in its parent widget. */
    bool bIsSelected = false;

    /** True while the "New this visit" badge should be shown (VTradeWidget only). */
    bool bNewThisVisit = false;
};
