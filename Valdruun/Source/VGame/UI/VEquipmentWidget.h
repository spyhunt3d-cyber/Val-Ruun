#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/VEquipmentSlot.h"   // EVEquipmentSlot, FVEquipmentStatBonuses
#include "Items/VItemData.h"        // UVItemData
#include "Items/VWeaponData.h"      // UVWeaponData
#include "Items/VArmorData.h"       // UVArmorData — Phase 77 stat-bonus armor DataAsset
#include "VTypes.h"                 // FVCharacterStats
#include "VEquipmentWidget.generated.h"

// Forward declarations.
class AVBaseCharacter;
class UVEquipmentComponent;
class UVStatRecalculationSystem;


// =============================================================================
// STAT COMPARISON ROW
// =============================================================================

/**
 * FVStatComparisonRow
 *
 * One row in the stat comparison panel shown when hovering an item
 * in the equipment filtered-inventory view.
 *
 * Displayed as:   "ATK     42  →  56   +14"  (green = improvement)
 *                 "DEF     18  →  18    +0"  (white = no change)
 *                 "SPD     31  →  28    -3"  (red   = worse)
 *
 * Phase 58 — Equipment System
 */
USTRUCT(BlueprintType)
struct FVStatComparisonRow
{
    GENERATED_BODY()

    /** Display label for the stat (e.g. "ATK", "DEF", "MaxHP"). */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Comparison")
    FText StatLabel;

    /** The stat value with the CURRENT equipped item (or 0 if slot is empty). */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Comparison")
    float CurrentValue = 0.0f;

    /** The stat value if the HOVERED item were equipped instead. */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Comparison")
    float NewValue = 0.0f;

    /**
     * Signed difference: NewValue - CurrentValue.
     * Positive = improvement, negative = worse, zero = no change.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Comparison")
    float Delta = 0.0f;

    /**
     * Display color for the comparison row.
     * Green if Delta > 0 (improvement), red if Delta < 0 (worse), white if no change.
     * Blueprint uses this to tint the delta text label.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Comparison")
    FLinearColor DeltaColor = FLinearColor::White;
};


// =============================================================================
// WIDGET CLASS
// =============================================================================

/**
 * UVEquipmentWidget
 *
 * Full-screen equipment management screen.
 *
 * LAYOUT (Blueprint implements)
 * ──────────────────────────────
 *   Left panel   — 4 equipment slot icons (Primary, Secondary, Armor, Accessory)
 *   Right panel  — filtered inventory list of equippable items for the active slot
 *   Bottom panel — stat comparison: current stats vs. hovered item
 *
 * FLOW
 * ─────
 *   1. Widget is opened and OpenForCharacter() is called.
 *   2. Blueprint populates slot display icons via OnSlotsRefreshed().
 *   3. Player clicks a slot → NotifySlotSelected() called.
 *   4. Widget builds filtered inventory list → OnInventoryFiltered() fired.
 *   5. Player hovers an item → NotifyItemHovered() called.
 *   6. Stat comparison is computed → OnStatComparisonReady() fired.
 *   7. Player confirms equip → NotifyEquipConfirmed() calls Equip/EquipWeapon.
 *   8. Equipment changes → OnSlotsRefreshed() fires again.
 *
 * SECONDARY WEAPON LOCK
 * ──────────────────────
 * If the SecondaryWeapon slot is locked (Level < 5), the slot icon is drawn
 * with a lock overlay. Clicking it fires OnLockedSlotClicked() so Blueprint
 * can show a tooltip explaining the Level 5 requirement.
 *
 * GDD reference: § 5.2 — Equipment Slots
 * Phase 58 — Equipment System
 */
UCLASS(Abstract)
class VGAME_API UVEquipmentWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // WIDGET LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    virtual void NativeConstruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // OPEN / CLOSE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the equipment screen for a specific character.
     * Caches the character and its VEquipmentComponent, then fires OnSlotsRefreshed()
     * to populate the four slot icons with their current contents.
     *
     * Call this immediately after AddToViewport() on the widget.
     *
     * @param Character  The character whose equipment to display. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment Widget")
    void OpenForCharacter(AVBaseCharacter* Character);

    /**
     * Close the equipment screen.
     * Clears cached state, fires OnWidgetClosed(), then calls RemoveFromParent().
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment Widget")
    void Close();


    // ─────────────────────────────────────────────────────────────────────
    // SLOT INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player clicks an equipment slot.
     *
     * If the slot is locked (SecondaryWeapon before Level 5), fires
     * OnLockedSlotClicked() instead of opening the inventory.
     *
     * If the slot is valid, updates ActiveSlot, builds the filtered inventory
     * list for that slot type, and fires OnInventoryFiltered().
     *
     * @param EquipSlot  The slot the player clicked.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment Widget")
    void NotifySlotSelected(EVEquipmentSlot EquipSlot);

    /**
     * Called by Blueprint when the player hovers over an item in the
     * filtered inventory list.
     *
     * Computes the stat comparison between the currently equipped item
     * in ActiveSlot and the hovered item, then fires OnStatComparisonReady().
     *
     * @param WeaponData  The hovered weapon (null if hovering a non-weapon item).
     * @param ItemData    The hovered non-weapon item (null if hovering a weapon).
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment Widget")
    void NotifyItemHovered(UVWeaponData* WeaponData, UVItemData* ItemData);

    /**
     * Called by Blueprint when the player stops hovering an item.
     * Fires OnStatComparisonCleared() so Blueprint hides the comparison panel.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment Widget")
    void NotifyItemUnhovered();

    /**
     * Called by Blueprint when the player hovers a VArmorData asset in the
     * filtered inventory list. This is the Phase 77 path — C++ can compute real
     * DEF/RES stat deltas because VArmorData carries those fields directly.
     *
     * Computes DEF and RES comparison rows against the currently equipped armor
     * in ActiveSlot and fires OnStatComparisonReady() with those rows.
     *
     * For SPD: only included in the comparison if the armor has a non-zero SPDBonus.
     *
     * @param ArmorData  The VArmorData asset the player is hovering. Null = no-op.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment Widget")
    void NotifyArmorHoveredWithData(UVArmorData* ArmorData);

    /**
     * Called by Blueprint when the player confirms equipping the selected item.
     *
     * Calls EquipWeapon() or Equip() on UVEquipmentComponent.
     * On success, fires OnSlotsRefreshed() with updated slot data.
     * On failure (slot locked, type mismatch), fires OnEquipFailed() with a reason.
     *
     * @param WeaponData  The weapon to equip (null if equipping a non-weapon item).
     * @param ItemData    The non-weapon item to equip (null if equipping a weapon).
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment Widget")
    void NotifyEquipConfirmed(UVWeaponData* WeaponData, UVItemData* ItemData);

    /**
     * Called by Blueprint when the player confirms unequipping the currently
     * selected slot. Returns the item to the inventory.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment Widget")
    void NotifyUnequipConfirmed();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES — Blueprint reads these to populate the slot display
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the weapon in the given weapon slot, or null if empty or wrong type.
     * Used by Blueprint to fill the slot icon.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment Widget")
    UVWeaponData* GetEquippedWeapon(EVEquipmentSlot EquipSlot) const;

    /**
     * Returns the item in the given non-weapon slot, or null if empty or wrong type.
     * Used by Blueprint to fill the slot icon.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment Widget")
    UVItemData* GetEquippedItem(EVEquipmentSlot EquipSlot) const;

    /**
     * Returns the VArmorData asset in the given armor/accessory slot, or null if
     * the slot is empty or was filled via the legacy Equip() path (VItemData only).
     * Used by Blueprint to show the armor tooltip and enhancement badge.
     *
     * @param EquipSlot  Armor or Accessory. Returns null for weapon slots.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment Widget")
    UVArmorData* GetEquippedArmor(EVEquipmentSlot EquipSlot) const;

    /**
     * Returns true if the slot is currently locked (SecondaryWeapon before Level 5).
     * Blueprint uses this to show the lock overlay on the slot icon.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment Widget")
    bool IsSlotLocked(EVEquipmentSlot EquipSlot) const;

    /**
     * Returns the currently active (selected) slot.
     * Blueprint uses this to highlight the selected slot icon.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment Widget")
    EVEquipmentSlot GetActiveSlot() const { return ActiveSlot; }

    /**
     * Returns true if a slot is currently selected (inventory panel is open).
     * False when the widget first opens before any slot is clicked.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment Widget")
    bool HasActiveSlot() const { return bHasActiveSlot; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called after OpenForCharacter() and after every equip/unequip.
     * Blueprint should re-query GetEquippedWeapon() / GetEquippedItem() for
     * all four slots to refresh the icons.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Equipment Widget")
    void OnSlotsRefreshed();

    /**
     * Called when a valid slot is clicked.
     * @param EquipSlot        The selected slot.
     * @param FilteredWeapons  Weapons in the player's inventory valid for this slot.
     * @param FilteredItems    Non-weapon items valid for this slot.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Equipment Widget")
    void OnInventoryFiltered(EVEquipmentSlot EquipSlot,
                             const TArray<UVWeaponData*>& FilteredWeapons,
                             const TArray<UVItemData*>& FilteredItems);

    /**
     * Called when the player hovers an item in the filtered inventory list.
     * Blueprint should show the stat comparison panel.
     * @param ComparisonRows  One row per stat that has a meaningful comparison value.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Equipment Widget")
    void OnStatComparisonReady(const TArray<FVStatComparisonRow>& ComparisonRows);

    /**
     * Called when the player stops hovering an item.
     * Blueprint should hide the stat comparison panel.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Equipment Widget")
    void OnStatComparisonCleared();

    /**
     * Called when the player hovers a VArmorData asset and the DEF/RES/SPD
     * comparison rows are ready for display.
     *
     * Phase 77: This is the live armor hover path. Blueprint receives the same
     * TArray<FVStatComparisonRow> as for weapons — just wire it to the same
     * stat comparison panel widget.
     *
     * @param ArmorItemID  The ItemID of the hovered armor (cross-ref to VItemData
     *                     for display name / icon lookups in Blueprint).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Equipment Widget")
    void OnArmorHovered(FName ArmorItemID);

    /**
     * Called when the player clicks the locked SecondaryWeapon slot.
     * Blueprint should display a tooltip: "Requires Level 5".
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Equipment Widget")
    void OnLockedSlotClicked();

    /**
     * Called when an equip attempt fails.
     * @param Reason  Text explaining why the equip failed (for a brief HUD flash).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Equipment Widget")
    void OnEquipFailed(const FText& Reason);

    /**
     * Called when Close() is called, before RemoveFromParent().
     * Blueprint plays the close animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Equipment Widget")
    void OnWidgetClosed();


private:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The character whose equipment this widget is displaying.
     * Set by OpenForCharacter(). Weak pointer — character may be GC'd.
     */
    TWeakObjectPtr<AVBaseCharacter> CachedCharacter;

    /**
     * The equipment component on CachedCharacter.
     * Set by OpenForCharacter(). Weak pointer for GC safety.
     */
    TWeakObjectPtr<UVEquipmentComponent> CachedEquipComp;

    /**
     * The slot the player has currently selected (clicked).
     * Determines which items appear in the inventory filter panel.
     * Only valid when bHasActiveSlot == true.
     */
    EVEquipmentSlot ActiveSlot = EVEquipmentSlot::PrimaryWeapon;

    /**
     * True once NotifySlotSelected() has been called at least once.
     * Guards against BlueprintPure queries before a slot is selected.
     */
    bool bHasActiveSlot = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build the filtered inventory list for the given slot type.
     * Weapon slots: finds all UVWeaponData assets in the inventory.
     * Armor/Accessory slots: finds all UVItemData with ItemType == Equipment.
     *
     * @param EquipSlot             The active slot being filtered for.
     * @param OutWeapons       Output: weapons valid for this slot.
     * @param OutItems         Output: non-weapon items valid for this slot.
     */
    void BuildFilteredInventory(EVEquipmentSlot EquipSlot,
                                TArray<UVWeaponData*>& OutWeapons,
                                TArray<UVItemData*>& OutItems) const;

    /**
     * Compute stat comparison rows for swapping in the given weapon.
     * Simulates equipping WeaponData into ActiveSlot and computes the
     * stat delta vs. what's currently equipped.
     *
     * @param WeaponData  The weapon the player is hovering.
     * @return            Array of FVStatComparisonRow (one per affected stat).
     */
    TArray<FVStatComparisonRow> BuildWeaponComparisonRows(
        UVWeaponData* WeaponData) const;

    /**
     * Compute stat comparison rows for swapping in the given non-weapon item.
     * UVItemData has no stat bonus fields — this always returns an empty array.
     * Armor stat comparisons use BuildArmorComparisonRows() via
     * NotifyArmorHoveredWithData() instead.
     *
     * @param ItemData  The item the player is hovering.
     * @return          Empty array (VItemData carries no stat bonuses).
     */
    TArray<FVStatComparisonRow> BuildItemComparisonRows(UVItemData* ItemData) const;

    /**
     * Compute stat comparison rows for swapping in a VArmorData asset.
     * Produces rows for DEF, RES, and (if non-zero) SPD by comparing the
     * hovered armor's bonuses against whatever is currently in ActiveSlot.
     *
     * Phase 77 — this replaces the Phase 58 empty-array stub for armor hovers.
     *
     * @param ArmorData  The VArmorData asset the player is hovering. Must not be null.
     * @return           Array of FVStatComparisonRow for DEF/RES/SPD deltas.
     */
    TArray<FVStatComparisonRow> BuildArmorComparisonRows(UVArmorData* ArmorData) const;

    /**
     * Create one FVStatComparisonRow for a single stat.
     * Assigns DeltaColor: green (improvement > 0), red (worse < 0), white (same).
     *
     * @param Label         Short stat name (e.g. "ATK").
     * @param CurrentValue  The stat value with current equipment.
     * @param NewValue      The stat value with the hovered item.
     * @return              Populated FVStatComparisonRow.
     */
    FVStatComparisonRow MakeComparisonRow(const FText& Label,
                                          float CurrentValue,
                                          float NewValue) const;
};
