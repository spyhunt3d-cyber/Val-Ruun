#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

// FVItemEntry holds ItemID + Count — needed for the filtered consumable list.
#include "VTypes.h"

#include "VHotbarAssignWidget.generated.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVHotbarAssignWidget
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVHotbarAssignWidget
 *
 * Modal overlay for assigning a consumable item to a hotbar slot.
 * Shown when the player long-presses (or opens context) on an empty or
 * occupied hotbar slot.
 *
 * ARCHITECTURE
 * ─────────────
 * C++ handles:
 *   - Tracking which slot is being assigned (ActiveSlotIndex)
 *   - Confirming or cancelling the assignment via VHotbarComponent
 *   - Forwarding events to Blueprint for animation
 *
 * Blueprint handles:
 *   - Building the scrollable consumable list from InventoryItems
 *   - Filtering the incoming TArray<FVItemEntry> to Consumable type only
 *     via VDataRegistry (same delegation pattern as VEquipmentWidget Phase 58)
 *   - Rendering item icons, names, and count badges
 *   - Highlight / selection animation
 *   - "Clear Slot" button visibility (hidden when slot is already empty)
 *
 * FILTERING NOTE
 * ───────────────
 * OnPopulated receives ALL inventory items. Blueprint must call
 * UVDataRegistry::GetItem(ItemID) to read ItemType and include only
 * EVItemType::Consumable entries. C++ avoids a DataRegistry dependency
 * to stay clean of DataAsset loading in the UI layer.
 *
 * GDD reference: § 5.2 — Inventory & Quick Use
 */
UCLASS(Abstract)
class VGAME_API UVHotbarAssignWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Setup ─────────────────────────────────────────────────────────────────

    /**
     * Initialize the widget before showing it.
     * Must be called immediately after creation, before AddToViewport.
     *
     * @param InSlotIndex    0–3: the hotbar slot being assigned.
     * @param InItems        All inventory items (unfiltered). Blueprint filters
     *                       to Consumable type via VDataRegistry.
     * @param bSlotOccupied  True if the slot already has an item assigned.
     *                       Blueprint uses this to show/hide the "Clear Slot" button.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar|Assign")
    void OpenForSlot(int32 InSlotIndex, const TArray<FVItemEntry>& InItems, bool bSlotOccupied);


    // ── Player Input ──────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player confirms their item selection.
     * Routes to VHotbarComponent::AssignItemToSlot().
     * If the assignment succeeds, fires OnAssignConfirmed and closes.
     *
     * @param ItemID  The item selected from the list.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar|Assign")
    void NotifyItemSelected(FName ItemID);

    /**
     * Called by Blueprint when the player chooses "Clear Slot".
     * Routes to VHotbarComponent::ClearSlot().
     * Fires OnAssignConfirmed (with NAME_None) and closes.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar|Assign")
    void NotifyClearSlot();

    /**
     * Called by Blueprint when the player cancels without selecting.
     * Fires OnAssignCancelled and removes the widget.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar|Assign")
    void NotifyCancel();


    // ── Queries ───────────────────────────────────────────────────────────────

    /**
     * Returns the slot index this widget is currently operating on.
     * Blueprint reads this to display the slot number in the panel header.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar|Assign")
    int32 GetActiveSlotIndex() const { return ActiveSlotIndex; }

    /**
     * Returns true if the slot had an item assigned when the widget was opened.
     * Blueprint uses this to show/hide the "Clear Slot" option.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar|Assign")
    bool IsSlotOccupied() const { return bWasSlotOccupied; }


    // ── BlueprintImplementableEvents ─────────────────────────────────────────

    /**
     * Fired when OpenForSlot() completes setup.
     * Blueprint populates the consumable list from Items, shows the panel,
     * and plays the open animation.
     *
     * @param SlotIndex  0–3.
     * @param Items      All inventory items — Blueprint filters to Consumable.
     * @param bOccupied  Show "Clear Slot" button if true.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar|Assign")
    void OnPopulated(int32 SlotIndex, const TArray<FVItemEntry>& Items, bool bOccupied);

    /**
     * Fired after a successful assignment (item selected or slot cleared).
     * Blueprint plays the confirm animation then calls RemoveFromParent().
     *
     * @param SlotIndex  The slot that was assigned.
     * @param ItemID     The newly assigned item, or NAME_None if cleared.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar|Assign")
    void OnAssignConfirmed(int32 SlotIndex, FName ItemID);

    /**
     * Fired when the player cancels without making a selection.
     * Blueprint plays the cancel animation then calls RemoveFromParent().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar|Assign")
    void OnAssignCancelled();


private:

    // ── Cached References ─────────────────────────────────────────────────────

    /**
     * Weak pointer to the protagonist's VHotbarComponent.
     * Resolved via GetOwningPlayer()->GetPawn() in OpenForSlot().
     */
    UPROPERTY()
    TWeakObjectPtr<class UVHotbarComponent> CachedHotbar;

    /** Which slot (0–3) this assign session is targeting. */
    int32 ActiveSlotIndex = 0;

    /** Whether the slot had an item when the widget was opened. */
    bool bWasSlotOccupied = false;

    /** Guard: prevents confirm/cancel from firing multiple times. */
    bool bChoiceMade = false;
};
