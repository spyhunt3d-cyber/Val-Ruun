#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VItemData.generated.h"

/**
 * Item classification. Determines how VInventoryComponent stores it and
 * how VShopWidget and the inventory screen display it.
 */
UENUM(BlueprintType)
enum class EVItemType : uint8
{
    /** Consumables used in combat or from inventory (Antidote Salve, Clearstone, etc.) */
    Consumable  UMETA(DisplayName = "Consumable"),

    /** Plot-critical items — cannot be sold, discarded, or stacked (Kael's Ember, Resonance Discs) */
    KeyItem     UMETA(DisplayName = "Key Item"),

    /** Raw crafting ingredients and upgrade materials (Nullite Shard, Ironblood Ore, etc.) */
    Material    UMETA(DisplayName = "Material"),

    /** Wearable gear (armour, accessories) that occupies equipment slots */
    Equipment   UMETA(DisplayName = "Equipment"),

    /** Weapons — managed separately by VInventoryComponent via VWeaponData */
    Weapon      UMETA(DisplayName = "Weapon"),

    /** Readable books, letters, and lore scrolls — no use effect, journal-only */
    Lore        UMETA(DisplayName = "Lore Item")
};

/**
 * UVItemData
 *
 * A DataAsset that defines one item in Valdruun.
 * Create one DataAsset per item in the Content Browser
 * (e.g. DA_Item_AntidoteSalve, DA_Item_KaelsEmber).
 *
 * PURE DATA — NO LOGIC
 * ─────────────────────
 * UVItemData never executes item effects. It describes WHAT the item is.
 * Effect application (healing, status clear, etc.) is resolved by the
 * system that processes the use action (combat component, overworld use, etc.).
 *
 * STACKING
 * ─────────
 * Consumables and Materials are stackable (bIsStackable = true).
 * Key Items are never stackable. Equipment and Weapons are never stackable.
 * VInventoryComponent::AddItem() respects MaxStackSize.
 *
 * SALE VALUE
 * ───────────
 * GoldValue is the shop sale price (player sells to shop).
 * Shop buy price = GoldValue × 2 (standard markup) — applied by shop logic, not here.
 * Key items have GoldValue = 0 and bCanBeSold = false.
 *
 * GDD reference:       § 8.1 — Economy (currencies and item economy)
 * ARCHITECTURE.md ref: § 6 — VItemData
 */
UCLASS(BlueprintType)
class VGAME_API UVItemData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier used as the key in VInventoryComponent's item stack map.
     * Convention: "ItemName_PascalCase" (e.g. "AntidoteSalve", "KaelsEmber")
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName ItemID;

    /** Display name shown in inventory and shop screens. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /** Flavor description shown on item tooltip. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
              meta = (MultiLine = true))
    FText Description;

    /** What category this item belongs to — determines storage and display rules. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVItemType ItemType = EVItemType::Consumable;


    // ─────────────────────────────────────────────────────────────────────
    // STACKING & INVENTORY RULES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Whether multiple copies can stack in one inventory slot.
     * Always false for KeyItem, Equipment, and Weapon types.
     * Set true for Consumable and Material.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
    bool bIsStackable = true;

    /**
     * Maximum number of this item in a single stack.
     * Only meaningful when bIsStackable == true.
     * Default matches VGameConstants::DefaultMaxStackSize (99).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory",
              meta = (ClampMin = "1", EditCondition = "bIsStackable"))
    int32 MaxStackSize = 99;

    /**
     * If true, this item cannot be sold to any shop.
     * Always true for Key Items. Optionally true for quest-related materials.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
    bool bCanBeSold = true;

    /**
     * If true, this item cannot be discarded from the inventory menu.
     * Always true for Key Items to prevent accidental loss.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
    bool bCanBeDiscarded = true;


    // ─────────────────────────────────────────────────────────────────────
    // ECONOMY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Gold value when the player sells this item to a shop.
     * Shop buy price (player pays) is typically GoldValue × 2 — applied by shop logic.
     * Key Items must have GoldValue = 0.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy",
              meta = (ClampMin = "0"))
    int32 GoldValue = 0;

    /**
     * Unveiled Marks value when sold at Black Market tier shops.
     * 0 for items with no Unveiled worth. Non-zero only for rare Null-related materials.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy",
              meta = (ClampMin = "0"))
    int32 UnveiledMarksValue = 0;


    // ─────────────────────────────────────────────────────────────────────
    // CRAFTING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if this item can be used as a crafting ingredient.
     * Only meaningful for Material and some Consumable items.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
    bool bIsCraftingIngredient = false;


    // ─────────────────────────────────────────────────────────────────────
    // LORE / READABLE (Phase 81)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * If true, this lore item can be opened in the parchment reader widget.
     * Only meaningful when ItemType == EVItemType::Lore.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
              meta = (EditCondition = "ItemType == EVItemType::Lore"))
    bool bIsReadable = false;

    /**
     * Title shown at the top of the parchment reader (e.g., "The Kethbound Chronicles").
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
              meta = (EditCondition = "bIsReadable", MultiLine = true))
    FText ReadableTitle;

    /**
     * Author line shown below the title (e.g., "Scribed by Elder Cael, Year of the First Rift").
     * Leave empty to hide the author row.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
              meta = (EditCondition = "bIsReadable"))
    FText ReadableAuthor;

    /**
     * Body text for page 1. For single-page lore items this is the entire content.
     * Use AdditionalPages for multi-page documents (PageCount > 1).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
              meta = (EditCondition = "bIsReadable", MultiLine = true))
    FText ReadableContent;

    /**
     * Total page count displayed in the reader footer ("Page 1 / N").
     * Must equal AdditionalPages.Num() + 1. Editor validates at save time.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
              meta = (EditCondition = "bIsReadable", ClampMin = 1, ClampMax = 20))
    int32 PageCount = 1;

    /**
     * Pages 2 through PageCount. Index 0 = page 2, Index 1 = page 3, etc.
     * Leave empty for single-page lore items.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
              meta = (EditCondition = "bIsReadable"))
    TArray<FText> AdditionalPages;
};
