#include "Economy/VShopBuybackSystem.h"
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// SALE RECORDING
// ─────────────────────────────────────────────────────────────────────────────

void UVShopBuybackSystem::RecordSale(FName ShopID, FName ItemID,
                                      int32 Quantity, int32 GoldReceived,
                                      bool bIsWeapon)
{
    if (ShopID.IsNone() || ItemID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VShopBuybackSystem] RecordSale called with None ShopID or ItemID. Ignoring."));
        return;
    }

    if (Quantity < 1 || GoldReceived < 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VShopBuybackSystem] RecordSale: invalid Quantity=%d or GoldReceived=%d. Ignoring."),
            Quantity, GoldReceived);
        return;
    }

    FVBuybackEntry NewEntry;
    NewEntry.ItemID        = ItemID;
    NewEntry.Quantity      = Quantity;
    NewEntry.GoldReceived  = GoldReceived;
    NewEntry.bIsWeapon     = bIsWeapon;

    // Get (or create) this shop's buyback list.
    TArray<FVBuybackEntry>& List = ShopBuybackLists.FindOrAdd(ShopID);

    // FIFO_CAP_PATTERN: insert at front (newest first), drop oldest if over cap.
    List.Insert(NewEntry, 0);

    if (List.Num() > ValdruunConstants::BuybackListMaxSize)
    {
        List.RemoveAt(List.Num() - 1);
    }

    UE_LOG(LogTemp, Log,
        TEXT("[VShopBuybackSystem] Recorded sale: Shop='%s' Item='%s' Qty=%d Gold=%d (list now %d entries)."),
        *ShopID.ToString(), *ItemID.ToString(), Quantity, GoldReceived, List.Num());
}

// ─────────────────────────────────────────────────────────────────────────────
// BUYBACK QUERIES
// ─────────────────────────────────────────────────────────────────────────────

TArray<FVBuybackEntry> UVShopBuybackSystem::GetBuybackList(FName ShopID) const
{
    if (const TArray<FVBuybackEntry>* Found = ShopBuybackLists.Find(ShopID))
    {
        return *Found;
    }
    return TArray<FVBuybackEntry>();
}

int32 UVShopBuybackSystem::GetBuybackCount(FName ShopID) const
{
    if (const TArray<FVBuybackEntry>* Found = ShopBuybackLists.Find(ShopID))
    {
        return Found->Num();
    }
    return 0;
}

bool UVShopBuybackSystem::HasBuybackEntries(FName ShopID) const
{
    return GetBuybackCount(ShopID) > 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// BUYBACK REPURCHASE
// ─────────────────────────────────────────────────────────────────────────────

FVBuybackEntry UVShopBuybackSystem::ConsumeBuybackEntry(FName ShopID, int32 EntryIndex)
{
    TArray<FVBuybackEntry>* List = ShopBuybackLists.Find(ShopID);
    if (!List)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VShopBuybackSystem] ConsumeBuybackEntry: No buyback list for ShopID='%s'."),
            *ShopID.ToString());
        return FVBuybackEntry();
    }

    if (!List->IsValidIndex(EntryIndex))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[VShopBuybackSystem] ConsumeBuybackEntry: Index %d out of range (list size %d) for Shop='%s'."),
            EntryIndex, List->Num(), *ShopID.ToString());
        return FVBuybackEntry();
    }

    // Copy the entry, then remove it from the list.
    const FVBuybackEntry Removed = (*List)[EntryIndex];
    List->RemoveAt(EntryIndex);

    UE_LOG(LogTemp, Log,
        TEXT("[VShopBuybackSystem] Consumed buyback: Shop='%s' Item='%s' (list now %d entries)."),
        *ShopID.ToString(), *Removed.ItemID.ToString(), List->Num());

    return Removed;
}

void UVShopBuybackSystem::ClearBuybackList(FName ShopID)
{
    ShopBuybackLists.Remove(ShopID);
    UE_LOG(LogTemp, Log,
        TEXT("[VShopBuybackSystem] Cleared buyback list for Shop='%s'."), *ShopID.ToString());
}

// ─────────────────────────────────────────────────────────────────────────────
// SAVE / LOAD
// ─────────────────────────────────────────────────────────────────────────────

void UVShopBuybackSystem::SaveToSaveData(TMap<FName, TArray<FVBuybackEntry>>& OutData) const
{
    OutData = ShopBuybackLists;
}

void UVShopBuybackSystem::RestoreFromSaveData(const TMap<FName, TArray<FVBuybackEntry>>& InData)
{
    ShopBuybackLists = InData;
    UE_LOG(LogTemp, Log,
        TEXT("[VShopBuybackSystem] Restored buyback data: %d shops loaded."), ShopBuybackLists.Num());
}
