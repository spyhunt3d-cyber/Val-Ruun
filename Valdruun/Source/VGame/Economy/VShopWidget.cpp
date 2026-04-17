#include "VShopWidget.h"

// Shopkeeper component on the NPC  -  provides inventory and transaction methods.
#include "NPC/VShopkeeperComponent.h"

// Player inventory  -  source of sell-panel data and item counts.
#include "Items/VInventoryComponent.h"

// Currency manager subsystem  -  gold balance, CanAfford, and OnGoldChanged delegate.
#include "Economy/VCurrencyManager.h"

// Slot widget spawned for each item in the buy and sell panels.
#include "Economy/VShopItemSlotWidget.h"

// VGameConstants  -  ShopWidgetZOrder and other shop constants.
#include "VGameConstants.h"

// GameInstance  -  entry point for GetSubsystem.
#include "Engine/GameInstance.h"

// Phase 99: DataRegistry + VItemData for gold value lookups.
#include "Data/VDataRegistry.h"
#include "Items/VItemData.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVShopWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache VCurrencyManager  -  used for gold display and CanAfford checks throughout
    // the shop session. The currency manager persists for the lifetime of the game instance.
    UGameInstance* GI = GetGameInstance();
    CachedCurrencyMgr = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr;

    if (!CachedCurrencyMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopWidget::NativeConstruct  -  VCurrencyManager not found. "
                 "Gold display will not update and CanAfford checks will always return false."));
    }
}

void UVShopWidget::NativeDestruct()
{
    // Unbind gold delegate before destruction to prevent stale callbacks if the widget
    // is removed while a transaction is in progress.
    if (CachedCurrencyMgr)
    {
        CachedCurrencyMgr->OnGoldChanged.RemoveDynamic(
            this, &UVShopWidget::HandleGoldChanged);
    }

    // Unbind shopkeeper delegates if OpenShop was called but CloseShop was not
    // (e.g. level transition while the shop was open).
    if (CachedShopComp)
    {
        CachedShopComp->OnItemSold.RemoveDynamic(
            this, &UVShopWidget::HandleItemSold);
        CachedShopComp->OnItemBoughtBack.RemoveDynamic(
            this, &UVShopWidget::HandleItemBoughtBack);
    }

    // Clear slot maps  -  removes delegate bindings from slot widgets as well.
    ShopSlots.Empty();
    PlayerSlots.Empty();

    CachedShopComp  = nullptr;
    CachedPlayerInv = nullptr;

    Super::NativeDestruct();
}


// =============================================================================
// OPEN / CLOSE
// =============================================================================

void UVShopWidget::OpenShop(UVShopkeeperComponent* ShopComp, UVInventoryComponent* PlayerInv)
{
    // Validate inputs  -  both are required for the shop to function.
    if (!ShopComp)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVShopWidget::OpenShop  -  ShopComp is null. Cannot open shop."));
        return;
    }

    if (!PlayerInv)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVShopWidget::OpenShop  -  PlayerInv is null. Cannot open shop."));
        return;
    }

    // Log a warning if slot widget class is missing  -  slots will be empty.
    if (!ShopItemSlotWidgetClass)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopWidget::OpenShop  -  ShopItemSlotWidgetClass is null. "
                 "Assign BP_VShopItemSlotWidget in BP_VShopWidget class defaults. "
                 "Buy and sell panel slots will not be created."));
    }

    // Cache references for use throughout the shop session.
    CachedShopComp  = ShopComp;
    CachedPlayerInv = PlayerInv;

    // Bind to shopkeeper transaction delegates so the widget responds to
    // purchases and sales without polling.
    ShopComp->OnItemSold.AddDynamic(
        this, &UVShopWidget::HandleItemSold);
    ShopComp->OnItemBoughtBack.AddDynamic(
        this, &UVShopWidget::HandleItemBoughtBack);

    // Bind to currency manager gold delegate to keep the bottom-bar gold display current.
    if (CachedCurrencyMgr)
    {
        CachedCurrencyMgr->OnGoldChanged.AddDynamic(
            this, &UVShopWidget::HandleGoldChanged);
    }

    // Reset to buy mode at open  -  player always starts on the buy panel.
    CurrentMode          = EVShopMode::Buying;
    SelectedShopItemID   = NAME_None;
    SelectedPlayerItemID = NAME_None;
    ShopSlots.Empty();
    PlayerSlots.Empty();

    // Get the filtered shop inventory for the current player standing.
    const TArray<FName> ShopInventory = GetShopInventory();

    // Tell Blueprint to build the buy panel and show the current gold balance.
    const int32 InitialGold = CachedCurrencyMgr ? CachedCurrencyMgr->GetGold() : 0;
    OnShopOpened(ShopInventory, InitialGold);
}

void UVShopWidget::CloseShop()
{
    // Unbind shopkeeper delegates before removal.
    if (CachedShopComp)
    {
        CachedShopComp->OnItemSold.RemoveDynamic(
            this, &UVShopWidget::HandleItemSold);
        CachedShopComp->OnItemBoughtBack.RemoveDynamic(
            this, &UVShopWidget::HandleItemBoughtBack);
    }

    // Unbind currency delegate.
    if (CachedCurrencyMgr)
    {
        CachedCurrencyMgr->OnGoldChanged.RemoveDynamic(
            this, &UVShopWidget::HandleGoldChanged);
    }

    // Clear slot registries  -  their own internal delegates are cleaned up
    // automatically when the widget objects are garbage collected.
    ShopSlots.Empty();
    PlayerSlots.Empty();

    CachedShopComp  = nullptr;
    CachedPlayerInv = nullptr;

    // Notify Blueprint so it can play the close animation before removal.
    OnShopClosed();

    RemoveFromParent();
}


// =============================================================================
// MODE
// =============================================================================

void UVShopWidget::SetShopMode(EVShopMode NewMode)
{
    // No-op if mode is already set  -  avoids redundant panel-swap animations.
    if (NewMode == CurrentMode)
    {
        return;
    }

    CurrentMode = NewMode;

    // Clear selection when switching panels so the detail popup is not stale.
    ClearSelection();

    // Notify Blueprint to toggle panel visibility and highlight the correct tab button.
    OnShopModeChanged(CurrentMode);
}


// =============================================================================
// SELECTION
// =============================================================================

void UVShopWidget::SelectShopItem(FName ItemID)
{
    // No shop component means the shop was not properly opened.
    if (!CachedShopComp)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopWidget::SelectShopItem  -  no shop component cached. "
                 "Call OpenShop() before selecting items."));
        return;
    }

    // Deselect the previously selected buy-panel slot widget.
    if (SelectedShopItemID != NAME_None)
    {
        if (UVShopItemSlotWidget* PrevSlot = ShopSlots.FindRef(SelectedShopItemID))
        {
            PrevSlot->SetSelected(false);
        }
    }

    SelectedShopItemID = ItemID;

    // Select the new slot widget.
    if (UVShopItemSlotWidget* NewSlot = ShopSlots.FindRef(ItemID))
    {
        NewSlot->SetSelected(true);
    }

    // ── Phase 99: Read item base gold value from DataRegistry ─────────────
    // GoldValue on UVItemData is the base sell price (player → shop).
    // GetBuyPrice() will apply the ×2 shop markup and city-standing modifier.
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
                TEXT("[VShopWidget] DataRegistry returned null for item '%s' — buy price defaults to 0."),
                *ItemID.ToString());
        }
    }
    const int32 BuyPrice  = GetBuyPrice(ItemID, BaseValue);
    const bool  bAfford   = CanAffordItem(ItemID, BaseValue, 1);

    // Notify Blueprint to populate the item detail popup and quantity picker.
    OnItemSelected(ItemID, BuyPrice, bAfford);
}

void UVShopWidget::SelectPlayerItem(FName ItemID)
{
    // Deselect the previously selected sell-panel slot widget.
    if (SelectedPlayerItemID != NAME_None)
    {
        if (UVShopItemSlotWidget* PrevSlot = PlayerSlots.FindRef(SelectedPlayerItemID))
        {
            PrevSlot->SetSelected(false);
        }
    }

    SelectedPlayerItemID = ItemID;

    // Select the new slot widget.
    if (UVShopItemSlotWidget* NewSlot = PlayerSlots.FindRef(ItemID))
    {
        NewSlot->SetSelected(true);
    }

    // Calculate sell price and owned count for the detail popup.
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
                TEXT("[VShopWidget] DataRegistry returned null for item '%s' — sell price defaults to 0."),
                *ItemID.ToString());
        }
    }
    const int32 SellPrice  = GetSellPrice(BaseValue);
    const int32 OwnedCount = GetPlayerItemCount(ItemID);

    // Notify Blueprint to populate the sell detail popup.
    OnPlayerItemSelected(ItemID, SellPrice, OwnedCount);
}

void UVShopWidget::ClearSelection()
{
    // Deselect both panels' active slots.
    if (SelectedShopItemID != NAME_None)
    {
        if (UVShopItemSlotWidget* Slot = ShopSlots.FindRef(SelectedShopItemID))
        {
            Slot->SetSelected(false);
        }
        SelectedShopItemID = NAME_None;
    }

    if (SelectedPlayerItemID != NAME_None)
    {
        if (UVShopItemSlotWidget* Slot = PlayerSlots.FindRef(SelectedPlayerItemID))
        {
            Slot->SetSelected(false);
        }
        SelectedPlayerItemID = NAME_None;
    }
}


// =============================================================================
// TRANSACTIONS
// =============================================================================

void UVShopWidget::ConfirmBuy(FName ItemID, int32 Quantity)
{
    // Validate quantity  -  negative or zero quantities are logic errors.
    if (Quantity < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopWidget::ConfirmBuy  -  invalid quantity %d for item '%s'. Must be >= 1."),
            Quantity, *ItemID.ToString());
        OnTransactionFailed(EVShopFailReason::InvalidQuantity);
        return;
    }

    if (!CachedShopComp || !CachedPlayerInv)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVShopWidget::ConfirmBuy  -  shop not properly opened (null comp or inv)."));
        OnTransactionFailed(EVShopFailReason::InvalidQuantity);
        return;
    }

    // Delegate the actual transaction to VShopkeeperComponent  -  it handles the
    // standing check, gold deduction, item addition, and OnItemSold broadcast.
    // If SellToPlayer returns false, it logged the specific reason internally;
    // we map the most likely reasons to EVShopFailReason for Blueprint display.
    if (!CachedShopComp->SellToPlayer(ItemID, Quantity, CachedPlayerInv))
    {
        // Determine the most likely reason for the failure so Blueprint can show
        // the right message. Exact mapping depends on internal SellToPlayer checks.
        if (!CachedShopComp->bShopOpen)
        {
            OnTransactionFailed(EVShopFailReason::ShopClosed);
        }
        else if (GetBuyPrice(ItemID, 0) == -1)
        {
            // CalculateSellPrice returns -1 when the player is Exiled.
            OnTransactionFailed(EVShopFailReason::PlayerExiled);
        }
        else if (!CanAffordItem(ItemID, 0, Quantity))
        {
            OnTransactionFailed(EVShopFailReason::CannotAfford);
        }
        else
        {
            // Item was not in the filtered inventory (hidden by standing).
            OnTransactionFailed(EVShopFailReason::ItemNotInStock);
        }
    }

    // If the transaction succeeded, HandleItemSold fires via the delegate and
    // calls OnPurchaseSucceeded + OnInventoryChanged from there.
}

void UVShopWidget::ConfirmSell(FName ItemID, int32 Quantity)
{
    // Validate quantity.
    if (Quantity < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopWidget::ConfirmSell  -  invalid quantity %d for item '%s'. Must be >= 1."),
            Quantity, *ItemID.ToString());
        OnTransactionFailed(EVShopFailReason::InvalidQuantity);
        return;
    }

    if (!CachedShopComp || !CachedPlayerInv)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVShopWidget::ConfirmSell  -  shop not properly opened."));
        OnTransactionFailed(EVShopFailReason::InvalidQuantity);
        return;
    }

    // Check the player actually owns the item before attempting the sell.
    if (!CachedPlayerInv->HasItem(ItemID, Quantity))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVShopWidget::ConfirmSell  -  player does not have %d of '%s'."),
            Quantity, *ItemID.ToString());
        OnTransactionFailed(EVShopFailReason::ItemNotOwned);
        return;
    }

    // Delegate to VShopkeeperComponent  -  it removes the item and adds gold at
    // the standard 50% buyback rate, then broadcasts OnItemBoughtBack.
    if (!CachedShopComp->BuyFromPlayer(ItemID, Quantity, CachedPlayerInv))
    {
        OnTransactionFailed(EVShopFailReason::ItemNotOwned);
    }

    // If the transaction succeeded, HandleItemBoughtBack fires via delegate.
}


// =============================================================================
// PRICE QUERIES
// =============================================================================

int32 UVShopWidget::GetBuyPrice(FName ItemID, int32 BaseValue) const
{
    if (!CachedShopComp)
    {
        return 0;
    }

    // CalculateSellPrice applies the city standing multiplier automatically.
    // Returns -1 when the player is Exiled in the shop's city.
    return CachedShopComp->CalculateSellPrice(ItemID, BaseValue);
}

int32 UVShopWidget::GetSellPrice(int32 BaseValue) const
{
    if (!CachedShopComp)
    {
        return 0;
    }

    // Standard 50% buyback  -  VTradeWidget overrides this to return 75%.
    return CachedShopComp->CalculateBuyBackPrice(BaseValue);
}

bool UVShopWidget::CanAffordItem(FName ItemID, int32 BaseValue, int32 Quantity) const
{
    if (!CachedCurrencyMgr)
    {
        return false;
    }

    const int32 TotalCost = GetBuyPrice(ItemID, BaseValue) * FMath::Max(1, Quantity);

    // CanAfford returns false for negative prices (Exiled) as well as insufficient gold.
    if (TotalCost < 0)
    {
        return false;
    }

    return CachedCurrencyMgr->CanAfford(TotalCost);
}


// =============================================================================
// INVENTORY QUERIES
// =============================================================================

TArray<FName> UVShopWidget::GetShopInventory() const
{
    if (!CachedShopComp)
    {
        return TArray<FName>();
    }

    // GetFilteredInventory applies standing filter: Exiled=empty, Revered=all, else=standard.
    return CachedShopComp->GetFilteredInventory(CachedShopComp->ShopCity);
}

TMap<FName, int32> UVShopWidget::GetAllPlayerItems() const
{
    if (!CachedPlayerInv)
    {
        return TMap<FName, int32>();
    }

    // Returns the full TMap<ItemID, Count>  -  Blueprint iterates this to build sell slots.
    return CachedPlayerInv->GetAllItems();
}

int32 UVShopWidget::GetPlayerItemCount(FName ItemID) const
{
    if (!CachedPlayerInv)
    {
        return 0;
    }

    return CachedPlayerInv->GetItemCount(ItemID);
}

bool UVShopWidget::IsShopOpen() const
{
    // A null shop component means the shop is not active  -  treat as closed.
    if (!CachedShopComp)
    {
        return false;
    }

    return CachedShopComp->bShopOpen;
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVShopWidget::HandleGoldChanged(int32 NewAmount, int32 Delta)
{
    // Update the gold display on the bottom bar.
    OnGoldDisplayRefreshed(NewAmount);

    // Re-check affordability on all buy-panel slots  -  a purchase may have pushed
    // the player under the threshold for other items.
    RefreshSlotAffordability();
}

void UVShopWidget::HandleItemSold(FName ItemID, int32 Quantity)
{
    // Purchase succeeded  -  notify Blueprint to update the buy panel (e.g. reduce
    // stock count) and the sell panel (player now owns this item).
    OnPurchaseSucceeded(ItemID, Quantity);
    OnInventoryChanged();
}

void UVShopWidget::HandleItemBoughtBack(FName ItemID, int32 Quantity, int32 GoldReceived)
{
    // Sell succeeded  -  notify Blueprint to rebuild the sell panel and refresh gold.
    OnSellSucceeded(ItemID, Quantity, GoldReceived);
    OnInventoryChanged();
}

void UVShopWidget::HandleShopSlotClicked(FName ItemID)
{
    // A buy-panel slot was clicked  -  route to SelectShopItem to update selection state.
    SelectShopItem(ItemID);
}

void UVShopWidget::HandlePlayerSlotClicked(FName ItemID)
{
    // A sell-panel slot was clicked  -  route to SelectPlayerItem.
    SelectPlayerItem(ItemID);
}

void UVShopWidget::RefreshSlotAffordability()
{
    // Walk every buy-panel slot and update its can-afford state based on the
    // current gold balance. This keeps red-price feedback current as gold changes.
    for (auto& Pair : ShopSlots)
    {
        UVShopItemSlotWidget* Slot = Pair.Value;
        if (!Slot)
        {
            continue;
        }

        // ── Phase 99: Read item base gold value from DataRegistry ─────────────
        // No warning log here — we're inside a loop and missing items are expected
        // for shop stock that hasn't been populated in the editor yet.
        int32 BaseValue = 0;
        if (UVDataRegistry* DR = UVDataRegistry::Get(this))
        {
            if (UVItemData* ItemDef = DR->GetItem(Pair.Key))
            {
                BaseValue = ItemDef->GoldValue;
            }
        }
        const bool  bNowAfford   = CanAffordItem(Pair.Key, BaseValue, 1);

        Slot->SetCanAfford(bNowAfford);
    }
}
