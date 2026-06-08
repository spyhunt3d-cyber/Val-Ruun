#include "VShopkeeperComponent.h"

// The component lives on an NPC  -  we read HomeCity from the NPC's data asset.
#include "NPC/VNPCCharacter.h"
#include "NPC/VNPCData.h"

// City standing  -  drives price multipliers.
#include "Quests/VCityStanding.h"

// Unveiled Rank Manager  -  gates Black Market stock on BlackMark rank (Phase 87).
#include "Quests/VUnveiledRankManager.h"   // pulls in EVUnveiledRank via VUnveiledRankDisplayData.h

// Player inventory  -  where gold and items are stored.
#include "Items/VInventoryComponent.h"

// Economy constants  -  shop discounts, premium multipliers.
#include "VGameConstants.h"

// Data registry — gold value lookup for items, weapons, and armor (Phase 110).
#include "Data/VDataRegistry.h"
#include "Items/VItemData.h"
#include "Items/VWeaponData.h"
#include "Items/VArmorData.h"

// UE5 helpers.
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVShopkeeperComponent::UVShopkeeperComponent()
{
    // Shops don't need per-frame ticking  -  all event-driven.
    PrimaryComponentTick.bCanEverTick = false;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVShopkeeperComponent::BeginPlay()
{
    Super::BeginPlay();

    // Cache VCityStanding so price queries don't call GetSubsystem every time.
    UGameInstance* GI = GetOwner() ? GetOwner()->GetGameInstance() : nullptr;
    CachedCityStanding = GI ? GI->GetSubsystem<UVCityStanding>() : nullptr;

    if (!CachedCityStanding)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopkeeperComponent::BeginPlay  -  owner '%s' cannot find VCityStanding. "
                 "Shop prices will default to base value (no standing discount/premium)."),
            *GetOwner()->GetName());
    }

    // Cache VUnveiledRankManager for Black Market stock gating (Phase 87).
    // A null result is safe — GetFilteredInventory guards against it.
    CachedRankManager = GI ? GI->GetSubsystem<UVUnveiledRankManager>() : nullptr;

    // Copy ShopCity from the owner NPC's data asset if not explicitly overridden.
    // An explicitly set ShopCity (in the editor) takes precedence.
    if (ShopCity.IsNone())
    {
        AVNPCCharacter* OwnerNPC = Cast<AVNPCCharacter>(GetOwner());
        if (OwnerNPC && OwnerNPC->NPCDataAsset)
        {
            ShopCity = OwnerNPC->NPCDataAsset->HomeCity;
        }
    }

    if (ShopCity.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopkeeperComponent::BeginPlay  -  shopkeeper on '%s' has no ShopCity. "
                 "Standing-based price modifiers will not apply. "
                 "Assign HomeCity on the NPC data asset or override ShopCity in the editor."),
            *GetOwner()->GetName());
    }
}


// =============================================================================
// TRANSACTIONS
// =============================================================================

bool UVShopkeeperComponent::SellToPlayer(FName ItemID, int32 Quantity,
                                          UVInventoryComponent* PlayerInv)
{
    // Validate inputs.
    if (!PlayerInv)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopkeeperComponent::SellToPlayer  -  PlayerInv is null. "
                 "Cannot complete transaction for '%s'."), *ItemID.ToString());
        return false;
    }

    if (ItemID.IsNone() || Quantity <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopkeeperComponent::SellToPlayer  -  invalid ItemID or Quantity (%d)."),
            Quantity);
        return false;
    }

    // Check shop is open.
    if (!bShopOpen)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVShopkeeperComponent::SellToPlayer  -  shop is closed (Night). "
                 "Cannot purchase '%s'."), *ItemID.ToString());
        return false;
    }

    // Check the item is in the filtered inventory.
    const TArray<FName> Available = GetFilteredInventory(ShopCity);
    if (!Available.Contains(ItemID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopkeeperComponent::SellToPlayer  -  item '%s' not in filtered inventory "
                 "for standing level in city '%s'."),
            *ItemID.ToString(), *ShopCity.ToString());
        return false;
    }

    // Resolve gold value from DataRegistry — tries item, weapon, and armor registries in
    // that order so shopkeepers can stock any of the three asset types.
    const int32 BaseValue = ResolveGoldValue(ItemID);

    const int32 Price = CalculateSellPrice(ItemID, BaseValue) * Quantity;

    // -1 price = player is Exiled  -  no access.
    if (Price < 0)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVShopkeeperComponent::SellToPlayer  -  player is Exiled from city '%s'. "
                 "No shop access."), *ShopCity.ToString());
        return false;
    }

    // Check player has enough gold.
    if (!PlayerInv->HasGold(Price))
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVShopkeeperComponent::SellToPlayer  -  player cannot afford '%s' "
                 "(needs %d gold, has %d)."),
            *ItemID.ToString(), Price, PlayerInv->GetGold());
        return false;
    }

    // Execute the transaction.
    const bool bSpent = PlayerInv->SpendGold(Price);
    if (!bSpent)
    {
        // Shouldn't happen  -  HasGold just passed  -  but guard defensively.
        UE_LOG(LogTemp, Error,
            TEXT("UVShopkeeperComponent::SellToPlayer  -  SpendGold failed for '%s' "
                 "even though HasGold returned true. This is a VInventoryComponent bug."),
            *ItemID.ToString());
        return false;
    }

    PlayerInv->AddItem(ItemID, Quantity);

    UE_LOG(LogTemp, Log,
        TEXT("UVShopkeeperComponent::SellToPlayer  -  sold %dx '%s' for %d gold."),
        Quantity, *ItemID.ToString(), Price);

    // Notify listeners (shop widget refreshes, achievement checks, etc.).
    OnItemSold.Broadcast(ItemID, Quantity);
    return true;
}

bool UVShopkeeperComponent::BuyFromPlayer(FName ItemID, int32 Quantity,
                                           UVInventoryComponent* PlayerInv)
{
    // Validate inputs.
    if (!PlayerInv)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopkeeperComponent::BuyFromPlayer  -  PlayerInv is null."));
        return false;
    }

    if (ItemID.IsNone() || Quantity <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopkeeperComponent::BuyFromPlayer  -  invalid ItemID or Quantity."));
        return false;
    }

    // Check player actually has the item.
    if (!PlayerInv->HasItem(ItemID, Quantity))
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVShopkeeperComponent::BuyFromPlayer  -  player doesn't have %dx '%s'."),
            Quantity, *ItemID.ToString());
        return false;
    }

    // Resolve gold value via DataRegistry (item, weapon, or armor — whichever matches).
    const int32 BaseValue = ResolveGoldValue(ItemID);

    const int32 GoldReceived = CalculateBuyBackPrice(BaseValue) * Quantity;

    // Remove the item and add gold.
    const bool bRemoved = PlayerInv->RemoveItem(ItemID, Quantity);
    if (!bRemoved)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVShopkeeperComponent::BuyFromPlayer  -  RemoveItem failed for '%s' "
                 "even though HasItem returned true. VInventoryComponent bug."),
            *ItemID.ToString());
        return false;
    }

    PlayerInv->AddGold(GoldReceived);

    UE_LOG(LogTemp, Log,
        TEXT("UVShopkeeperComponent::BuyFromPlayer  -  bought back %dx '%s' for %d gold."),
        Quantity, *ItemID.ToString(), GoldReceived);

    OnItemBoughtBack.Broadcast(ItemID, Quantity, GoldReceived);
    return true;
}


// =============================================================================
// PRICE QUERIES
// =============================================================================

int32 UVShopkeeperComponent::CalculateSellPrice(FName ItemID, int32 BaseValue) const
{
    if (!CachedCityStanding || ShopCity.IsNone())
    {
        // No standing data  -  return base price unmodified.
        return BaseValue;
    }

    const float Multiplier = CachedCityStanding->GetShopPriceMultiplier(ShopCity);

    // GetShopPriceMultiplier returns -1.0 for Exiled players  -  propagate sentinel.
    if (Multiplier < 0.0f)
    {
        return -1;
    }

    // Round to nearest integer  -  gold is always whole numbers.
    return FMath::RoundToInt(static_cast<float>(BaseValue) * Multiplier);
}

int32 UVShopkeeperComponent::CalculateBuyBackPrice(int32 BaseValue) const
{
    // 50% of base value  -  standing does NOT affect buyback (GDD § 8.2).
    return FMath::RoundToInt(static_cast<float>(BaseValue) * 0.50f);
}

int32 UVShopkeeperComponent::ResolveGoldValue(FName ItemID) const
{
    // Try VItemData (consumables, key items, materials) first — the most common stock.
    // Then VWeaponData, then VArmorData. Returns 0 for unregistered IDs (graceful fallback).
    UVDataRegistry* Registry = UVDataRegistry::Get(this);
    if (!Registry)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopkeeperComponent [%s]: ResolveGoldValue  -  DataRegistry unavailable. "
                 "Returning 0 for '%s'. Check BP_DataRegistry is configured."),
            *GetOwner()->GetName(), *ItemID.ToString());
        return 0;
    }

    if (const UVItemData* Item = Registry->GetItem(ItemID))
    {
        return Item->GoldValue;
    }
    if (const UVWeaponData* Weapon = Registry->GetWeapon(ItemID))
    {
        return Weapon->GoldValue;
    }
    if (const UVArmorData* Armor = Registry->GetArmor(ItemID))
    {
        return Armor->GoldValue;
    }

    // Not found in any registry — likely a DataAsset not yet assigned in the editor.
    UE_LOG(LogTemp, Warning,
        TEXT("UVShopkeeperComponent [%s]: ResolveGoldValue  -  '%s' not found in item, "
             "weapon, or armor registry. GoldValue defaults to 0."),
        *GetOwner()->GetName(), *ItemID.ToString());
    return 0;
}


// =============================================================================
// INVENTORY QUERIES
// =============================================================================

TArray<FName> UVShopkeeperComponent::GetFilteredInventory(FName InShopCity) const
{
    // Exiled players have no shop access at all.
    if (CachedCityStanding && CachedCityStanding->IsExiled(InShopCity))
    {
        return TArray<FName>();
    }

    // Start with the standard inventory.
    TArray<FName> Result = StandardInventoryIDs;

    // Revered players also see secret stock.
    if (CachedCityStanding && CachedCityStanding->IsRevered(InShopCity))
    {
        Result.Append(SecretStockIDs);
    }

    // BlackMark operatives of The Unveiled see Black Market stock (Phase 87 — GDD § 8.1).
    // This gate is independent of city standing — guild rank is a separate system.
    // An empty BlackMarketStockIDs array (the default) makes this a no-op for all
    // non-Black-Market shopkeepers.
    if (CachedRankManager &&
        CachedRankManager->GetCurrentRank() == EVUnveiledRank::BlackMark &&
        BlackMarketStockIDs.Num() > 0)
    {
        Result.Append(BlackMarketStockIDs);
    }

    // Rotating stock refreshed by RefreshStock() each chapter transition (Phase 110).
    // Active entries are already sampled from RotatingStockIDs — just append them.
    // Empty by default; guards on Num() so shops with no rotating pool have no overhead.
    if (ActiveRotatingStock.Num() > 0)
    {
        Result.Append(ActiveRotatingStock);
    }

    return Result;
}

void UVShopkeeperComponent::RefreshStock()
{
    // Rotate a random subset of RotatingStockIDs into the active stock list.
    // RotatingStockIDs holds the full pool; RefreshStock() samples DisplayStockMaxItems
    // of them without replacement, giving each visit a different selection.
    // If RotatingStockIDs is empty (the default), no rotation occurs.
    if (RotatingStockIDs.Num() == 0)
    {
        return;
    }

    // Shuffle the pool and take the first DisplayStockMaxItems entries.
    TArray<FName> Pool = RotatingStockIDs;
    for (int32 i = Pool.Num() - 1; i > 0; --i)
    {
        const int32 j = FMath::RandRange(0, i);
        Pool.Swap(i, j);
    }

    const int32 Count = FMath::Min(Pool.Num(), ValdruunConstants::ShopRotatingStockDisplayCount);
    ActiveRotatingStock.Reset(Count);
    for (int32 i = 0; i < Count; ++i)
    {
        ActiveRotatingStock.Add(Pool[i]);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVShopkeeperComponent [%s]: Stock refreshed  -  %d/%d rotating items active."),
        *GetOwner()->GetName(), ActiveRotatingStock.Num(), RotatingStockIDs.Num());
}
