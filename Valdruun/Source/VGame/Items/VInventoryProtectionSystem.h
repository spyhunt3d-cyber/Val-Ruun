#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Items/VItemData.h"
#include "Items/VStackLimitData.h"
#include "VInventoryProtectionSystem.generated.h"

/**
 * UVInventoryProtectionSystem
 *
 * GameInstanceSubsystem that enforces two inventory invariants:
 *
 * 1. KEY ITEM PROTECTION — a hardcoded set of critical item IDs that can never be
 *    removed from the inventory. Attempts to call RemoveItem() on a protected ID
 *    are silently blocked (a Warning is logged). This prevents softlocks where
 *    the player accidentally sells Kael's Ember or the Resonance Key.
 *
 * 2. STACK LIMITS — per-EVItemType caps (from UVStackLimitData DataAssets) that
 *    constrain how many of an item type may occupy a single slot. VInventoryComponent
 *    calls GetAddableCount() before writing to its ItemStacks map.
 *
 * Phase 84. No tick. No save state — protection rules are static per build.
 *
 * Blueprint setup: Create BP_VInventoryProtectionSystem (child of this class).
 * Populate StackLimitsByType TMap in class defaults with one UVStackLimitData
 * asset per EVItemType value. The system falls back to VGameConstants defaults
 * when an entry is missing.
 */
UCLASS()
class VGAME_API UVInventoryProtectionSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /** Logs all registered StackLimitsByType entries at Verbose for diagnostics. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // KEY ITEM PROTECTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if ItemID is a critical key item that must never be removed.
     *
     * The set is hardcoded in C++ (not a DataAsset) because these items are
     * narrative-critical — they cannot be tuned by a designer at runtime.
     *
     * Protected IDs (Phase 84):
     *   item_kaels_ember, item_resonance_key, item_elder_seal,
     *   item_noxvael_dossier, item_null_sigil_fragment,
     *   item_tidestone_amulet (blessed variant only: item_tidestone_blessed)
     *
     * @param ItemID  The FName item ID to check.
     * @return        True if this item is protected from removal.
     */
    UFUNCTION(BlueprintPure, Category = "Inventory|Protection")
    bool IsKeyItemProtected(FName ItemID) const;

    /**
     * Convenience wrapper: returns true if RemoveItem would be allowed for ItemID.
     * Checks IsKeyItemProtected internally. Call this from VInventoryComponent
     * before executing a remove.
     *
     * @param ItemID  The item ID the caller wants to remove.
     * @return        True if removal is safe.
     */
    UFUNCTION(BlueprintPure, Category = "Inventory|Protection")
    bool CanRemoveItem(FName ItemID) const;


    // ─────────────────────────────────────────────────────────────────────
    // STACK LIMITS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Designer-assigned stack limit DataAssets, one per EVItemType.
     * Assign in BP_VInventoryProtectionSystem class defaults.
     * Missing entries fall back to VGameConstants defaults.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stack Limits")
    TMap<EVItemType, TObjectPtr<UVStackLimitData>> StackLimitsByType;

    /**
     * Returns the maximum stack size for a given item type.
     * Reads from StackLimitsByType if an entry exists; falls back to
     * VGameConstants (StackLimitConsumable, StackLimitKeyItem, etc.) otherwise.
     *
     * @param ItemType  The EVItemType of the item being added.
     * @return          The maximum number allowed per slot.
     */
    UFUNCTION(BlueprintPure, Category = "Inventory|Stack Limits")
    int32 GetMaxStackSize(EVItemType ItemType) const;

    /**
     * Returns how many more units of ItemID may be added to an existing slot
     * currently holding CurrentCount, given the item's type.
     *
     * If ItemData is null (unknown item), returns the requested Count unchanged
     * so the add proceeds without interference (graceful no-op for modded items).
     *
     * @param ItemData      The DataAsset for the item being added. May be null.
     * @param CurrentCount  How many of this item the player already holds.
     * @param RequestedCount  How many the caller wants to add.
     * @return              The actual number that may be added (0 = slot is full).
     */
    UFUNCTION(BlueprintPure, Category = "Inventory|Stack Limits")
    int32 GetAddableCount(const UVItemData* ItemData, int32 CurrentCount, int32 RequestedCount) const;


private:

    /**
     * Returns the static set of protected key item IDs.
     * Lazily initialized on first call; thread-safe since C++11.
     */
    static const TSet<FName>& GetProtectedItemIDs();

    /**
     * Returns the VGameConstants fallback stack limit for a given item type.
     * Called when StackLimitsByType has no entry for the type.
     *
     * @param ItemType  The EVItemType to look up.
     * @return          A sensible default cap (99 for consumables, 1 for key items/equipment).
     */
    static int32 GetConstantsFallback(EVItemType ItemType);
};
