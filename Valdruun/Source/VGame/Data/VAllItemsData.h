#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"             // EVItemType
#include "Items/VItemData.h"    // UVItemData field reference

/**
 * VAllItemsData.h
 *
 * Static const definitions for every item in Valdruun.
 * These definitions serve as the authoritative design reference and are used by
 * VDataRegistry to register and validate Content Browser DataAsset instances.
 *
 * USAGE
 * ──────
 * • Content Browser assets must be named: DA_Item_<ItemID>
 *   e.g. DA_Item_Hearthvial, DA_Item_KaelsEmber
 * • All FName IDs in VItemIDs exactly match the ItemID field in each UVItemData asset.
 * • VDataRegistry::GetItem(VItemIDs::Hearthvial) is the correct lookup pattern.
 *
 * GDD references:
 *   §8 — Economy (item costs, shop tiers)
 *   §19 — Crafting System (material definitions)
 *   §20 — Black Market stock (Nullward Tonic, Burst Tonic, etc.)
 *
 * SECTIONS
 * ─────────
 * 1. FVItemDef — lightweight POD struct matching UVItemData fields (no UObject overhead)
 * 2. VItemIDs  — FName ID constants (prevent typos at every call site)
 * 3. VItemDefs — default-value instances, one per item
 */


// =============================================================================
// 1. ITEM DEFINITION POD STRUCT
// =============================================================================

/**
 * FVItemDef
 *
 * Plain-old-data mirror of UVItemData for use as compile-time constants.
 * Does NOT replace UVItemData — it documents the expected default values
 * that should match each Content Browser DataAsset.
 *
 * Fields match UVItemData 1:1. See VItemData.h for field documentation.
 */
struct FVItemDef
{
    FName       ItemID;
    EVItemType  ItemType       = EVItemType::Consumable;
    bool        bIsStackable   = true;
    int32       MaxStackSize   = 99;
    bool        bCanBeSold     = true;
    bool        bCanBeDiscarded = true;
    int32       GoldValue      = 0;         // sell value (buy = GoldValue × 2 in shops)
    int32       UnveiledMarksValue = 0;     // non-zero only for Null-related items
    bool        bIsCraftingIngredient = false;
};


// =============================================================================
// 2. ITEM ID CONSTANTS
// =============================================================================

/**
 * VItemIDs
 *
 * One FName constant per item. Use these at every call site instead of
 * raw string literals so a typo becomes a compile error.
 *
 * Naming: PascalCase with no spaces (e.g. "AntidoteSalve", "KaelsEmber")
 */
namespace VItemIDs
{
    // ─── CONSUMABLES ──────────────────────────────────────────────────────────

    /** Restores 30% max HP to one party member. Prologue/Ch.1 staple. GDD §8.2 */
    inline const FName Hearthvial             = TEXT("Hearthvial");

    /** Restores 60% max HP to one party member. Available from Ch.2 onward. */
    inline const FName GreaterHearthvial      = TEXT("GreaterHearthvial");

    /** Restores 40% max MP to one party member. */
    inline const FName Spiritdraft            = TEXT("Spiritdraft");

    /** Revives a fallen party member at 30% HP. Cannot be stacked beyond 5. */
    inline const FName ReviveDust             = TEXT("ReviveDust");

    /** Cures Bleed, Poison, and Burn. GDD §3.6 status effect table. */
    inline const FName AntidoteSalve          = TEXT("AntidoteSalve");

    /** Cures Stun, Dizzy, Blind, and Slow. GDD §3.6 status effect table. */
    inline const FName Clearstone             = TEXT("Clearstone");

    /**
     * Removes 1 Nullrift Stack from one party member.
     * Available at Black Market from Bronze rank. GDD §20 Black Market stock.
     * Black Market price: 180 Unveiled Marks.
     */
    inline const FName NullwardTonic          = TEXT("NullwardTonic");

    /**
     * Removes ALL Nullrift Stacks from one party member.
     * Black Market exclusive — not sold at standard shops. GDD §20.
     * Black Market price: 400 Unveiled Marks.
     */
    inline const FName NullAntidote           = TEXT("NullAntidote");

    /** Grants +30% SPD to one party member for 3 turns. */
    inline const FName ElixirOfHaste          = TEXT("ElixirOfHaste");

    /** Guarantees escape from a non-boss overworld encounter. Cannot be used in dungeons. */
    inline const FName SmokeBomb              = TEXT("SmokeBomb");

    /** Grants +20% ATK to one party member for 3 turns. */
    inline const FName Whetstone              = TEXT("Whetstone");

    /** Restores 25% HP and 25% MP simultaneously to one party member. Found in Ley Beacon chests. */
    inline const FName LeyCrystalShard        = TEXT("LeyCrystalShard");

    /** Absorbs the next instance of damage to one party member (negates it entirely). Single use. */
    inline const FName EmergencyWard          = TEXT("EmergencyWard");

    /**
     * Instantly fills one party member's Burst Bar to 100.
     * Black Market exclusive. GDD §20. Black Market price: 120 Unveiled Marks.
     */
    inline const FName BurstTonic             = TEXT("BurstTonic");


    // ─── KEY ITEMS ────────────────────────────────────────────────────────────

    /**
     * Proof of Unveiled Network membership. Presented at Guild Posts to access
     * commissions above Iron tier. Cannot be sold or discarded. GDD §18.
     */
    inline const FName UnveiledSigil          = TEXT("UnveiledSigil");

    /**
     * Vethran-era artifact. Disrupts Nullrift in a small radius and activates
     * Resonance Magic interactions. Obtained at end of Quest 3. GDD §1 Vethran tech.
     */
    inline const FName ResonanceDisc          = TEXT("ResonanceDisc");

    /**
     * Vethran record-keeping device. Each of 31 Memory Stones contains a fragment
     * of the final 40 years of Vethran civilization. GDD §1 Vethran tech.
     */
    inline const FName MemoryStone            = TEXT("MemoryStone");

    /**
     * Opens Vethran-sealed doors and chambers found in dungeon zones.
     * Multiple copies may exist for different lock tiers.
     */
    inline const FName VethranKey             = TEXT("VethranKey");

    /**
     * Fragment of a Vethran Soul Shell — personal armor that merged with its wearer.
     * Lore item required for certain Resonance Disc interactions. GDD §1.
     */
    inline const FName SoulShellFragment      = TEXT("SoulShellFragment");

    /**
     * Fragment of a destroyed Null Anchor. One awarded after each of the 9 Anchors is
     * destroyed. All 9 are required to trigger the True Ending route. GDD §22 NG+.
     */
    inline const FName NullAnchorFragment     = TEXT("NullAnchorFragment");

    /**
     * Fettlewick the Traveling Merchant's calling card. Grants +10% trade-in value
     * when selling items to Fettlewick. GDD §20 Fettlewick.
     */
    inline const FName FettlewicksCard        = TEXT("FettlewicksCard");

    /**
     * True Ending key item. Dropped by Archon Kael after the specific True Ending
     * dialogue path in the Cinderhollow boss fight. Required for True Ending route.
     * GDD §22 True Ending requirements: "Kael's Ember + 2 companion Bond items + Noxvael dossier."
     */
    inline const FName KaelsEmber             = TEXT("KaelsEmber");

    /**
     * Letter from Elder Bram containing the location of the first Null Anchor.
     * Obtained at the end of Quest 3. Provides map marker for Quest 4.
     */
    inline const FName ElderBramsNote         = TEXT("ElderBramsNote");

    /**
     * Cassin's comprehensive intelligence dossier on Noxvael's covert
     * anti-Seraphveil operations. True Ending item — must be delivered to the
     * coalition, not to any single government. GDD §8 Noxvael, §22 True Ending.
     */
    inline const FName NoxvaelIntelligenceDossier = TEXT("NoxvaelIntelligenceDossier");

    /**
     * Forged Veilbound identity documents allowing the bearer to pass as a
     * Hollowed Creed convert. Black Market exclusive. GDD §20 Black Market.
     * Black Market price: 600 Unveiled Marks.
     */
    inline const FName VeilboundIDKit         = TEXT("VeilboundIDKit");


    // ─── CRAFTING MATERIALS ───────────────────────────────────────────────────

    /** Rimvael glacier formation — used in Ice-element weapon upgrades. GDD §19 materials. */
    inline const FName GlacialCrystal         = TEXT("GlacialCrystal");

    /** Embral volcanic mineral — core material for Fire-element forging. GDD §19. */
    inline const FName EmberStone             = TEXT("EmberStone");

    /** Dropped by Riftborn enemies — required for Nullrite-resistant crafting. GDD §19. */
    inline const FName RiftbornShard          = TEXT("RiftbornShard");

    /** Mined in Durmghal's deepest rings — key ingredient for Resonant-tier weapons. GDD §19. */
    inline const FName ResonantOre            = TEXT("ResonantOre");

    /** Lúmaveth fae-spun thread — used in Light-element enchantments. GDD §19. */
    inline const FName MoonveilSilk           = TEXT("MoonveilSilk");

    /** Distilled from Noxvael cavern fungi — Shadow-element crafting reagent. GDD §19. */
    inline const FName ShadowEssence          = TEXT("ShadowEssence");

    /** Maren tidal-reef crystal — Water-element weapon and armor component. GDD §19. */
    inline const FName Tidecrystal            = TEXT("Tidecrystal");

    /** Ferakhul predator fang — physical damage upgrade material. GDD §19. */
    inline const FName PrimalFang             = TEXT("PrimalFang");

    /**
     * Rare Seraphveil-adjacent drop. Null-resistant material used in
     * Nullhunter equipment and Null Anchor unlocking tools. GDD §19.
     */
    inline const FName NullriteShard          = TEXT("NullriteShard");

    /** Recovered from Vethran ruins — highest-tier forging material for endgame weapons. GDD §19. */
    inline const FName AncientPlate           = TEXT("AncientPlate");

} // namespace VItemIDs


// =============================================================================
// 3. ITEM DEFAULT-VALUE DEFINITIONS
// =============================================================================

/**
 * VItemDefs
 *
 * One FVItemDef per item. These are the expected field values for each
 * Content Browser DataAsset. VDataRegistry validates loaded assets against
 * these defaults during startup.
 *
 * Gold values follow GDD §8.2 economy scale:
 *   Prologue staples: 15–40g sell value
 *   Black Market exclusives: 60–200g sell value (if sold at all)
 *   Materials: 20–300g depending on rarity/chapter
 */
namespace VItemDefs
{
    // ─── CONSUMABLES ──────────────────────────────────────────────────────────

    /** 30% max HP restore. Sell: 15g. Buy: 30g. Prologue–Ch.1 shops. */
    inline constexpr FVItemDef Hearthvial           = { VItemIDs::Hearthvial,        EVItemType::Consumable, true,  99, true, true,  15,  0, false };

    /** 60% max HP restore. Sell: 40g. Buy: 80g. Ch.2+ shops. */
    inline constexpr FVItemDef GreaterHearthvial    = { VItemIDs::GreaterHearthvial, EVItemType::Consumable, true,  99, true, true,  40,  0, false };

    /** 40% max MP restore. Sell: 20g. Buy: 40g. */
    inline constexpr FVItemDef Spiritdraft          = { VItemIDs::Spiritdraft,       EVItemType::Consumable, true,  99, true, true,  20,  0, false };

    /** Revive at 30% HP. Sell: 50g. Buy: 100g. Stack limit 5. */
    inline constexpr FVItemDef ReviveDust           = { VItemIDs::ReviveDust,        EVItemType::Consumable, true,   5, true, true,  50,  0, false };

    /** Cures Bleed/Poison/Burn. Sell: 12g. Buy: 25g. */
    inline constexpr FVItemDef AntidoteSalve        = { VItemIDs::AntidoteSalve,     EVItemType::Consumable, true,  99, true, true,  12,  0, false };

    /** Cures Stun/Dizzy/Blind/Slow. Sell: 12g. Buy: 25g. */
    inline constexpr FVItemDef Clearstone           = { VItemIDs::Clearstone,        EVItemType::Consumable, true,  99, true, true,  12,  0, false };

    /**
     * Removes 1 Nullrift Stack. Cannot be bought in standard shops.
     * UM buy: 180. Standard sell: 60g if sold at shops (shops do not stock it).
     */
    inline constexpr FVItemDef NullwardTonic        = { VItemIDs::NullwardTonic,     EVItemType::Consumable, true,  20, true, true,  60, 90, false };

    /**
     * Removes ALL Nullrift Stacks. Black Market only.
     * UM buy: 400. Gold sell: 150g (sell value only — not restocked by shops).
     */
    inline constexpr FVItemDef NullAntidote         = { VItemIDs::NullAntidote,      EVItemType::Consumable, true,   5, true, true, 150,200, false };

    /** +30% SPD for 3 turns. Sell: 25g. Buy: 50g. */
    inline constexpr FVItemDef ElixirOfHaste        = { VItemIDs::ElixirOfHaste,     EVItemType::Consumable, true,  99, true, true,  25,  0, false };

    /** Guarantees combat escape. Sell: 18g. Buy: 35g. */
    inline constexpr FVItemDef SmokeBomb            = { VItemIDs::SmokeBomb,         EVItemType::Consumable, true,  99, true, true,  18,  0, false };

    /** +20% ATK for 3 turns. Sell: 20g. Buy: 40g. */
    inline constexpr FVItemDef Whetstone            = { VItemIDs::Whetstone,         EVItemType::Consumable, true,  99, true, true,  20,  0, false };

    /** 25% HP + 25% MP restore. Sell: 35g. Buy: 70g. Dungeon chest drops only. */
    inline constexpr FVItemDef LeyCrystalShard      = { VItemIDs::LeyCrystalShard,   EVItemType::Consumable, true,  30, true, true,  35,  0, false };

    /** Next damage instance negated. Sell: 45g. Buy: 90g. */
    inline constexpr FVItemDef EmergencyWard        = { VItemIDs::EmergencyWard,     EVItemType::Consumable, true,  20, true, true,  45,  0, false };

    /**
     * Fills Burst Bar to 100. Black Market only. UM buy: 120.
     * Gold sell: 50g (sell value only).
     */
    inline constexpr FVItemDef BurstTonic           = { VItemIDs::BurstTonic,        EVItemType::Consumable, true,  10, true, true,  50, 60, false };


    // ─── KEY ITEMS ────────────────────────────────────────────────────────────
    // All key items: bIsStackable=false, bCanBeSold=false, bCanBeDiscarded=false, GoldValue=0

    inline constexpr FVItemDef UnveiledSigil        = { VItemIDs::UnveiledSigil,     EVItemType::KeyItem, false, 1, false, false, 0, 0, false };
    inline constexpr FVItemDef ResonanceDisc        = { VItemIDs::ResonanceDisc,     EVItemType::KeyItem, false, 1, false, false, 0, 0, false };
    inline constexpr FVItemDef MemoryStone          = { VItemIDs::MemoryStone,       EVItemType::KeyItem, false, 1, false, false, 0, 0, false };
    inline constexpr FVItemDef VethranKey           = { VItemIDs::VethranKey,        EVItemType::KeyItem, false, 1, false, false, 0, 0, false };
    inline constexpr FVItemDef SoulShellFragment    = { VItemIDs::SoulShellFragment, EVItemType::KeyItem, false, 1, false, false, 0, 0, false };
    inline constexpr FVItemDef NullAnchorFragment   = { VItemIDs::NullAnchorFragment,EVItemType::KeyItem, false, 9, false, false, 0, 0, false }; // max 9 (one per Anchor)
    inline constexpr FVItemDef FettlewicksCard      = { VItemIDs::FettlewicksCard,   EVItemType::KeyItem, false, 1, false, false, 0, 0, false };
    inline constexpr FVItemDef KaelsEmber           = { VItemIDs::KaelsEmber,        EVItemType::KeyItem, false, 1, false, false, 0, 0, false };
    inline constexpr FVItemDef ElderBramsNote       = { VItemIDs::ElderBramsNote,    EVItemType::KeyItem, false, 1, false, false, 0, 0, false };
    inline constexpr FVItemDef NoxvaelIntelligenceDossier = { VItemIDs::NoxvaelIntelligenceDossier, EVItemType::KeyItem, false, 1, false, false, 0, 0, false };

    /**
     * Veilbound ID Kit — stackable up to 3 (one per mission that requires it).
     * bCanBeSold=false: Black Market items cannot be re-sold.
     */
    inline constexpr FVItemDef VeilboundIDKit       = { VItemIDs::VeilboundIDKit,    EVItemType::KeyItem, false, 3, false, false, 0, 300, false };


    // ─── CRAFTING MATERIALS ───────────────────────────────────────────────────
    // All materials: bIsStackable=true, bIsCraftingIngredient=true

    /** Rimvael Glacial Crystal. Sell: 30g. Buy: 60g. Ch.2+ Rimvael drops. */
    inline constexpr FVItemDef GlacialCrystal  = { VItemIDs::GlacialCrystal,  EVItemType::Material, true, 99, true, true, 30, 0, true };

    /** Embral Ember Stone. Sell: 30g. Buy: 60g. Ch.2+ Embral drops. */
    inline constexpr FVItemDef EmberStone      = { VItemIDs::EmberStone,      EVItemType::Material, true, 99, true, true, 30, 0, true };

    /** Riftborn enemy drop. Sell: 25g. Buy: 50g. Available from Ch.1. */
    inline constexpr FVItemDef RiftbornShard   = { VItemIDs::RiftbornShard,   EVItemType::Material, true, 99, true, true, 25, 0, true };

    /** Durmghal deep mine. Sell: 80g. Buy: 160g. Ch.3+ Durmghal content. */
    inline constexpr FVItemDef ResonantOre     = { VItemIDs::ResonantOre,     EVItemType::Material, true, 99, true, true, 80, 0, true };

    /** Lúmaveth silk. Sell: 50g. Buy: 100g. Ch.3+ Lúmaveth content. */
    inline constexpr FVItemDef MoonveilSilk    = { VItemIDs::MoonveilSilk,    EVItemType::Material, true, 99, true, true, 50, 0, true };

    /** Noxvael distillate. Sell: 45g. Buy: 90g. Ch.3+ Noxvael content. */
    inline constexpr FVItemDef ShadowEssence   = { VItemIDs::ShadowEssence,   EVItemType::Material, true, 99, true, true, 45, 0, true };

    /** Maren reef crystal. Sell: 35g. Buy: 70g. Ch.2+ Maren content. */
    inline constexpr FVItemDef Tidecrystal     = { VItemIDs::Tidecrystal,     EVItemType::Material, true, 99, true, true, 35, 0, true };

    /** Ferakhul predator fang. Sell: 40g. Buy: 80g. Ch.4+ Ferakhul content. */
    inline constexpr FVItemDef PrimalFang      = { VItemIDs::PrimalFang,      EVItemType::Material, true, 99, true, true, 40, 0, true };

    /**
     * Rare Seraphveil drop. Sell: 150g. Buy: 300g.
     * Also purchasable with 75 Unveiled Marks at select Black Market posts.
     */
    inline constexpr FVItemDef NullriteShard   = { VItemIDs::NullriteShard,   EVItemType::Material, true, 30, true, true, 150, 75, true };

    /** Vethran ruins drop. Sell: 250g. Buy: 500g. Ch.6+ endgame material. */
    inline constexpr FVItemDef AncientPlate    = { VItemIDs::AncientPlate,    EVItemType::Material, true, 20, true, true, 250, 0, true };

} // namespace VItemDefs
