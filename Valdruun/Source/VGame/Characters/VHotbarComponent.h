#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

// FVHotbarSaveData lives in VValdruunSaveGame.h alongside the other save structs.
#include "Save/VValdruunSaveGame.h"

#include "VHotbarComponent.generated.h"


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATES
// File-scope DECLARE macros are required by UE5 reflection.
// Never nest these inside a class body.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Fired whenever a hotbar slot changes (assigned or cleared).
 * SlotIndex: 0–3 (matches ValdruunConstants::HotbarSlotCount).
 * ItemID: NAME_None when the slot was cleared.
 * VHotbarWidget binds to this to refresh individual slot icons.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnHotbarSlotChanged,
    int32, SlotIndex,
    FName, ItemID
);

/**
 * Fired after UseItemInSlot() successfully removes one item from inventory.
 * Blueprint listens to this to apply the item's effect (healing, status clear, etc.).
 * C++ handles the inventory deduction; Blueprint handles the outcome.
 *
 * SlotIndex:      Which hotbar slot was activated.
 * ItemID:         The item that was consumed.
 * RemainingCount: How many the player still holds after use (0 = ran out, slot NOT auto-cleared).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FOnHotbarItemUsed,
    int32, SlotIndex,
    FName, ItemID,
    int32, RemainingCount
);


// ─────────────────────────────────────────────────────────────────────────────
// UVHotbarComponent
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVHotbarComponent
 *
 * Manages 4 quick-use hotbar slots for the protagonist.
 * Each slot holds an FName item identifier — the actual stack quantity lives
 * in the protagonist's VInventoryComponent.
 *
 * WHY A SEPARATE COMPONENT
 * ─────────────────────────
 * The hotbar is an overworld convenience layer, not a combat mechanic. Keeping it
 * as a separate ActorComponent means the combat system never needs to know about it,
 * and it can be added/removed per-character without touching AVBaseCharacter.
 *
 * ATTACH TO
 * ──────────
 * AVProtagonist only. Companions use items through the battle manager's item queue,
 * not through a personal hotbar.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager calls SaveToSaveData() before writing and LoadFromSaveData() after
 * loading. Both methods handle the array-length normalization for forwards/backwards
 * save compatibility (old saves with fewer slots are padded with NAME_None).
 *
 * ITEM EFFECTS
 * ─────────────
 * UseItemInSlot() deducts the item from inventory and fires OnHotbarItemUsed.
 * It does NOT apply the item's gameplay effect — that is Blueprint's job.
 * Blueprint listens to OnHotbarItemUsed and calls the appropriate subsystem
 * (VStatusEffectManager, character stats, etc.) to apply healing / status clears.
 *
 * GDD reference: § 5.2 — Inventory & Quick Use
 */
UCLASS(ClassGroup = (VGame), meta = (BlueprintSpawnableComponent))
class VGAME_API UVHotbarComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVHotbarComponent();


    // ── Lifecycle ─────────────────────────────────────────────────────────────

    /**
     * Caches the owning protagonist's VInventoryComponent reference for
     * fast item-count and remove operations during gameplay.
     */
    virtual void BeginPlay() override;


    // ── Slot API ──────────────────────────────────────────────────────────────

    /**
     * Assign a consumable item to a hotbar slot.
     *
     * Rules:
     *   - SlotIndex must be 0–3 (HotbarSlotCount - 1).
     *   - ItemID must be present in the protagonist's VInventoryComponent.
     *   - Passing NAME_None as ItemID is equivalent to calling ClearSlot().
     *
     * Fires OnHotbarSlotChanged(SlotIndex, ItemID) on success.
     *
     * @param SlotIndex  0–3.
     * @param ItemID     FName of the item to assign, or NAME_None to clear.
     * @return           True if the assignment succeeded.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    bool AssignItemToSlot(int32 SlotIndex, FName ItemID);

    /**
     * Attempt to consume one unit of the item in the given slot.
     *
     * This function:
     *   1. Checks the slot is not empty.
     *   2. Calls VInventoryComponent::RemoveItem(ItemID, 1).
     *   3. Fires OnHotbarItemUsed(SlotIndex, ItemID, RemainingCount).
     *
     * If the item count reaches 0, the slot assignment is kept — the player must
     * manually clear or reassign it as a reminder to restock.
     *
     * NOTE: The slot is NOT auto-cleared when count reaches 0. This is an
     * intentional UX decision — an empty-but-assigned slot is a visible "restock me"
     * cue for the player. VHotbarWidget should grey out the slot icon at count 0.
     *
     * @param SlotIndex  0–3.
     * @return           True if one item was successfully consumed; false if the
     *                   slot is empty, SlotIndex is out of range, or the item is
     *                   no longer in inventory.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    bool UseItemInSlot(int32 SlotIndex);

    /**
     * Clear the given slot without consuming an item.
     * Fires OnHotbarSlotChanged(SlotIndex, NAME_None).
     * No-op (no broadcast) if the slot is already empty.
     *
     * @param SlotIndex  0–3.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar")
    void ClearSlot(int32 SlotIndex);

    /**
     * Returns the ItemID assigned to this slot.
     * Returns NAME_None if the slot is empty or SlotIndex is out of range.
     *
     * @param SlotIndex  0–3.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar")
    FName GetSlotItem(int32 SlotIndex) const;

    /**
     * Returns true if the given slot has no item assigned.
     *
     * @param SlotIndex  0–3.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar")
    bool IsSlotEmpty(int32 SlotIndex) const;

    /**
     * Returns how many of the slot's assigned item the player currently holds.
     * Returns 0 if the slot is empty or SlotIndex is out of range.
     * VHotbarWidget calls this to display the count badge and grey out empty slots.
     *
     * @param SlotIndex  0–3.
     */
    UFUNCTION(BlueprintPure, Category = "Hotbar")
    int32 GetSlotItemCount(int32 SlotIndex) const;


    // ── Persistence ───────────────────────────────────────────────────────────

    /**
     * Write the current hotbar state to a save struct.
     * Called by VSaveManager::CollectSaveData() before writing a save file.
     * Produces exactly HotbarSlotCount entries in OutData.SlotItemIDs.
     *
     * @param OutData  The save struct to populate.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar|Save")
    void SaveToSaveData(FVHotbarSaveData& OutData) const;

    /**
     * Restore the hotbar state from a loaded save struct.
     * Called by VSaveManager::ApplySaveData() after loading a save file.
     *
     * Handles old-save forwards-compatibility:
     *   - Fewer than HotbarSlotCount entries → pads with NAME_None.
     *   - More entries (impossible under normal use, but guarded) → truncates.
     *
     * @param InData  The save struct to read from.
     */
    UFUNCTION(BlueprintCallable, Category = "Hotbar|Save")
    void LoadFromSaveData(const FVHotbarSaveData& InData);


    // ── Delegates ─────────────────────────────────────────────────────────────

    /**
     * Broadcast when a slot is assigned or cleared.
     * VHotbarWidget binds here to refresh the affected slot icon immediately.
     */
    UPROPERTY(BlueprintAssignable, Category = "Hotbar|Events")
    FOnHotbarSlotChanged OnHotbarSlotChanged;

    /**
     * Broadcast when an item is successfully consumed via UseItemInSlot().
     * Blueprint binds here to apply the item's gameplay effect.
     */
    UPROPERTY(BlueprintAssignable, Category = "Hotbar|Events")
    FOnHotbarItemUsed OnHotbarItemUsed;


private:

    /**
     * The four slot assignments.
     * Always exactly HotbarSlotCount entries — initialized to NAME_None in
     * the constructor. NAME_None = empty slot (nothing assigned).
     */
    UPROPERTY()
    TArray<FName> HotbarSlots;

    /**
     * Weak pointer to the protagonist's VInventoryComponent.
     * Cached in BeginPlay() for fast access during UseItemInSlot().
     * TWeakObjectPtr because the pawn can be GC'd on level transition.
     */
    UPROPERTY()
    TWeakObjectPtr<class UVInventoryComponent> CachedInventory;

    /**
     * Validates SlotIndex is in [0, HotbarSlotCount).
     * Logs a Warning and returns false when out of range.
     * Called at the top of every public slot method.
     *
     * @param SlotIndex  The index to validate.
     * @return           True if valid; false if out of range.
     */
    bool IsValidSlotIndex(int32 SlotIndex) const;
};
