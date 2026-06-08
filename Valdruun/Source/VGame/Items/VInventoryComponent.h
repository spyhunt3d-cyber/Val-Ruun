#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VItemData.h"
#include "VWeaponData.h"
#include "VGameConstants.h"
#include "VTypes.h"                       // FVItemEntry (Phase 68)
#include "VInventoryComponent.generated.h"

// Broadcast when the item stack count for any item changes.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemStackChanged, FName, ItemID, int32, NewCount);

// Broadcast when the gold amount changes.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGoldChanged, int32, NewAmount);

// Broadcast when a weapon is equipped or unequipped from a slot.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponEquipped, int32, Slot, UVWeaponData*, WeaponData);

// Broadcast when a weapon slot becomes available for the first time.
// SlotIndex: 1 = second weapon slot (unlocked at Level 5 per GDD § 5.2).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponSlotUnlocked, int32, SlotIndex);

/**
 * UVInventoryComponent
 *
 * An ActorComponent attached to the protagonist and all companions.
 * Manages item stacks, equipped weapons, gold, Unveiled Marks, and Favor.
 *
 * WHAT THIS MANAGES
 * ──────────────────
 * Item stacks:     TMap<FName, int32> — ItemID to count.
 *                  Consumables and materials use this; KeyItems have count 0 or 1.
 * Equipped weapons: TArray<TObjectPtr<UVWeaponData>> (up to 2 slots).
 *                  Slot 0 always active. Slot 1 unlocks at Level 5 (GDD § 5.2).
 * Gold (g):        Universal currency. Used for shops, inns, crafting fees.
 * UnveiledMarks:   Guild-exclusive currency. Earned from guild commissions only.
 * Favor:           Per-NPC reputation. TMap<FName, int32> (NPC ID → 0–100).
 *                  Not stored in the regular item economy — managed here for proximity.
 *
 * WEAPON SLOT RULES (GDD § 5.2)
 * ──────────────────────────────
 * Slot 0 is always available (Level 1+).
 * Slot 1 unlocks at Level 5 (SecondWeaponSlotLevel from VGameConstants.h).
 * EquipWeapon() checks the character's level before allowing slot 1 use.
 * The owning character's level must be passed to EquipWeapon() or checked
 * via the owning AVBaseCharacter's BaseStats.Level.
 *
 * KEY ITEM TRACKING
 * ──────────────────
 * Key Items (bItemType == EVItemType::KeyItem) are stored with count 1.
 * HasItem("KaelsEmber", 1) is the canonical True Ending eligibility check
 * used by VQuestManager::IsTrueEndingEligible().
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager serializes ItemStacks, EquippedWeapon slot names (FNames),
 * Gold, UnveiledMarks, and Favor into FVInventorySaveData.
 *
 * GDD reference:       §§ 5.2, 8.1 — Equipment slots, Economy
 * ARCHITECTURE.md ref: § 6 — VInventoryComponent
 */
UCLASS(ClassGroup = "Valdruun", meta = (BlueprintSpawnableComponent))
class VGAME_API UVInventoryComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVInventoryComponent();

    // ─────────────────────────────────────────────────────────────────────
    // ITEM STACKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Add a quantity of an item to the inventory.
     * Respects MaxStackSize from VItemData if a DataAsset is provided.
     * Key Items are silently capped at 1 (cannot stack).
     * Broadcasts OnItemStackChanged.
     *
     * @param ItemID  The item to add (must match a VItemData DataAsset's ItemID).
     * @param Count   How many to add (must be >= 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void AddItem(FName ItemID, int32 Count = 1);

    /**
     * Remove a quantity of an item from the inventory.
     * Returns false and does nothing if the player has fewer than Count of that item.
     * Removes the entry from the map when count reaches 0.
     * Broadcasts OnItemStackChanged on success.
     *
     * @param ItemID  The item to remove.
     * @param Count   How many to remove (must be >= 1).
     * @return        True if the removal succeeded.
     */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    bool RemoveItem(FName ItemID, int32 Count = 1);

    /**
     * Returns true if the player has at least Count of the given item.
     *
     * @param ItemID  The item to check.
     * @param Count   The minimum quantity required (default 1).
     */
    UFUNCTION(BlueprintPure, Category = "Inventory")
    bool HasItem(FName ItemID, int32 Count = 1) const;

    /**
     * Returns how many of the given item the player currently holds.
     * Returns 0 for items not in the inventory.
     *
     * @param ItemID  The item to count.
     */
    UFUNCTION(BlueprintPure, Category = "Inventory")
    int32 GetItemCount(FName ItemID) const;

    /**
     * Returns the full item stack map.
     * VInventoryWidget and VSaveManager call this to render or serialize all items.
     */
    UFUNCTION(BlueprintPure, Category = "Inventory")
    TMap<FName, int32> GetAllItems() const;

    /**
     * Returns all item stacks as a flat array of FVItemEntry structs.
     * Use this in Blueprint when you need to iterate or sort items —
     * TMap iteration order is hash-dependent and not deterministic across runs.
     *
     * For sort modes that require DataAsset data (type, name, value),
     * Blueprint resolves each entry's ItemID via UVDataRegistry.
     * For quantity sort, use GetItemsSortedByQuantity() instead.
     *
     * Phase 68 — Inventory Sort
     */
    UFUNCTION(BlueprintPure, Category = "Inventory")
    TArray<FVItemEntry> GetAllItemsAsArray() const;

    /**
     * Returns all item stacks sorted by quantity (stack count).
     * Pure C++ — no DataAsset lookup needed.
     * Use this for EVInventorySortMode::ByQuantityDescending in VInventoryWidget.
     *
     * @param bDescending  True = highest count first (default); False = lowest first.
     *
     * Phase 68 — Inventory Sort
     */
    UFUNCTION(BlueprintPure, Category = "Inventory")
    TArray<FVItemEntry> GetItemsSortedByQuantity(bool bDescending = true) const;


    // ─────────────────────────────────────────────────────────────────────
    // EQUIPPED WEAPONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Equip a weapon into the given slot (0 or 1).
     * Slot 1 is only available at Level >= SecondWeaponSlotLevel (5).
     * Replaces any currently equipped weapon in that slot.
     * Broadcasts OnWeaponEquipped.
     *
     * @param WeaponData     The weapon DataAsset to equip. Must not be null.
     * @param Slot           0 or 1. Slot 1 requires CharacterLevel >= 5.
     * @param CharacterLevel The owning character's current level (for slot 1 check).
     * @return               True if the weapon was equipped successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    bool EquipWeapon(UVWeaponData* WeaponData, int32 Slot, int32 CharacterLevel);

    /**
     * Unequip the weapon in the given slot.
     * No-op if the slot is already empty.
     * Broadcasts OnWeaponEquipped with null WeaponData to signal unequip.
     *
     * @param Slot  0 or 1.
     */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    void UnequipWeapon(int32 Slot);

    /**
     * Returns the weapon data in the given slot, or nullptr if empty.
     *
     * @param Slot  0 or 1.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment")
    UVWeaponData* GetEquippedWeapon(int32 Slot) const;

    /**
     * Returns true if a weapon is equipped in the given slot.
     *
     * @param Slot  0 or 1.
     */
    UFUNCTION(BlueprintPure, Category = "Equipment")
    bool HasWeaponEquipped(int32 Slot) const;


    // ─────────────────────────────────────────────────────────────────────
    // GOLD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Add gold to the player's wallet.
     * Broadcasts OnGoldChanged.
     *
     * @param Amount  Must be >= 1.
     */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    void AddGold(int32 Amount);

    /**
     * Spend gold from the player's wallet.
     * Returns false and does nothing if the player cannot afford it.
     * Broadcasts OnGoldChanged on success.
     *
     * @param Amount  The cost in gold. Must be >= 1.
     * @return        True if the player had enough gold and it was deducted.
     */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool SpendGold(int32 Amount);

    /**
     * Returns true if the player has at least Amount gold.
     *
     * @param Amount  The amount to check against.
     */
    UFUNCTION(BlueprintPure, Category = "Economy")
    bool HasGold(int32 Amount) const;

    /** Returns the player's current gold total. */
    UFUNCTION(BlueprintPure, Category = "Economy")
    int32 GetGold() const;


    // ─────────────────────────────────────────────────────────────────────
    // UNVEILED MARKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Add Unveiled Marks. Called by VGuildPost when a commission is completed.
     * Broadcasts OnGoldChanged is NOT used — Unveiled Marks don't share a delegate.
     *
     * @param Amount  Must be >= 1.
     */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    void AddUnveiledMarks(int32 Amount);

    /**
     * Spend Unveiled Marks (Black Market purchase or guild upgrade).
     * Returns false if insufficient.
     *
     * @param Amount  The cost in Unveiled Marks.
     * @return        True if the marks were deducted.
     */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool SpendUnveiledMarks(int32 Amount);

    /** Returns the player's current Unveiled Marks total. */
    UFUNCTION(BlueprintPure, Category = "Economy")
    int32 GetUnveiledMarks() const;


    // ─────────────────────────────────────────────────────────────────────
    // FAVOR (per-NPC reputation)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Modify an NPC's favor value by the given delta.
     * Clamped to [0, 100]. No delegate — favor is a quiet background value.
     *
     * @param NPCID   The NPC identifier (FName, typically NPC's display name).
     * @param Delta   Signed change. Positive = more favor, negative = less.
     */
    UFUNCTION(BlueprintCallable, Category = "Economy")
    void ModifyFavor(FName NPCID, int32 Delta);

    /**
     * Returns the current favor value with the given NPC (0–100).
     * Returns 0 for NPCs with no recorded favor.
     *
     * @param NPCID  The NPC to query.
     */
    UFUNCTION(BlueprintPure, Category = "Economy")
    int32 GetFavor(FName NPCID) const;

    /**
     * Returns the full favor map for save serialization.
     * Called by VSaveManager::CollectSaveData() — not intended for gameplay logic.
     * FavorValues is stored privately to prevent accidental direct mutation;
     * this getter exposes a const copy for the save system only.
     *
     * Phase 95 — VSaveManager completeness audit.
     */
    UFUNCTION(BlueprintPure, Category = "Economy")
    TMap<FName, int32> GetAllFavorValues() const { return FavorValues; }


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore the full inventory state from a save file.
     * Called by VSaveManager when loading a game.
     *
     * @param SavedItems          TMap of ItemID -> count.
     * @param SavedGold           Gold at save time.
     * @param SavedUnveiledMarks  Unveiled Marks at save time.
     * @param SavedFavor          TMap of NPCID -> favor value.
     */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void RestoreFromSaveData(const TMap<FName, int32>& SavedItems,
                             int32 SavedGold,
                             int32 SavedUnveiledMarks,
                             const TMap<FName, int32>& SavedFavor);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Broadcast when any item stack changes. VInventoryWidget listens to refresh. */
    UPROPERTY(BlueprintAssignable, Category = "Inventory")
    FOnItemStackChanged OnItemStackChanged;

    /** Broadcast when gold changes. HUD wallet display listens to this. */
    UPROPERTY(BlueprintAssignable, Category = "Inventory")
    FOnGoldChanged OnGoldChanged;

    /** Broadcast when a weapon slot changes. VBaseCharacter updates stat bonuses. */
    UPROPERTY(BlueprintAssignable, Category = "Equipment")
    FOnWeaponEquipped OnWeaponEquipped;

    /**
     * Broadcast once when a new weapon slot first becomes available.
     * Fires from AVBaseCharacter::ApplyLandmarkBonus(5) when the character reaches Level 5.
     * Blueprint inventory screen listens to show the newly-unlocked slot UI.
     */
    UPROPERTY(BlueprintAssignable, Category = "Equipment")
    FOnWeaponSlotUnlocked OnWeaponSlotUnlocked;


private:

    /**
     * All non-weapon items the player carries.
     * Key = ItemID (FName from UVItemData). Value = stack count.
     */
    UPROPERTY()
    TMap<FName, int32> ItemStacks;

    /**
     * Equipped weapons. Index 0 = primary, Index 1 = secondary (Lv5+ only).
     * Sized to MaxWeaponSlots (2). Slot may be null if empty.
     */
    UPROPERTY()
    TArray<TObjectPtr<UVWeaponData>> EquippedWeapons;

    /** Player's current gold total. */
    UPROPERTY()
    int32 Gold = 0;

    /** Player's Unveiled Marks (guild-exclusive currency). */
    UPROPERTY()
    int32 UnveiledMarks = 0;

    /**
     * Per-NPC favor values (0–100).
     * NPC ID → favor integer. Tracked here because favor is transactional
     * and needs to be serialized alongside inventory in save data.
     */
    UPROPERTY()
    TMap<FName, int32> FavorValues;
};
