#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"                       // EVInventorySortMode, FVItemEntry (Phase 68)
#include "VInventoryWidget.generated.h"

// Forward declarations — full headers in the .cpp.
class UVInventoryComponent;
class UVItemData;
class UVWeaponData;


/**
 * UVInventoryWidget
 *
 * The full-screen inventory panel. Inherits UUserWidget so it is built
 * and laid out in the UMG editor by Blueprint.
 *
 * WHAT THIS WIDGET DISPLAYS (GDD § 5.2)
 * ───────────────────────────────────────
 * • Item grid     — all stackable items in VInventoryComponent::Items
 * • Weapon slots  — up to 2 equipped weapons (VInventoryComponent::EquippedWeapons)
 *   Slot 1 always visible; Slot 2 greyed out until character Level 5
 *   (SecondWeaponSlotLevel = 5, from VGameConstants.h)
 * • Item detail   — name, description, stack count for the selected item
 *
 * DESIGN PATTERN
 * ──────────────
 * C++ holds the data layer:
 *   • SetInventoryComponent() links this widget to a character's inventory.
 *   • RefreshDisplay() re-reads the inventory and fires Blueprint hooks.
 *
 * Blueprint holds the visual layer:
 *   • Implements PopulateItemGrid, PopulateWeaponSlots, ShowItemDetail.
 *   • Calls TryEquipWeapon / TryUnequipWeapon in response to player input.
 *
 * USAGE
 * ─────
 * 1. Create the widget and call SetInventoryComponent(ProtagonistInventory).
 * 2. When the player opens the inventory screen, call RefreshDisplay().
 * 3. Blueprint handles all input from that point and calls the equip/unequip
 *    Blueprint-callable functions when the player confirms a change.
 *
 * GDD reference:       § 5.2 — Inventory & Equipment
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 */
UCLASS()
class VGAME_API UVInventoryWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Link this widget to the character's inventory component.
     * Must be called before RefreshDisplay() or any equip/unequip operations.
     * Safe to call again with a different inventory (e.g. swapping active character).
     *
     * @param InInventory  The VInventoryComponent to display. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void SetInventoryComponent(UVInventoryComponent* InInventory);

    /**
     * Re-read the inventory and fire all Blueprint populate hooks.
     * Call this when:
     *   • The inventory screen is opened.
     *   • An item is added, removed, or equipped during an open inventory screen.
     *   • The character levels up (Slot 2 unlock state may have changed).
     */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void RefreshDisplay();


    // ─────────────────────────────────────────────────────────────────────
    // EQUIP / UNEQUIP (Blueprint-callable, player input handlers)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to equip a weapon into the given slot.
     * Delegates to VInventoryComponent::EquipWeapon().
     * Slot 1 is always available. Slot 2 requires character level >= 5.
     * Calls RefreshDisplay() after a successful equip.
     *
     * @param WeaponData    The weapon DataAsset to equip.
     * @param SlotIndex     Which weapon slot to fill (0 = slot 1, 1 = slot 2).
     * @param CharLevel     The character's current level (needed for slot-2 gate).
     * @return              True if the weapon was equipped successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    bool TryEquipWeapon(UVWeaponData* WeaponData, int32 SlotIndex, int32 CharLevel);

    /**
     * Unequip the weapon in the given slot.
     * Delegates to VInventoryComponent::UnequipWeapon().
     * Calls RefreshDisplay() after a successful unequip.
     *
     * @param SlotIndex  Which slot to clear (0 = slot 1, 1 = slot 2).
     */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void TryUnequipWeapon(int32 SlotIndex);


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT DRAW HOOKS
    // Blueprint implements these to render inventory contents.
    // C++ fires them from RefreshDisplay().
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the item grid.
     * Blueprint should call GetAllItems() on CachedInventory and create
     * an entry widget per (ItemData, StackCount) pair.
     * Called by RefreshDisplay().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void PopulateItemGrid();

    /**
     * Populate the weapon slot displays.
     * Blueprint reads GetEquippedWeapons() from CachedInventory.
     * Slot 2 should be greyed out when CachedCharacterLevel < 5
     * (ValdruunConstants::SecondWeaponSlotLevel).
     * Called by RefreshDisplay().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void PopulateWeaponSlots();

    /**
     * Show the detail panel for a selected item.
     * Called by Blueprint when the player highlights an item in the grid.
     * Blueprint is responsible for calling this in response to user input.
     *
     * @param SelectedItem  The item to display details for.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void ShowItemDetail(UVItemData* SelectedItem);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (read by Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player changes the inventory sort mode (e.g. by pressing
     * a sort-cycle button in BP_VInventoryWidget).
     * Updates CurrentSortMode and calls RefreshDisplay() so PopulateItemGrid
     * fires immediately with the new sort applied.
     * Blueprint reads CurrentSortMode inside PopulateItemGrid to decide whether
     * to call GetItemsSortedByQuantity() or GetAllItemsAsArray() + DataRegistry sort.
     *
     * @param NewMode  The sort mode the player selected.
     *
     * Phase 68 — Inventory Sort
     */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void NotifySortModeChanged(EVInventorySortMode NewMode);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (read by Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The active sort mode for the item grid.
     * Default = Default (flat array, hash-based TMap iteration order).
     * Blueprint reads this in PopulateItemGrid to choose its sort strategy:
     *   ByQuantityDescending → call GetItemsSortedByQuantity(true) on CachedInventory
     *   Other modes          → call GetAllItemsAsArray() + Blueprint VDataRegistry sort
     *
     * BlueprintReadOnly — only C++ sets this via NotifySortModeChanged()
     * so that RefreshDisplay() is always called alongside the mode change.
     *
     * Phase 68 — Inventory Sort
     */
    UPROPERTY(BlueprintReadOnly, Category = "Inventory")
    EVInventorySortMode CurrentSortMode = EVInventorySortMode::Default;

    /**
     * The inventory component this widget is currently displaying.
     * Set by SetInventoryComponent(). Blueprint reads this in PopulateItemGrid
     * and PopulateWeaponSlots for live data queries.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Inventory")
    TObjectPtr<UVInventoryComponent> CachedInventory;

    /**
     * The character's current level, cached during the last RefreshDisplay() call.
     * Blueprint reads this in PopulateWeaponSlots to show/grey out Slot 2.
     * Default 0 means RefreshDisplay() has not been called yet.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Inventory")
    int32 CachedCharacterLevel = 0;


protected:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget overrides
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the widget is constructed. Logs a warning if the inventory
     * component has not been set yet so that Blueprint setup errors are obvious.
     */
    virtual void NativeConstruct() override;
};
