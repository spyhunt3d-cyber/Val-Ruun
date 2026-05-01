#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/VEnchantmentData.h"    // UVEnchantmentData, EVEnchantFailReason
#include "Items/VWeaponData.h"         // UVWeaponData
#include "Items/VArmorData.h"          // UVArmorData
#include "VEnchantmentWidget.generated.h"

class UVEnchantmentSystem;
class UVCraftingSystem;
class UVCurrencyManager;
class UVStatRecalculationSystem;

/**
 * UVEnchantmentWidget
 *
 * Abstract UUserWidget for the enchantment station UI panel.
 * C++ owns all data, query logic, and state transitions.
 * Blueprint implements visual layout, animations, and slot display.
 *
 * DISPLAY FLOW
 * ─────────────
 * 1. Blueprint opens the panel and calls ShowEnchantmentsForWeapon() or
 *    ShowEnchantmentsForArmor() with the item currently focused in the
 *    equipment screen.
 * 2. C++ queries VEnchantmentSystem, builds the state, fires BIEs.
 * 3. Blueprint renders available enchantments, used slots, and gold cost.
 * 4. Player selects an enchantment — Blueprint calls ConfirmApply().
 * 5. C++ deducts gold, applies enchantment, triggers VStatRecalculationSystem,
 *    fires OnEnchantmentConfirmed.
 *
 * Z-ORDER
 * ────────
 * EnchantmentWidgetZOrder = 35 (VGameConstants.h) — above HUD (15) and
 * inventory screen (~30), below skill preview (31)... actually sits at 35
 * which is one notch above skill preview. Craft/enchant panel is modal.
 *
 * GDD reference: § 5.3 — Enchantment System
 * Phase 101 — Enchantment Slot System
 */
UCLASS(Abstract)
class VGAME_API UVEnchantmentWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /** Called by UE when the widget is created — caches subsystem pointers. */
    virtual void NativeConstruct() override;

    /** Called when the widget is closed — clears cached state. */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // ENTRY POINTS (called by Blueprint equipment screen)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Show the enchantment panel for a weapon.
     * Derives ItemKey from WeaponData->GetFName() (unique per DataAsset).
     * Fires OnEnchantmentPanelRefreshed with applied and available enchantments.
     * @param WeaponData  The weapon currently focused in the equipment screen.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment Widget")
    void ShowEnchantmentsForWeapon(UVWeaponData* WeaponData);

    /**
     * Show the enchantment panel for armor or an accessory.
     * Derives ItemKey from ArmorData->ItemID.
     * Fires OnEnchantmentPanelRefreshed with applied and available enchantments.
     * @param ArmorData  The armor/accessory currently focused in the equipment screen.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment Widget")
    void ShowEnchantmentsForArmor(UVArmorData* ArmorData);

    /**
     * Confirm applying the currently selected enchantment.
     * - Validates CanApplyEnchantment again (defense in depth).
     * - Deducts gold via VCurrencyManager.
     * - Calls VEnchantmentSystem::ApplyEnchantment.
     * - Triggers VStatRecalculationSystem::RecalculateAll on the protagonist.
     * - Fires OnEnchantmentConfirmed on success or OnEnchantmentFailed on failure.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment Widget")
    void ConfirmApply();

    /**
     * Confirm removing the currently selected applied enchantment.
     * - Calls VEnchantmentSystem::RemoveEnchantment.
     * - Triggers stat recalculation.
     * - Fires OnEnchantmentRemoveConfirmed.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment Widget")
    void ConfirmRemove();

    /**
     * Set which enchantment (from the available list) is currently highlighted.
     * Called by Blueprint when the player moves cursor over an enchantment option.
     * @param EnchantmentID  FName of the highlighted enchantment, or NAME_None to clear.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment Widget")
    void SetSelectedEnchantment(FName EnchantmentID);

    /**
     * Set which applied enchantment slot is highlighted for potential removal.
     * @param SlotIndex  0-based index into the applied enchantments array, or -1 to clear.
     */
    UFUNCTION(BlueprintCallable, Category = "Enchantment Widget")
    void SetSelectedAppliedSlot(int32 SlotIndex);


    // ─────────────────────────────────────────────────────────────────────
    // QUERY HELPERS (BlueprintPure — called by Blueprint to build display)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns enchantments currently applied to the focused item.
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment Widget")
    TArray<UVEnchantmentData*> GetAppliedEnchantments() const;

    /**
     * Returns all registered enchantments that are VALID for the focused item —
     * matching type (Imprint for weapons, Weave/Binding for armor) and not
     * already applied. Does not filter by player level (UI shows locked options
     * grayed out rather than hiding them).
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment Widget")
    TArray<UVEnchantmentData*> GetAvailableEnchantments() const;

    /**
     * Returns whether the player can currently afford the selected enchantment.
     * Blueprint uses this to enable/disable the confirm button.
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment Widget")
    bool CanAffordSelected() const;

    /**
     * Returns the gold cost of the selected enchantment (0 if none selected).
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment Widget")
    int32 GetSelectedGoldCost() const;

    /**
     * Returns how many enchantment slots are available on the focused item
     * (MaxEnchantmentSlots - applied count, clamped to 0+).
     */
    UFUNCTION(BlueprintPure, Category = "Enchantment Widget")
    int32 GetRemainingSlots() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired after ShowEnchantmentsForWeapon/Armor — Blueprint rebuilds the
     * entire panel display with the current item's enchantment data.
     * @param ItemDisplayName  Item's display name for the panel header.
     * @param UsedSlots        How many slots are currently used.
     * @param MaxSlots         Maximum slots on this item (capped at 3).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Enchantment Widget")
    void OnEnchantmentPanelRefreshed(const FText& ItemDisplayName, int32 UsedSlots, int32 MaxSlots);

    /**
     * Fired when an enchantment is successfully applied.
     * Blueprint plays apply animation and updates the slot display.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Enchantment Widget")
    void OnEnchantmentConfirmed(UVEnchantmentData* AppliedEnchantment);

    /**
     * Fired when ConfirmApply fails (level too low, not enough gold, etc.).
     * Blueprint shows the appropriate error message.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Enchantment Widget")
    void OnEnchantmentFailed(EVEnchantFailReason FailReason);

    /**
     * Fired when an applied enchantment is removed.
     * Blueprint plays removal animation and updates the slot display.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Enchantment Widget")
    void OnEnchantmentRemoveConfirmed(FName RemovedEnchantmentID);


private:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Subsystem references — cached in NativeConstruct for performance. */
    UPROPERTY()
    TObjectPtr<UVEnchantmentSystem> EnchantSystem;

    UPROPERTY()
    TObjectPtr<UVCraftingSystem> CraftingSystem;

    UPROPERTY()
    TObjectPtr<UVCurrencyManager> CurrencyManager;

    UPROPERTY()
    TObjectPtr<UVStatRecalculationSystem> StatRecalcSystem;

    /** The item key for the currently focused item (weapon asset FName or armor ItemID). */
    FName CurrentItemKey = NAME_None;

    /** Whether the currently focused item is a weapon (true) or armor/accessory (false). */
    bool bCurrentItemIsWeapon = false;

    /** MaxEnchantmentSlots for the currently focused item. */
    int32 CurrentItemMaxSlots = 0;

    /** Display name of the currently focused item (for the panel header BIE). */
    FText CurrentItemDisplayName;

    /** The enchantment FName currently highlighted in the available list. NAME_None = none. */
    FName SelectedEnchantmentID = NAME_None;

    /** The applied slot index currently highlighted for removal. -1 = none. */
    int32 SelectedAppliedSlotIndex = -1;

    /**
     * Internal helper — refreshes state after ShowEnchantments* calls and
     * fires OnEnchantmentPanelRefreshed.
     */
    void RefreshPanel();
};
