#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VShopWidget.generated.h"


// Forward declarations — full includes in .cpp.
class UVShopkeeperComponent;
class UVInventoryComponent;
class UVCurrencyManager;
class UVShopItemSlotWidget;


// =============================================================================
// ENUMS
// =============================================================================

/**
 * Whether the player is browsing shop items to buy or selecting from their own
 * inventory to sell. VShopWidget::SetShopMode() switches between these panels.
 */
UENUM(BlueprintType)
enum class EVShopMode : uint8
{
    Buying  UMETA(DisplayName = "Buying"),
    Selling UMETA(DisplayName = "Selling"),
};

/**
 * Why a shop transaction failed. Passed to OnTransactionFailed so Blueprint
 * can show the appropriate error message or animation.
 */
UENUM(BlueprintType)
enum class EVShopFailReason : uint8
{
    ShopClosed      UMETA(DisplayName = "Shop Closed"),       // Time-of-day gating
    PlayerExiled    UMETA(DisplayName = "Player Exiled"),     // City standing = 0
    CannotAfford    UMETA(DisplayName = "Cannot Afford"),     // Insufficient gold
    ItemNotInStock  UMETA(DisplayName = "Item Not In Stock"), // Filtered out by standing
    ItemNotOwned    UMETA(DisplayName = "Item Not Owned"),    // Sell panel: player has 0
    InvalidQuantity UMETA(DisplayName = "Invalid Quantity"),  // Quantity < 1
};


// =============================================================================
// SHOP WIDGET
// =============================================================================

/**
 * UVShopWidget
 *
 * The main shop / merchant screen. Opened when the player interacts with a
 * Shopkeeper, Blacksmith, Alchemist, or Runesoul NPC.
 *
 * LAYOUT (implemented by Blueprint)
 * ────────────────────────────────────
 * Left panel   — Shop buy panel: items from VShopkeeperComponent inventory.
 *                Each row is a VShopItemSlotWidget showing icon/name/qty/price.
 * Right panel  — Player sell panel: items from the protagonist's inventory.
 *                Each row is a VShopItemSlotWidget showing icon/name/qty/sell price.
 * Bottom bar   — Player gold display (bound to OnGoldDisplayRefreshed) + Buy/Sell toggle.
 * Detail popup — Appears on item hover/select; shows description and confirm button.
 *
 * TRANSACTION FLOW
 * ─────────────────
 * Buy:  SelectShopItem(ID) → OnItemSelected fires → Blueprint shows quantity picker
 *       → player confirms → ConfirmBuy(ID, Qty) → ShopkeeperComp->SellToPlayer()
 *       → OnPurchaseSucceeded or OnTransactionFailed.
 *
 * Sell: SetShopMode(Selling) → SelectPlayerItem(ID) → OnPlayerItemSelected fires
 *       → player confirms → ConfirmSell(ID, Qty) → ShopkeeperComp->BuyFromPlayer()
 *       → OnSellSucceeded or OnTransactionFailed.
 *
 * STANDING DISCOUNTS
 * ──────────────────
 * VShopkeeperComponent::CalculateSellPrice applies the city standing multiplier.
 * VShopWidget calls CalculateSellPrice and displays the result directly — no
 * discount math lives in this widget. Discounts are:
 *   Honored  → -10% (HonoredShopDiscount)
 *   Revered  → -20% (ReveredShopDiscount)
 *   Suspicious → +20% (SuspiciousShopPremium)
 *   Exiled   → -1 (blocked entirely)
 *
 * PHASE 48 NOTE
 * ─────────────
 * All item BaseGoldValues are 0 until Phase 48 (DataTable integration).
 * Prices display as 0. The buy/sell flow is correct; only the values are placeholder.
 *
 * GDD reference: § 8.2 — Economy, shop system
 * Phase 29 — Shop Transaction System
 */
UCLASS(Abstract)
class VALDRUUN_API UVShopWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the shop for the given shopkeeper NPC.
     * Caches component references, binds transaction delegates, populates the buy
     * panel, and fires OnShopOpened so Blueprint can show/animate the screen.
     *
     * Must be called before AddToViewport(ShopWidgetZOrder).
     *
     * @param ShopComp   The NPC's shopkeeper component — source of shop inventory.
     * @param PlayerInv  The protagonist's inventory — source for the sell panel.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    virtual void OpenShop(UVShopkeeperComponent* ShopComp, UVInventoryComponent* PlayerInv);

    /**
     * Close the shop and tear down the widget.
     * Unbinds all delegates, clears slot maps, fires OnShopClosed,
     * then calls RemoveFromParent.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    virtual void CloseShop();


    // ─────────────────────────────────────────────────────────────────────
    // MODE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Switch between buying (left panel active) and selling (right panel active).
     * Fires OnShopModeChanged so Blueprint can show or hide the correct panel.
     * No-op if the mode is already set.
     *
     * @param NewMode  EVShopMode::Buying or Selling.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void SetShopMode(EVShopMode NewMode);

    /** Returns the current mode (Buying or Selling). */
    UFUNCTION(BlueprintPure, Category = "Shop")
    EVShopMode GetShopMode() const { return CurrentMode; }


    // ─────────────────────────────────────────────────────────────────────
    // SELECTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Select an item from the buy panel (shop inventory side).
     * Deselects the previous selection. Fires OnItemSelected with buy price and
     * whether the player can currently afford it.
     *
     * Called automatically when the player clicks a VShopItemSlotWidget in the
     * buy panel (via HandleShopSlotClicked delegate handler).
     *
     * @param ItemID  DataTable row key of the selected shop item.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void SelectShopItem(FName ItemID);

    /**
     * Select an item from the sell panel (player inventory side).
     * Deselects the previous sell-panel selection. Fires OnPlayerItemSelected with
     * the sell price and quantity the player currently owns.
     *
     * Called automatically when the player clicks a VShopItemSlotWidget in the
     * sell panel (via HandlePlayerSlotClicked delegate handler).
     *
     * @param ItemID  DataTable row key of the selected player-owned item.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void SelectPlayerItem(FName ItemID);

    /**
     * Clear any active selection in both panels.
     * Blueprint calls this to dismiss the detail popup when the player
     * presses Cancel or closes the quantity picker without confirming.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void ClearSelection();


    // ─────────────────────────────────────────────────────────────────────
    // TRANSACTIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Confirm a purchase after the quantity picker is confirmed.
     * Routes to VShopkeeperComponent::SellToPlayer.
     *
     * On success: fires OnPurchaseSucceeded(ItemID, Qty) — Blueprint refreshes
     *             the sell panel and updates affordability states.
     * On failure: fires OnTransactionFailed(Reason) — Blueprint shows an error.
     *
     * @param ItemID    Item to purchase.
     * @param Quantity  Units to buy (must be ≥ 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    virtual void ConfirmBuy(FName ItemID, int32 Quantity);

    /**
     * Confirm a sell after the quantity picker is confirmed.
     * Routes to VShopkeeperComponent::BuyFromPlayer.
     *
     * On success: fires OnSellSucceeded(ItemID, Qty, GoldReceived) — Blueprint
     *             refreshes the sell panel and gold display.
     * On failure: fires OnTransactionFailed(Reason).
     *
     * @param ItemID    Item to sell.
     * @param Quantity  Units to sell (must be ≥ 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    virtual void ConfirmSell(FName ItemID, int32 Quantity);


    // ─────────────────────────────────────────────────────────────────────
    // PRICE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the gold price the player pays to buy an item from this shop.
     * Delegates to VShopkeeperComponent::CalculateSellPrice — standing discounts
     * are applied there.
     * Returns -1 if the player is Exiled in the shop's city (purchase blocked).
     *
     * @param ItemID     DataTable row key of the item.
     * @param BaseValue  Item's BaseGoldValue from VItemData (0 until Phase 48).
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    int32 GetBuyPrice(FName ItemID, int32 BaseValue) const;

    /**
     * Returns the gold the player receives when selling an item back.
     * Base implementation delegates to VShopkeeperComponent::CalculateBuyBackPrice,
     * which returns 50% of BaseValue (standard buyback rate, GDD § 8.2).
     *
     * VTradeWidget overrides this to return 75% for Fettlewick's better trade rates.
     *
     * @param BaseValue  Item's BaseGoldValue from VItemData (0 until Phase 48).
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    virtual int32 GetSellPrice(int32 BaseValue) const;

    /**
     * Returns true if the player's current gold balance covers the total buy cost.
     * Uses VCurrencyManager::CanAfford — does NOT check stock availability.
     *
     * @param ItemID     Item to check (used to look up buy price via GetBuyPrice).
     * @param BaseValue  Item's BaseGoldValue (0 until Phase 48).
     * @param Quantity   How many would be purchased. Total = Price × Quantity.
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    bool CanAffordItem(FName ItemID, int32 BaseValue, int32 Quantity = 1) const;


    // ─────────────────────────────────────────────────────────────────────
    // INVENTORY QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the list of item IDs the shop has available for the current player.
     * Filters by city standing via VShopkeeperComponent::GetFilteredInventory:
     *   Exiled   → empty array (no shop access)
     *   Revered  → StandardInventoryIDs + SecretStockIDs
     *   Others   → StandardInventoryIDs only
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    TArray<FName> GetShopInventory() const;

    /**
     * Returns all items in the player's inventory as an ItemID → Count map.
     * VShopWidget uses this to build the sell panel slot list.
     * Returns an empty map if no inventory component is cached.
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    TMap<FName, int32> GetAllPlayerItems() const;

    /**
     * Returns how many of the given item the player currently holds.
     * Used to update sell-panel slot quantities after a transaction.
     *
     * @param ItemID  DataTable row key.
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    int32 GetPlayerItemCount(FName ItemID) const;

    /**
     * Returns true if the shop is currently open for business.
     * Reads VShopkeeperComponent::bShopOpen — false during Night time zone.
     * Blueprint shows a "Closed" state overlay when this returns false.
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    bool IsShopOpen() const;


    // ─────────────────────────────────────────────────────────────────────
    // WIDGET CLASS (assigned in Blueprint subclass)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Class used to spawn VShopItemSlotWidget instances for both panels.
     * Assign BP_VShopItemSlotWidget in BP_VShopWidget class defaults.
     * A null class is an error logged in OpenShop().
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
    TSubclassOf<UVShopItemSlotWidget> ShopItemSlotWidgetClass;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when OpenShop() completes.
     * Blueprint uses ShopInventory to build the buy panel slot list and shows
     * the initial gold amount.
     *
     * @param ShopInventory  Filtered item IDs available in this shop's buy panel.
     * @param InitialGold    Player's current gold balance for the bottom bar.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnShopOpened(const TArray<FName>& ShopInventory, int32 InitialGold);

    /**
     * Fired when CloseShop() is called.
     * Blueprint plays the slide-out animation then the widget is removed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnShopClosed();

    /**
     * Fired when SetShopMode() changes the active panel.
     * Blueprint toggles visibility between the buy panel and sell panel.
     *
     * @param NewMode  The mode the shop just switched to.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnShopModeChanged(EVShopMode NewMode);

    /**
     * Fired when SelectShopItem() is called — a buy-panel item was chosen.
     * Blueprint populates the detail popup with the item description and shows
     * the quantity picker. If Price == -1, player is Exiled (show blocked message).
     *
     * @param ItemID     The selected item.
     * @param Price      Buy price (0 = placeholder, -1 = exiled/blocked).
     * @param bCanAfford False = show "insufficient gold" prompt.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnItemSelected(FName ItemID, int32 Price, bool bCanAfford);

    /**
     * Fired when SelectPlayerItem() is called — a sell-panel item was chosen.
     * Blueprint populates the sell detail popup with sell price and owned count.
     *
     * @param ItemID    The selected player-owned item.
     * @param SellPrice Gold the player receives for selling one unit.
     * @param OwnedQty  How many the player currently holds.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnPlayerItemSelected(FName ItemID, int32 SellPrice, int32 OwnedQty);

    /**
     * Fired when a purchase completes successfully.
     * Blueprint refreshes the sell panel (player now owns the item) and
     * updates affordability states on remaining buy-panel slots.
     *
     * @param ItemID    Item that was purchased.
     * @param Quantity  Units purchased.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnPurchaseSucceeded(FName ItemID, int32 Quantity);

    /**
     * Fired when the player sells an item back to the shop.
     * Blueprint rebuilds the sell panel and refreshes the gold display.
     *
     * @param ItemID       Item that was sold.
     * @param Quantity     Units sold.
     * @param GoldReceived Gold added to the player's wallet.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnSellSucceeded(FName ItemID, int32 Quantity, int32 GoldReceived);

    /**
     * Fired when a buy or sell attempt fails.
     * Blueprint shows the appropriate error state or tooltip.
     *
     * @param Reason  Why the transaction failed (see EVShopFailReason).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnTransactionFailed(EVShopFailReason Reason);

    /**
     * Fired when the player's gold balance changes (buy, sell, or any external spend).
     * Blueprint updates the gold amount shown in the bottom bar.
     *
     * @param NewGoldAmount  Current gold total after the change.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnGoldDisplayRefreshed(int32 NewGoldAmount);

    /**
     * Fired when either the shop inventory or player inventory changes
     * (after a successful transaction), prompting Blueprint to rebuild slots.
     * Blueprint clears the current slot list and calls GetShopInventory() or
     * GetAllPlayerItems() to repopulate.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shop")
    void OnInventoryChanged();


protected:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED REFERENCES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The shopkeeper component that owns this shop session.
     * Set by OpenShop(), cleared by CloseShop().
     */
    UPROPERTY()
    TObjectPtr<UVShopkeeperComponent> CachedShopComp;

    /**
     * The protagonist's inventory — source of data for the sell panel.
     * Set by OpenShop(), cleared by CloseShop().
     */
    UPROPERTY()
    TObjectPtr<UVInventoryComponent> CachedPlayerInv;

    /**
     * VCurrencyManager subsystem — used for CanAfford checks and gold display.
     * Set in NativeConstruct from the GameInstance.
     */
    UPROPERTY()
    TObjectPtr<UVCurrencyManager> CachedCurrencyMgr;


    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Current panel mode — Buying shows left panel, Selling shows right panel. */
    EVShopMode CurrentMode = EVShopMode::Buying;

    /** Item ID of the active buy-panel selection. NAME_None = nothing selected. */
    FName SelectedShopItemID = NAME_None;

    /** Item ID of the active sell-panel selection. NAME_None = nothing selected. */
    FName SelectedPlayerItemID = NAME_None;

    /**
     * All active buy-panel slot widgets, keyed by ItemID.
     * Used for O(1) affordability updates after gold changes.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVShopItemSlotWidget>> ShopSlots;

    /**
     * All active sell-panel slot widgets, keyed by ItemID.
     * Rebuilt after each sell transaction via OnInventoryChanged.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVShopItemSlotWidget>> PlayerSlots;


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VCurrencyManager::OnGoldChanged during the shop session.
     * Fires OnGoldDisplayRefreshed and updates affordability on all buy slots.
     */
    UFUNCTION()
    void HandleGoldChanged(int32 NewAmount, int32 Delta);

    /**
     * Bound to VShopkeeperComponent::OnItemSold (successful purchase).
     * Fires OnPurchaseSucceeded and OnInventoryChanged.
     */
    UFUNCTION()
    void HandleItemSold(FName ItemID, int32 Quantity);

    /**
     * Bound to VShopkeeperComponent::OnItemBoughtBack (successful sell).
     * Fires OnSellSucceeded and OnInventoryChanged.
     */
    UFUNCTION()
    void HandleItemBoughtBack(FName ItemID, int32 Quantity, int32 GoldReceived);

    /**
     * Bound to each buy-panel VShopItemSlotWidget::OnSlotClicked during OpenShop.
     * Routes the click to SelectShopItem().
     */
    UFUNCTION()
    void HandleShopSlotClicked(FName ItemID);

    /**
     * Bound to each sell-panel VShopItemSlotWidget::OnSlotClicked during OpenShop.
     * Routes the click to SelectPlayerItem().
     */
    UFUNCTION()
    void HandlePlayerSlotClicked(FName ItemID);

    /**
     * Refreshes the CanAfford state on every buy-panel slot widget.
     * Called after any gold balance change so red prices stay current.
     */
    void RefreshSlotAffordability();
};
