#pragma once

#include "CoreMinimal.h"
#include "Economy/VShopWidget.h"
#include "VTradeWidget.generated.h"


// =============================================================================
// FETTLEWICK TRADE WIDGET
// =============================================================================

/**
 * UVTradeWidget
 *
 * Fettlewick's trade screen — a specialised shop widget for the traveling merchant.
 * Extends UVShopWidget with three Fettlewick-specific features:
 *
 * 1. BETTER TRADE-IN RATES
 *    Fettlewick pays FettlewickBuyBackRate (75%) for items instead of the
 *    standard 50%. Override of GetSellPrice() returns the higher amount.
 *    ConfirmSell() pays the Fettlewick rate by adding the extra 25% on top of the
 *    standard BuyFromPlayer transaction (Phase 48 TODO: replace with DT lookup).
 *
 * 2. ROTATING UNIQUE STOCK
 *    Fettlewick's SecretStockIDs change each chapter (managed by AVTravelingMerchant).
 *    VTradeWidget captures which items are "unique stock" when OpenShop() is called
 *    and stores them in NewThisVisitIDs. These items always receive the "NEW" badge.
 *
 * 3. "NEW THIS VISIT" BADGE
 *    Items in NewThisVisitIDs have their VShopItemSlotWidget::SetNewThisVisit(true)
 *    called when the buy panel is populated. Blueprint adds a badge overlay.
 *    OnNewThisVisitStockAvailable fires with the full list so Blueprint can also
 *    highlight the panel tab or add a top-level notification dot.
 *
 * INTERACTION
 * ───────────
 * Open from AVTravelingMerchant::Interact_Implementation via Blueprint:
 *   CreateWidget<UVTradeWidget> → OpenShop(ShopComp, PlayerInv) → AddToViewport(ShopWidgetZOrder)
 *
 * GDD reference: § 8.2 — Economy, Fettlewick the traveling merchant
 * Phase 29 — Shop Transaction System
 */
UCLASS(Abstract)
class VALDRUUN_API UVTradeWidget : public UVShopWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // OVERRIDES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Opens the Fettlewick trade screen.
     * Calls Super::OpenShop(), then captures SecretStockIDs as the "new this visit"
     * set and fires OnNewThisVisitStockAvailable so Blueprint can mark them.
     *
     * @param ShopComp   AVTravelingMerchant's shopkeeper component.
     * @param PlayerInv  The protagonist's inventory.
     */
    virtual void OpenShop(UVShopkeeperComponent* ShopComp, UVInventoryComponent* PlayerInv) override;

    /**
     * Returns Fettlewick's sell price for an item: FettlewickBuyBackRate × BaseValue.
     * FettlewickBuyBackRate = 0.75 — 75% of item value, versus the standard 50%.
     * GDD § 8.2: "Fettlewick offers superior trade-in rates."
     *
     * @param BaseValue  Item's BaseGoldValue (0 until Phase 48 DataTable integration).
     */
    virtual int32 GetSellPrice(int32 BaseValue) const override;

    /**
     * Confirms a sell at Fettlewick's better rate.
     * Calls Super::ConfirmSell() (50% via BuyFromPlayer), then adds the extra 25%
     * directly via VCurrencyManager::AddGold so the player receives the full 75%.
     *
     * Phase 48 NOTE: Both the base 50% and the bonus 25% are 0 until DataTable
     * BaseGoldValues are populated. The payment structure is correct; only the
     * values are placeholder.
     *
     * @param ItemID    Item to sell back to Fettlewick.
     * @param Quantity  How many units to sell.
     */
    virtual void ConfirmSell(FName ItemID, int32 Quantity) override;


    // ─────────────────────────────────────────────────────────────────────
    // FETTLEWICK QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the given item is part of Fettlewick's unique rotating stock
     * for this chapter visit. Used by Blueprint slot builders to set the "NEW" badge.
     *
     * @param ItemID  DataTable row key to check.
     */
    UFUNCTION(BlueprintPure, Category = "Trade")
    bool IsNewThisVisit(FName ItemID) const;

    /**
     * Returns all item IDs flagged as "new this visit" for this chapter stop.
     * Blueprint can call this to add a notification dot on the shop tab.
     */
    UFUNCTION(BlueprintPure, Category = "Trade")
    TArray<FName> GetNewThisVisitItems() const;

    /**
     * Returns Fettlewick's sell price for an item as a formatted FText.
     * e.g. "75 g" — useful for Blueprint text bindings in the detail popup.
     * Returns "0 g" until Phase 48 DataTable integration provides real values.
     *
     * @param BaseValue  Item's BaseGoldValue.
     */
    UFUNCTION(BlueprintPure, Category = "Trade")
    FText GetFettlewickSellPriceText(int32 BaseValue) const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired after OpenShop() populates NewThisVisitIDs.
     * Blueprint uses this list to call SetNewThisVisit(true) on the matching slot
     * widgets and optionally shows a "New stock available!" banner at the top.
     *
     * @param NewItems  Item IDs that are new to Fettlewick's stock this visit.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Trade")
    void OnNewThisVisitStockAvailable(const TArray<FName>& NewItems);


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Item IDs from ShopkeeperComponent::SecretStockIDs at the time OpenShop()
     * was called. These are Fettlewick's unique rotating items for this chapter visit.
     * Populated once per OpenShop call — does not update mid-session.
     */
    TSet<FName> NewThisVisitIDs;
};
