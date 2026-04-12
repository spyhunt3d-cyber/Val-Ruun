#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

// We need the full EVInputContext type for HandleInputContextChanged.
#include "Input/VPlayerController.h"

// FVItemEntry is used in the inventory list delegate fired from OpenAssignMenu.
#include "VTypes.h"

#include "VHotbarWidget.generated.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVHotbarWidget
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVHotbarWidget
 *
 * Displays the 4-slot quick-use hotbar during exploration.
 * The widget shows each slot's assigned item icon and inventory count badge.
 * It hides when the player enters combat, menus, or cutscenes.
 *
 * ARCHITECTURE
 * ─────────────
 * C++ handles:
 *   - Binding/unbinding delegates in NativeConstruct/NativeDestruct
 *   - Context-change visibility logic (hide outside Exploration)
 *   - Slot-change refresh forwarding to Blueprint
 *   - Opening the assign menu (fires BIE, Blueprint creates the widget)
 *
 * Blueprint handles:
 *   - All visual rendering (icon images, count text, slot animations)
 *   - Assigning item icons via VDataRegistry lookups
 *   - Grey-out effect when a slot's item count reaches 0
 *   - Slot selection highlight animation
 *
 * ATTACH TO
 * ──────────
 * VHUD. Shown inside the exploration layout alongside VQuestTrackerWidget.
 * ZOrder: HotbarWidgetZOrder (30) — below quest tracker (35).
 *
 * GDD reference: § 5.2 — Inventory & Quick Use
 */
UCLASS(Abstract)
class VGAME_API UVHotbarWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Lifecycle ─────────────────────────────────────────────────────────────

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ── Slot Interaction ──────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player presses the hotkey for a slot
     * (e.g. D-pad direction or 1–4 number key).
     *
     * Routes to VHotbarComponent::UseItemInSlot(). The component fires
     * OnHotbarItemUsed which Blueprint binds separately to apply the effect.
     *
     * @param SlotIndex  0–3.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    void NotifySlotActivated(int32 SlotIndex);

    /**
     * Opens the assign menu for the given slot.
     * Fires OnOpenAssignMenu(SlotIndex, InventoryItems) so Blueprint can
     * create/show the VHotbarAssignWidget with the filtered item list.
     *
     * @param SlotIndex  0–3.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    void NotifyOpenAssignMenu(int32 SlotIndex);


    // ── BlueprintImplementableEvents ─────────────────────────────────────────

    /**
     * Fired when a slot's item assignment changes (or the slot is cleared).
     * Blueprint updates the slot icon, count badge, and grey-out state.
     *
     * @param SlotIndex   0–3.
     * @param ItemID      NAME_None if the slot was cleared.
     * @param ItemCount   Current inventory count after the change (0 = greyed out).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
    void OnSlotUpdated(int32 SlotIndex, FName ItemID, int32 ItemCount);

    /**
     * Fired when an item is successfully consumed via UseItemInSlot().
     * Blueprint plays the use animation (flash, brief scale pop) and
     * updates the count badge.
     *
     * @param SlotIndex       0–3.
     * @param ItemID          The item that was consumed.
     * @param RemainingCount  How many the player still holds (0 = grey out slot).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
    void OnSlotItemUsed(int32 SlotIndex, FName ItemID, int32 RemainingCount);

    /**
     * Fired when the widget should show (entering Exploration context).
     * Blueprint plays the slide-in or fade-in animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
    void OnHotbarShown();

    /**
     * Fired when the widget should hide (leaving Exploration context).
     * Blueprint plays the slide-out or fade-out animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
    void OnHotbarHidden();

    /**
     * Fired when the player requests to open the assign menu for a slot.
     * Blueprint creates BP_VHotbarAssignWidget and passes the item list.
     *
     * @param SlotIndex       Which slot is being assigned.
     * @param InventoryItems  All items the player currently holds (unfiltered).
     *                        Blueprint filters by EVItemType::Consumable via VDataRegistry.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
    void OnOpenAssignMenu(int32 SlotIndex, const TArray<FVItemEntry>& InventoryItems);


private:

    // ── Delegate Handlers ─────────────────────────────────────────────────────

    /**
     * Bound to VHotbarComponent::OnHotbarSlotChanged.
     * Forwards the slot update to Blueprint via OnSlotUpdated().
     * Requires UFUNCTION() — UE5 dynamic delegates resolve callbacks via reflection.
     */
    UFUNCTION()
    void HandleSlotChanged(int32 SlotIndex, FName ItemID);

    /**
     * Bound to VHotbarComponent::OnHotbarItemUsed.
     * Forwards the use event to Blueprint via OnSlotItemUsed().
     * Requires UFUNCTION() — UE5 dynamic delegates resolve callbacks via reflection.
     */
    UFUNCTION()
    void HandleItemUsed(int32 SlotIndex, FName ItemID, int32 RemainingCount);

    /**
     * Bound to AVValdruunPlayerController::OnInputContextChanged.
     * Hides the hotbar outside Exploration context; shows it on return.
     * Requires UFUNCTION() — same reflection requirement as above.
     */
    UFUNCTION()
    void HandleInputContextChanged(EVInputContext OldContext, EVInputContext NewContext);

    /**
     * Shows or hides the hotbar widget.
     * Redundancy guard (bIsVisible) prevents duplicate OnHotbarShown/OnHotbarHidden
     * events when two identical contexts arrive in sequence.
     */
    void SetHotbarVisible(bool bVisible);


    // ── Cached References ─────────────────────────────────────────────────────

    /**
     * Weak pointer to the protagonist's VHotbarComponent.
     * Cached in NativeConstruct for fast use-item and slot-read operations.
     * TWeakObjectPtr because the pawn can be GC'd on level transition.
     */
    UPROPERTY()
    TWeakObjectPtr<class UVHotbarComponent> CachedHotbar;

    /**
     * Weak pointer to the protagonist's VInventoryComponent.
     * Used when building the item list for the assign menu.
     */
    UPROPERTY()
    TWeakObjectPtr<class UVInventoryComponent> CachedInventory;

    /**
     * Tracks current visibility to prevent duplicate show/hide events.
     * True after OnHotbarShown fires; false after OnHotbarHidden fires.
     * Mirrors the bIsVisible guard used by VQuestTrackerWidget (Phase 69).
     */
    bool bIsVisible = false;
};
