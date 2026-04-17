#include "VTradeWidget.h"

// Shopkeeper component  -  access to SecretStockIDs (Fettlewick's unique stock)
// and the BuyFromPlayer method that handles the standard 50% buyback transaction.
#include "NPC/VShopkeeperComponent.h"

// Player inventory  -  item removal and counts for the sell flow.
#include "Items/VInventoryComponent.h"

// Currency manager  -  AddGold for the Fettlewick bonus payment on top of the
// standard BuyFromPlayer transaction.
#include "Economy/VCurrencyManager.h"

// VGameConstants  -  FettlewickBuyBackRate (0.75f) and ShopBuyBackRate (0.50f).
#include "VGameConstants.h"

// GameInstance  -  used to get subsystems for the bonus gold payment.
#include "Engine/GameInstance.h"

// Phase 99: DataRegistry + VItemData for gold value lookups.
#include "Data/VDataRegistry.h"
#include "Items/VItemData.h"


// =============================================================================
// OPEN
// =============================================================================

void UVTradeWidget::OpenShop(UVShopkeeperComponent* ShopComp, UVInventoryComponent* PlayerInv)
{
    // Run the standard open flow  -  caches refs, binds delegates, fires OnShopOpened.
    Super::OpenShop(ShopComp, PlayerInv);

    // Clear any stale "new this visit" IDs from a previous chapter visit.
    NewThisVisitIDs.Empty();

    // Populate the new-this-visit set from the shopkeeper's SecretStockIDs.
    // SecretStockIDs on AVTravelingMerchant are updated each chapter transition by
    // HandleChapterTransition  -  so whatever is in SecretStockIDs right now is what
    // Fettlewick brought to this city on this particular chapter visit.
    if (ShopComp)
    {
        for (const FName& UniqueItemID : ShopComp->SecretStockIDs)
        {
            if (UniqueItemID != NAME_None)
            {
                NewThisVisitIDs.Add(UniqueItemID);
            }
        }
    }

    // Notify Blueprint with the full list so it can mark each slot widget and
    // optionally show a "New stock available!" banner or tab badge.
    const TArray<FName> NewItemsList = NewThisVisitIDs.Array();

    if (NewItemsList.Num() > 0)
    {
        OnNewThisVisitStockAvailable(NewItemsList);
    }
}


// =============================================================================
// SELL PRICE  -  OVERRIDE
// =============================================================================

int32 UVTradeWidget::GetSellPrice(int32 BaseValue) const
{
    // Fettlewick pays FettlewickBuyBackRate (75%) instead of the standard 50%.
    // GDD § 8.2: "Fettlewick offers superior trade-in rates as a perk of his
    // traveling lifestyle  -  he can always move rare goods to the next city."
    //
    // Until Phase 48 DataTable integration, BaseValue = 0, so both this and the
    // standard rate return 0. The structure is correct  -  only the values are placeholder.
    return FMath::RoundToInt(
        static_cast<float>(BaseValue) * ValdruunConstants::FettlewickBuyBackRate);
}


// =============================================================================
// CONFIRM SELL  -  OVERRIDE
// =============================================================================

void UVTradeWidget::ConfirmSell(FName ItemID, int32 Quantity)
{
    // Validate inputs early before touching any gold.
    if (Quantity < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVTradeWidget::ConfirmSell  -  invalid quantity %d for '%s'. Must be >= 1."),
            Quantity, *ItemID.ToString());
        OnTransactionFailed(EVShopFailReason::InvalidQuantity);
        return;
    }

    if (!CachedShopComp || !CachedPlayerInv)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVTradeWidget::ConfirmSell  -  shop not properly opened."));
        OnTransactionFailed(EVShopFailReason::InvalidQuantity);
        return;
    }

    if (!CachedPlayerInv->HasItem(ItemID, Quantity))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVTradeWidget::ConfirmSell  -  player does not have %d of '%s'."),
            Quantity, *ItemID.ToString());
        OnTransactionFailed(EVShopFailReason::ItemNotOwned);
        return;
    }

    // STEP 1  -  Execute the standard 50% buyback transaction via BuyFromPlayer.
    // This removes the item from inventory and adds 50% of BaseGoldValue as gold.
    // BuyFromPlayer also broadcasts OnItemBoughtBack which triggers our
    // HandleItemBoughtBack → OnSellSucceeded flow.
    //
    // BaseValue is 0 until Phase 48  -  so both 50% (standard) and the bonus below
    // are 0 as well. The payment structure is fully implemented.
    // ── Phase 99: Read item base gold value from DataRegistry ─────────────
    int32 BaseValue = 0;
    if (UVDataRegistry* DR = UVDataRegistry::Get(this))
    {
        if (UVItemData* ItemDef = DR->GetItem(ItemID))
        {
            BaseValue = ItemDef->GoldValue;
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[VTradeWidget] DataRegistry returned null for item '%s' — sell price defaults to 0."),
                *ItemID.ToString());
        }
    }
    const int32 StandardPay  = CachedShopComp->CalculateBuyBackPrice(BaseValue) * Quantity;
    const int32 FettlewickPay = GetSellPrice(BaseValue) * Quantity;

    // Attempt the standard transaction  -  if it fails (e.g., item was removed since
    // the sell panel was built), surface the error and stop.
    if (!CachedShopComp->BuyFromPlayer(ItemID, Quantity, CachedPlayerInv))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVTradeWidget::ConfirmSell  -  BuyFromPlayer failed for item '%s'. "
                 "Item may have been removed from inventory during the transaction."),
            *ItemID.ToString());
        OnTransactionFailed(EVShopFailReason::ItemNotOwned);
        return;
    }

    // STEP 2  -  Pay the Fettlewick bonus: the difference between 75% and 50%.
    // The standard 50% was already added by BuyFromPlayer; we add the remaining 25%.
    const int32 BonusGold = FettlewickPay - StandardPay;
    if (BonusGold > 0 && CachedCurrencyMgr)
    {
        // Log the bonus for traceability  -  Fettlewick's generosity should be visible in logs.
        UE_LOG(LogTemp, Log,
            TEXT("UVTradeWidget::ConfirmSell  -  Fettlewick bonus paid: +%d gold for '%s' ×%d."),
            BonusGold, *ItemID.ToString(), Quantity);

        CachedCurrencyMgr->AddGold(BonusGold);
    }

    // HandleItemBoughtBack fires from BuyFromPlayer's OnItemBoughtBack delegate,
    // which calls OnSellSucceeded and OnInventoryChanged on the Blueprint side.
    // The GoldReceived reported there reflects only the 50% standard payment;
    // Fettlewick's bonus is added silently above (currency widget updates automatically).
}


// =============================================================================
// FETTLEWICK QUERIES
// =============================================================================

bool UVTradeWidget::IsNewThisVisit(FName ItemID) const
{
    return NewThisVisitIDs.Contains(ItemID);
}

TArray<FName> UVTradeWidget::GetNewThisVisitItems() const
{
    // Convert the TSet to a TArray for Blueprint compatibility.
    return NewThisVisitIDs.Array();
}

FText UVTradeWidget::GetFettlewickSellPriceText(int32 BaseValue) const
{
    const int32 Price = GetSellPrice(BaseValue);

    // Format as "75 g"  -  matches the gold label style used across all shop screens.
    return FText::Format(
        NSLOCTEXT("VTradeWidget", "SellPriceFmt", "{0} g"),
        FText::AsNumber(Price));
}
