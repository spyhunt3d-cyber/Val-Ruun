#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VShopBuybackSystem.generated.h"

/**
 * FVBuybackEntry
 *
 * A single item-sale record stored in the per-shop buyback list.
 * Serialized to FVProtagonistSaveData::BuybackData via TMap<FName, TArray<FVBuybackEntry>>.
 *
 * ShopID is NOT stored here — it is the key in the outer TMap.
 */
USTRUCT(BlueprintType)
struct VGAME_API FVBuybackEntry
{
    GENERATED_BODY()

    /** The item ID that was sold (matches VItemIDs / VWeaponAssetIDs namespace). */
    UPROPERTY(BlueprintReadOnly, Category = "Buyback")
    FName ItemID = NAME_None;

    /**
     * How many of this item were sold in the transaction.
     * Always >= 1. Stack sells store the full sold quantity here.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buyback")
    int32 Quantity = 1;

    /**
     * Gold the player was paid for this sale (sell price at time of transaction).
     * Used as the buyback price — the shop charges this amount to repurchase.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buyback")
    int32 GoldReceived = 0;

    /** True if the sold item was a weapon (UVWeaponData), false for UVItemData. */
    UPROPERTY(BlueprintReadOnly, Category = "Buyback")
    bool bIsWeapon = false;

    /**
     * FArchive serialization for FMemoryWriter / FMemoryReader.
     * Required because GENERATED_BODY() USTRUCTs do not auto-generate
     * FArchive operator<< — only NetSerialize does that.
     */
    friend FArchive& operator<<(FArchive& Ar, FVBuybackEntry& Entry)
    {
        Ar << Entry.ItemID;
        Ar << Entry.Quantity;
        Ar << Entry.GoldReceived;
        Ar << Entry.bIsWeapon;
        return Ar;
    }
};

/**
 * UVShopBuybackSystem
 *
 * GameInstanceSubsystem managing the per-shop buyback list.
 *
 * Each shop (identified by ShopID FName) maintains a FIFO list of recently
 * sold items. When the player sells an item, RecordSale() pushes a FVBuybackEntry
 * to the front of the list for that shop. If the list exceeds BuybackListMaxSize (10),
 * the oldest entry is dropped (RemoveAt on last element).
 *
 * Blueprint reads GetBuybackList(ShopID) to populate the shop's Buyback tab.
 * When the player repurchases, Blueprint calls ConsumeBuybackEntry() which
 * removes the entry and re-adds the item to the player's inventory.
 *
 * Phase 84. No tick. Save state via TMap<FName, TArray<FVBuybackEntry>> in
 * FVProtagonistSaveData::BuybackData — VSaveManager calls SaveToSaveData /
 * RestoreFromSaveData.
 *
 * IMPORTANT: ShopID should be the NPC's ShopID field on UVShopkeeperComponent,
 * not the zone or level name. This ensures the list is shop-specific even if
 * multiple shops exist in the same zone.
 */
UCLASS()
class VGAME_API UVShopBuybackSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SALE RECORDING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Record a sale transaction and push it to the front of ShopID's buyback list.
     * If the list reaches BuybackListMaxSize, the oldest (last) entry is dropped.
     *
     * Call this from VShopWidget when the player confirms a sell transaction.
     * Do NOT call it for TradeWidget barters — those are not buyback-eligible.
     *
     * @param ShopID        The unique ID of the shop where the sale occurred.
     * @param ItemID        The item or weapon ID that was sold.
     * @param Quantity      How many were sold (>= 1).
     * @param GoldReceived  The exact gold amount the player received.
     * @param bIsWeapon     True if the sold item is a UVWeaponData asset.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop|Buyback")
    void RecordSale(FName ShopID, FName ItemID, int32 Quantity,
                    int32 GoldReceived, bool bIsWeapon);

    // ─────────────────────────────────────────────────────────────────────
    // BUYBACK QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the buyback list for a given shop, newest entry first.
     * Returns an empty array if no sales have been recorded for ShopID.
     *
     * @param ShopID  The shop whose buyback list to retrieve.
     */
    UFUNCTION(BlueprintPure, Category = "Shop|Buyback")
    TArray<FVBuybackEntry> GetBuybackList(FName ShopID) const;

    /**
     * Returns how many buyback entries exist for a given shop.
     * Blueprint uses this to show/hide the "Buyback" tab.
     *
     * @param ShopID  The shop to query.
     */
    UFUNCTION(BlueprintPure, Category = "Shop|Buyback")
    int32 GetBuybackCount(FName ShopID) const;

    /**
     * Returns true if any buyback entries exist for ShopID.
     * Convenience wrapper around GetBuybackCount > 0.
     *
     * @param ShopID  The shop to check.
     */
    UFUNCTION(BlueprintPure, Category = "Shop|Buyback")
    bool HasBuybackEntries(FName ShopID) const;

    // ─────────────────────────────────────────────────────────────────────
    // BUYBACK REPURCHASE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Remove a buyback entry at the given index from ShopID's list.
     * Does NOT transfer items to the player inventory or deduct gold —
     * Blueprint handles those transactions after calling this method.
     *
     * Returns the removed entry so Blueprint can execute the repurchase.
     * Returns an invalid (default) FVBuybackEntry if the index is out of range.
     *
     * IMPORTANT: Blueprint must check CanAfford(Entry.GoldReceived) before
     * calling ConsumeBuybackEntry. This method does not validate gold.
     *
     * @param ShopID       The shop whose buyback list to modify.
     * @param EntryIndex   Index into the list (0 = most recent sale).
     * @return             The removed entry; check ItemID != NAME_None for validity.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop|Buyback")
    FVBuybackEntry ConsumeBuybackEntry(FName ShopID, int32 EntryIndex);

    /**
     * Remove ALL buyback entries for a given shop.
     * Call when a shop NPC leaves the zone permanently (Fettlewick departure).
     *
     * @param ShopID  The shop whose list to clear.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop|Buyback")
    void ClearBuybackList(FName ShopID);

    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Serialize all buyback lists into the save data map.
     * VSaveManager calls this before writing to disk.
     *
     * @param OutData  Reference to FVProtagonistSaveData::BuybackData.
     */
    // Called by VSaveManager — not Blueprint-callable (TMap<K,TArray<V>> can't be a UFUNCTION param).
    void SaveToSaveData(TMap<FName, TArray<FVBuybackEntry>>& OutData) const;

    /**
     * Restore all buyback lists from a loaded save.
     * VSaveManager calls this after loading from disk.
     * Clears any existing runtime state before restoring.
     *
     * @param InData  The saved buyback map from FVProtagonistSaveData.
     */
    // Called by VSaveManager — not Blueprint-callable (TMap<K,TArray<V>> can't be a UFUNCTION param).
    void RestoreFromSaveData(const TMap<FName, TArray<FVBuybackEntry>>& InData);


private:

    /**
     * All per-shop buyback lists. Key = ShopID.
     * Newest entry is always at index 0 (most recent sale shown first in UI).
     * Max BuybackListMaxSize (10) entries per shop; oldest are auto-dropped on overflow.
     */
    // Plain struct array — no UPROPERTY needed (structs are not GC'd).
    TMap<FName, TArray<FVBuybackEntry>> ShopBuybackLists;
};
