#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VEquipmentSlot.h"   // EVEquipmentSlot, FVEquipmentStatBonuses
#include "VItemData.h"        // UVItemData, EVItemType
#include "VWeaponData.h"      // UVWeaponData
#include "VEquipmentComponent.generated.h"

// Forward declarations — full headers in the .cpp.
class AVBaseCharacter;
class UVSkillStateTracker;
class UVWeaponSkillTree;


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATES
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Fired whenever any equipment slot changes (equip or unequip).
 * VEquipmentWidget listens to this to refresh its slot displays.
 * VStatRecalculationSystem binds to this to trigger a stat recalculation.
 *
 * @param ChangedSlot   The slot that was just changed.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEquipmentChanged,
    EVEquipmentSlot, ChangedSlot);


// ─────────────────────────────────────────────────────────────────────────────
// COMPONENT
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVEquipmentComponent
 *
 * Actor component that manages the four equipment slots for one character.
 * Attach to every AVBaseCharacter (protagonist and companions).
 * Enemy characters do not use this component.
 *
 * FOUR SLOTS (GDD § 5.2)
 * ──────────────────────
 * PrimaryWeapon  — always unlocked (Level 1+). Holds UVWeaponData*.
 * SecondaryWeapon— locked until Level 5 (SecondWeaponSlotLevel). Holds UVWeaponData*.
 * Armor          — always unlocked. Holds UVItemData* (ItemType == Equipment).
 * Accessory      — always unlocked. Holds UVItemData* (ItemType == Equipment).
 *
 * EQUIP PIPELINE
 * ──────────────
 * Calling Equip() or EquipWeapon() will:
 *   1. Validate the slot is unlocked and the item type matches the slot.
 *   2. Return the currently equipped item to the inventory (via VInventoryComponent).
 *   3. Store the new item in the slot.
 *   4. Notify VSkillStateTracker + VWeaponSkillTree on weapon slot changes.
 *   5. Trigger UVStatRecalculationSystem::RecalculateAll() on the owning character.
 *   6. Broadcast OnEquipmentChanged.
 *
 * STAT BONUSES (Phase 58)
 * ───────────────────────
 * GetAggregateStatBonuses() returns the combined FVEquipmentStatBonuses struct.
 * Only ATKBonus is populated right now (from VWeaponData::ATKBonus).
 * Armor and accessory DEF/RES bonuses require VArmorData (future patch).
 * VStatRecalculationSystem reads GetAggregateStatBonuses() as part of its pipeline.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager serializes equipped item/weapon FNames per slot.
 * Call SetEquippedWeaponDirect() and SetEquippedItemDirect() to restore from save
 * without triggering the full equip pipeline (avoids double recalculation on load).
 *
 * GDD reference: § 5.2 — Equipment Slots
 * Phase 58 — Equipment System
 */
UCLASS(ClassGroup = "Valdruun", meta = (BlueprintSpawnableComponent))
class VGAME_API UVEquipmentComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVEquipmentComponent();

protected:

    /**
     * Caches the owner as AVBaseCharacter and validates it.
     * Logs an error if the owner is not a VBaseCharacter (wrong attachment).
     */
    virtual void BeginPlay() override;


    // ─────────────────────────────────────────────────────────────────────
    // EQUIP / UNEQUIP
    // ─────────────────────────────────────────────────────────────────────

public:

    /**
     * Equip a weapon into a weapon slot (PrimaryWeapon or SecondaryWeapon).
     *
     * Will fail and return false if:
     *   - WeaponData is null.
     *   - Slot is not PrimaryWeapon or SecondaryWeapon.
     *   - Slot is SecondaryWeapon and owner is below SecondWeaponSlotLevel (Level 5).
     *   - Owner does not have a VInventoryComponent (weapon cannot be unequipped to inventory).
     *
     * On success:
     *   - The previously equipped weapon (if any) is returned to the inventory.
     *   - The new weapon is stored in the slot.
     *   - VSkillStateTracker and VWeaponSkillTree are notified.
     *   - VStatRecalculationSystem::RecalculateAll() is called.
     *   - OnEquipmentChanged is broadcast.
     *
     * @param WeaponData  The weapon DataAsset to equip. Must not be null.
     * @param Slot        PrimaryWeapon or SecondaryWeapon only.
     * @return            True if the weapon was equipped successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    bool EquipWeapon(UVWeaponData* WeaponData, EVEquipmentSlot Slot);

    /**
     * Equip an item (armor or accessory) into a non-weapon slot.
     *
     * Will fail and return false if:
     *   - ItemData is null.
     *   - Slot is PrimaryWeapon or SecondaryWeapon (use EquipWeapon for those).
     *   - ItemData->ItemType != EVItemType::Equipment.
     *   - Owner does not have a VInventoryComponent.
     *
     * On success:
     *   - The previously equipped item (if any) is returned to the inventory.
     *   - The new item is stored in the slot.
     *   - VStatRecalculationSystem::RecalculateAll() is called.
     *   - OnEquipmentChanged is broadcast.
     *
     * @param ItemData  The item DataAsset to equip. Must have ItemType == Equipment.
     * @param Slot      Armor or Accessory only.
     * @return          True if the item was equipped successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    bool Equip(UVItemData* ItemData, EVEquipmentSlot Slot);

    /**
     * Remove whatever is in the given slot and return it to the inventory.
     * No-op if the slot is already empty.
     * Triggers stat recalculation and broadcasts OnEquipmentChanged on success.
     *
     * @param Slot  The slot to empty.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    void Unequip(EVEquipmentSlot Slot);


    // ─────────────────────────────────────────────────────────────────────
    // SLOT QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the slot is currently locked (cannot be equipped into).
     * Only SecondaryWeapon can be locked — it requires Level >= SecondWeaponSlotLevel.
     * All other slots are always unlocked.
     *
     * @param Slot  The slot to check.
     * @return      True if the slot is locked.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment")
    bool IsSlotLocked(EVEquipmentSlot Slot) const;

    /**
     * Returns the weapon equipped in a weapon slot, or null if empty/wrong slot type.
     * Only valid for PrimaryWeapon and SecondaryWeapon.
     *
     * @param Slot  PrimaryWeapon or SecondaryWeapon.
     * @return      The equipped UVWeaponData*, or null.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment")
    UVWeaponData* GetEquippedWeapon(EVEquipmentSlot Slot) const;

    /**
     * Returns the item equipped in a non-weapon slot, or null if empty/wrong slot type.
     * Only valid for Armor and Accessory.
     *
     * @param Slot  Armor or Accessory.
     * @return      The equipped UVItemData*, or null.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment")
    UVItemData* GetEquippedItem(EVEquipmentSlot Slot) const;

    /**
     * Returns true if the given slot holds an item (weapon or armor/accessory).
     *
     * @param Slot  The slot to check.
     * @return      True if an item is equipped in that slot.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment")
    bool IsSlotOccupied(EVEquipmentSlot Slot) const;

    /**
     * Returns the combined stat bonuses from all equipped items.
     * Used by VStatRecalculationSystem to apply the equipment layer.
     *
     * Phase 58: Only ATKBonus is populated (from weapon ATKBonus fields).
     * DEF/RES/SPD bonuses await VArmorData.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment")
    FVEquipmentStatBonuses GetAggregateStatBonuses() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore a weapon slot from save data WITHOUT triggering the full equip
     * pipeline. Used by VSaveManager on load to avoid double recalculation.
     * Does NOT return any previous weapon to inventory (save load starts empty).
     *
     * @param WeaponData  The weapon to restore. May be null (empty slot).
     * @param Slot        PrimaryWeapon or SecondaryWeapon.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Save")
    void SetEquippedWeaponDirect(UVWeaponData* WeaponData, EVEquipmentSlot Slot);

    /**
     * Restore an armor/accessory slot from save data WITHOUT triggering the full
     * equip pipeline. Used by VSaveManager on load.
     *
     * @param ItemData  The item to restore. May be null (empty slot).
     * @param Slot      Armor or Accessory.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Save")
    void SetEquippedItemDirect(UVItemData* ItemData, EVEquipmentSlot Slot);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast whenever any slot changes (equip or unequip).
     * VEquipmentWidget listens to refresh displays.
     * VStatRecalculationSystem binds here to trigger RecalculateAll.
     */
    UPROPERTY(BlueprintAssignable, Category = "Equipment")
    FOnEquipmentChanged OnEquipmentChanged;


private:

    // ─────────────────────────────────────────────────────────────────────
    // EQUIPPED ITEMS
    // ─────────────────────────────────────────────────────────────────────

    /** Primary weapon slot. Null = empty. */
    UPROPERTY()
    TObjectPtr<UVWeaponData> PrimaryWeapon;

    /**
     * Secondary weapon slot. Null = empty (or locked if Level < 5).
     * The lock is checked at equip-time — this pointer being null is valid
     * even at high levels (slot is just empty, not locked).
     */
    UPROPERTY()
    TObjectPtr<UVWeaponData> SecondaryWeapon;

    /** Armor slot. Null = empty. ItemType must be EVItemType::Equipment. */
    UPROPERTY()
    TObjectPtr<UVItemData> Armor;

    /** Accessory slot. Null = empty. ItemType must be EVItemType::Equipment. */
    UPROPERTY()
    TObjectPtr<UVItemData> Accessory;

    /**
     * Cached pointer to the owning AVBaseCharacter.
     * Set in BeginPlay(). Used to read the owner's Level for slot lock checks
     * and to call GetGameInstance() when finding the stat recalc subsystem.
     */
    UPROPERTY()
    TObjectPtr<AVBaseCharacter> OwnerCharacter;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Return an item to the owner's VInventoryComponent.
     * Used when a slot is replaced — the old item goes back to inventory.
     * If the owner has no VInventoryComponent, logs a warning and discards.
     *
     * @param WeaponData  The weapon to return (pass null to skip silently).
     */
    void ReturnWeaponToInventory(UVWeaponData* WeaponData);

    /**
     * Return a non-weapon item to the owner's VInventoryComponent.
     *
     * @param ItemData  The item to return (pass null to skip silently).
     */
    void ReturnItemToInventory(UVItemData* ItemData);

    /**
     * Notify VSkillStateTracker and VWeaponSkillTree that a weapon slot changed.
     * Called by EquipWeapon() after a weapon is stored.
     * VSkillStateTracker re-initializes its weapon node list.
     * VWeaponSkillTree::Initialize() loads the new tree.
     *
     * @param WeaponData  The newly equipped weapon (may be null if unequipping).
     * @param Slot        The slot that changed (PrimaryWeapon or SecondaryWeapon).
     */
    void NotifyWeaponSlotChanged(UVWeaponData* WeaponData, EVEquipmentSlot Slot);

    /**
     * Trigger a full stat recalculation via UVStatRecalculationSystem.
     * Called after every successful equip or unequip.
     * Finds the subsystem through GetGameInstance() — logs a warning if unavailable.
     */
    void TriggerStatRecalculation();
};
