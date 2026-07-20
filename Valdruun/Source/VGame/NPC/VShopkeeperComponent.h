#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"    // EVShopTier, EVStandingLevel
#include "VShopkeeperComponent.generated.h"

// Forward declarations — full includes in .cpp.
class UVInventoryComponent;
class UVItemData;
class UVCityStanding;
class UVDifficultySubsystem;
class UVUnveiledRankManager;


// =============================================================================
// SHOP TRANSACTION DELEGATES
// =============================================================================

/**
 * Broadcast when a purchase succeeds. Carries ItemID and quantity bought.
 * VInventoryWidget or a future ShopWidget binds to this to refresh the display.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnItemSold, FName, ItemID, int32, Quantity);

/**
 * Broadcast when the player sells an item back to the shop.
 * Carries ItemID, quantity, and gold received.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnItemBoughtBack, FName, ItemID, int32, Quantity, int32, GoldReceived);


// =============================================================================
// SHOPKEEPER COMPONENT
// =============================================================================

/**
 * UVShopkeeperComponent
 *
 * An ActorComponent that turns an AVNPCCharacter into a shop.
 * Attached to Shopkeeper, Blacksmith, Alchemist, Runesoul, and Fettlewick NPCs
 * by their Blueprint subclasses.
 *
 * PRICE FORMULA
 * ─────────────
 * SellPrice (what player pays) = ItemData->BaseGoldValue × StandingMultiplier
 *   StandingMultiplier: Exiled=-1(blocked), Suspicious=1.20, Neutral/Known=1.00,
 *                       Honored=0.90, Revered=0.80
 *   (Exact multipliers from VCityStanding::GetShopPriceMultiplier)
 *
 * Fettlewick applies FettlewickPricePremium (1.20×) on top of the standing
 * multiplier — handled by AVTravelingMerchant::CalculateSellPrice() override.
 *
 * BuyBackPrice (what player receives when selling):
 *   = ItemData->BaseGoldValue × 0.50 (50% resale — GDD § 8.2)
 *   Standing does NOT affect buyback price.
 *
 * SHOP OPEN HOURS
 * ───────────────
 * bShopOpen is managed by AVNPCCharacter::UpdateScheduledLocation().
 * Night zone → bShopOpen = false. Dawn/Day/Dusk → bShopOpen = true.
 * SellToPlayer() returns false (with a prompt) when bShopOpen = false.
 *
 * SECRET STOCK
 * ─────────────
 * If the player is Revered in the NPC's home city, GetFilteredInventory()
 * includes the Resonant tier items from SecretStock. Standard inventory
 * is always included if standing is not Exiled.
 *
 * BLACK MARKET (Phase 87)
 * ────────────────────────
 * If the player holds EVUnveiledRank::BlackMark in The Unveiled guild,
 * GetFilteredInventory() additionally includes BlackMarketStockIDs.
 * This check is independent of city standing — a Black Mark operative
 * may access Black Market goods even in a city where they are only Neutral.
 * Assign BlackMarketStockIDs in the editor only on designated Black Market
 * shopkeepers; leave empty on all standard shops.
 *
 * STOCK REFRESH
 * ─────────────
 * Stock does not currently auto-refresh. VNPCManager::HandleChapterTransition()
 * can call RefreshStock() on all shopkeepers after a chapter change.
 * The "items sold" list is session-only — shops restock when the save loads.
 *
 * GDD reference: § 8.2 — Economy, shop system
 * Phase 26 — NPC System
 */
UCLASS(ClassGroup = (NPC), meta = (BlueprintSpawnableComponent))
class VGAME_API UVShopkeeperComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVShopkeeperComponent();

    virtual void BeginPlay() override;


    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA
    // ─────────────────────────────────────────────────────────────────────

    /**
     * FName IDs of items in this shop's standard inventory.
     * These are DataTable row keys — looked up via VItemData DataTable at runtime.
     * Assign in the editor on the NPC Blueprint actor or the VNPCData asset.
     * GDD § 8.2 — "shop inventories are city-tier appropriate."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
    TArray<FName> StandardInventoryIDs;

    /**
     * Items only visible to Revered players.
     * These are the "secret stock" items mentioned in GDD § 8.2.
     * Leave empty for standard-tier shops.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
    TArray<FName> SecretStockIDs;

    /**
     * Items exclusively available to Black Mark operatives of The Unveiled.
     * Appended to the filtered inventory when the player holds
     * EVUnveiledRank::BlackMark (GDD § 8.1 — Black Market access).
     *
     * Leave empty on all non-Black-Market shopkeepers.
     * Assign in the editor on designated Black Market NPC Blueprints.
     * These items should NOT appear in SecretStockIDs — the two tiers are
     * separate: Revered = city secret stock, BlackMark = guild Black Market.
     *
     * Phase 87 — Black Market shop wiring.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
    TArray<FName> BlackMarketStockIDs;

    /**
     * The quality tier of this shop, used for future DataTable-driven stock.
     * Phase 48 will query DT_ShopInventory via ShopTier to populate stock.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
    EVShopTier ShopTier = EVShopTier::Bronze;

    /**
     * The city where this shop is located. Used to look up city standing.
     * Copied from NPCDataAsset->HomeCity in BeginPlay.
     * Can be overridden in the editor for shops placed outside their home city.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
    FName ShopCity;

    /**
     * True while the shop is open for business.
     * Set to false at Night and back to true at Dawn by AVNPCCharacter.
     * Prevents purchasing when the NPC is "closed."
     */
    UPROPERTY(BlueprintReadWrite, Category = "Shop")
    bool bShopOpen = true;


    // ─────────────────────────────────────────────────────────────────────
    // TRANSACTIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to sell an item to the player.
     * Checks: shop is open, player is not Exiled, player has enough gold,
     *         item is in the filtered inventory, quantity > 0.
     * On success: deducts gold from player's inventory, adds the item.
     * Broadcasts OnItemSold.
     *
     * @param ItemID     DataTable row key of the item to purchase.
     * @param Quantity   How many to buy (usually 1 for non-stackables).
     * @param PlayerInv  The player's VInventoryComponent (found on AVProtagonist).
     * @return           True if the transaction completed successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    bool SellToPlayer(FName ItemID, int32 Quantity, UVInventoryComponent* PlayerInv);

    /**
     * Attempt to buy an item back from the player (sell to shop).
     * Player receives 50% of the item's BaseGoldValue (GDD § 8.2).
     * Standing does NOT affect buyback price.
     * Checks: item exists in player inventory, quantity > 0.
     * On success: removes item from player inventory, adds gold.
     * Broadcasts OnItemBoughtBack.
     *
     * @param ItemID     DataTable row key of the item being sold back.
     * @param Quantity   How many the player is selling.
     * @param PlayerInv  The player's VInventoryComponent.
     * @return           True if the buyback completed successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    bool BuyFromPlayer(FName ItemID, int32 Quantity, UVInventoryComponent* PlayerInv);


    // ─────────────────────────────────────────────────────────────────────
    // PRICE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the gold price the player pays to buy the item.
     * Applies city standing discount/premium from VCityStanding.
     * Returns -1 if the player is Exiled (no access).
     *
     * @param ItemID     The item to price.
     * @param BaseValue  The item's BaseGoldValue (from VItemData).
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    int32 CalculateSellPrice(FName ItemID, int32 BaseValue) const;

    /**
     * Returns the gold the player receives when selling the item back.
     * Always 50% of BaseGoldValue — standing does not affect buyback.
     *
     * @param BaseValue  The item's BaseGoldValue.
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    int32 CalculateBuyBackPrice(int32 BaseValue) const;


    // ─────────────────────────────────────────────────────────────────────
    // INVENTORY QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the item IDs visible to the player in the current standing tier.
     * Exiled: returns empty array (no shop access at all).
     * Revered: includes SecretStockIDs in addition to StandardInventoryIDs.
     * All other standings: returns StandardInventoryIDs only.
     *
     * @param ShopCityID  The city where this shop is — drives standing lookup.
     */
    UFUNCTION(BlueprintPure, Category = "Shop")
    TArray<FName> GetFilteredInventory(FName InShopCity) const;

    /**
     * Replenish the shop's stock after a chapter transition (Phase 110).
     * If RotatingStockIDs is non-empty, shuffles the pool and picks
     * ShopRotatingStockDisplayCount entries into ActiveRotatingStock.
     * Call from BP_VFettlewickScheduler on chapter transition events or
     * from VGameFlowManager when the player reaches a new chapter.
     */
    UFUNCTION(BlueprintCallable, Category = "Shop")
    void RefreshStock();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Fires when a successful purchase is made. VShopWidget binds here. */
    UPROPERTY(BlueprintAssignable, Category = "Shop")
    FVOnItemSold OnItemSold;

    /** Fires when the player sells an item back. */
    UPROPERTY(BlueprintAssignable, Category = "Shop")
    FVOnItemBoughtBack OnItemBoughtBack;


private:

    /**
     * Cached reference to VCityStanding subsystem.
     * Set in BeginPlay. Used by CalculateSellPrice to look up multiplier.
     */
    UPROPERTY()
    TObjectPtr<UVCityStanding> CachedCityStanding = nullptr;

    /**
     * Cached reference to UVUnveiledRankManager subsystem.
     * Set in BeginPlay. Used by GetFilteredInventory to check BlackMark rank
     * before appending BlackMarketStockIDs.
     * Phase 87 — Black Market shop wiring.
     */
    UPROPERTY()
    TObjectPtr<UVUnveiledRankManager> CachedRankManager = nullptr;

    /**
     * Full pool of items eligible for the rotating stock slot (Phase 110).
     * RefreshStock() samples ShopRotatingStockDisplayCount entries from this pool
     * at random each chapter transition. Assign via the Details panel.
     * Empty by default — most shops have fixed stock only.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (AllowPrivateAccess = "true"))
    TArray<FName> RotatingStockIDs;

    /**
     * The subset of RotatingStockIDs currently active (filled by RefreshStock).
     * GetFilteredInventory() appends this to the standard inventory after the
     * standing-gated results so rotating items are visible like permanent stock.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Shop", meta = (AllowPrivateAccess = "true"))
    TArray<FName> ActiveRotatingStock;

    /**
     * Looks up the GoldValue of ItemID across item, weapon, and armor registries.
     * Returns 0 if the ID is not found or the DataRegistry is unavailable.
     * Used by SellToPlayer() and BuyFromPlayer() to replace the Phase 48 zero stubs.
     */
    int32 ResolveGoldValue(FName ItemID) const;
};
