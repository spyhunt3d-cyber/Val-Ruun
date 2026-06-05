#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"                // EVEquipmentSlot

/**
 * VAllArmorData.h
 *
 * Static const definitions for every piece of body armor in Valdruun.
 * Accessories are defined in VAllAccessoriesData.h.
 *
 * USAGE
 * ──────
 * • Content Browser armor assets must be named: DA_Armor_<ArmorID>
 *   e.g. DA_Armor_IronBrigandine, DA_Armor_ResonantCitadelArmor
 * • All FName IDs in VArmorIDs exactly match the ItemID field in each UVArmorData asset.
 * • VDataRegistry::GetArmor(VArmorIDs::IronBrigandine) is the correct lookup pattern.
 *
 * GDD references:
 *   §5.2 — Equipment Slots (Armor slot)
 *   §8.2 — Economy (item tier pricing scale)
 *   §9   — Kingdom-themed gear
 *
 * ARMOR TIERS (matching weapon tiers for consistent chapter progression):
 *   Iron        — Chapter 1  (Firstaria / Traderna / Selmyra)
 *   Bronze      — Chapter 2  (Maren / Rimvael / Aethori)
 *   Silver      — Chapter 3  (Embral / Noxvael / Ferakhul)
 *   Gold        — Chapter 4
 *   Resonant    — Chapter 5  (Durmghal / Lúmaveth endgame)
 *   Null-forged — Chapter 6  (post-Seraphveil, NG+ accessible)
 *
 * ARMOR WEIGHT CLASSES:
 *   Heavy  — High DEF, zero SPD bonus. Warriors and Wardens.
 *   Medium — Balanced DEF + SPD. Rogues and Trackers.
 *   Light  — Low DEF, high SPD and RES. Mages and Channelers.
 *
 * SECTIONS
 * ─────────
 * 1. FVArmorDef  — POD struct matching UVArmorData fields
 * 2. VArmorIDs   — FName ID constants
 * 3. VArmorDefs  — default-value instances, one per armor piece
 */


// =============================================================================
// 1. ARMOR DEFINITION POD STRUCT
// =============================================================================

/**
 * FVArmorDef
 *
 * Plain-old-data mirror of UVArmorData for use as compile-time constants.
 * Does NOT replace UVArmorData — it documents the expected default values
 * that should match each Content Browser DataAsset.
 *
 * Fields match UVArmorData 1:1 (stat fields only — display assets are editor-assigned).
 * The ValidSlot for all entries in VArmorDefs is EVEquipmentSlot::Armor.
 * Accessories live in VAllAccessoriesData.h with EVEquipmentSlot::Accessory.
 */
struct FVArmorDef
{
    FName  ItemID;                                   // Cross-reference to VItemData entry
    float  DEFBonus          = 0.0f;                 // Flat DEF bonus
    float  RESBonus          = 0.0f;                 // Flat RES bonus
    float  SPDBonus          = 0.0f;                 // Flat SPD bonus (0 for heavy armor)
    float  ATKBonus          = 0.0f;                 // Flat ATK bonus (rare on armor)
    float  MAGBonus          = 0.0f;                 // Flat MAG bonus (rare on armor)
    float  MaxHPBonus        = 0.0f;                 // Flat MaxHP bonus
    float  MaxMPBonus        = 0.0f;                 // Flat MaxMP bonus
    int32  RequiredLevel     = 1;                    // Minimum level to equip
    int32  MaxEnchantSlots   = 1;                    // 0 = cannot be enchanted
    int32  GoldValue         = 0;                    // Sell price (buy = ×2)
};


// =============================================================================
// 2. ARMOR ID CONSTANTS
// =============================================================================

/**
 * VArmorIDs
 *
 * One FName constant per armor piece. Use these at every call site instead of
 * raw string literals so a typo becomes a compile error.
 *
 * Naming: <Tier><Name><Weight> — e.g. IronBrigandine, BronzeCuirass, SilverRobes.
 * Kingdom-flavored armor: <Kingdom><Description> — e.g. RimvaelFrostplate.
 */
namespace VArmorIDs
{
    // ─── HEAVY ARMOR — High DEF, zero SPD. Warriors, Wardens. ────────────────

    /** Iron-tier heavy armor. Prologue / Chapter 1 warrior starting gear. */
    inline const FName IronBrigandine           = TEXT("IronBrigandine");

    /** Bronze-tier heavy armor. Chapter 2 purchase from Rimvael forges. */
    inline const FName BronzeBreastplate        = TEXT("BronzeBreastplate");

    /** Silver-tier heavy plate. Chapter 3 Embral or Durmghal forges. */
    inline const FName SilverFullplate          = TEXT("SilverFullplate");

    /** Gold-tier sentinel plate. Chapter 4 master crafters only. */
    inline const FName GoldSentinelPlate        = TEXT("GoldSentinelPlate");

    /**
     * Resonant-tier heavy plate, woven with ley-line channels.
     * 2 enchantment slots — designed for late-game customization.
     */
    inline const FName ResonantCitadelArmor     = TEXT("ResonantCitadelArmor");

    /**
     * Null-forged heavy armor — Chapter 6 / NG+ tier.
     * Resists Nullrift Stack accumulation (GDD § Null Anchor area encounters).
     * 3 enchantment slots.
     */
    inline const FName NullforgedEternalArmor   = TEXT("NullforgedEternalArmor");


    // ─── MEDIUM ARMOR — Balanced DEF + SPD. Rogues, Trackers, Companions. ───

    /** Iron-tier medium armor. Chapter 1 shop stock. */
    inline const FName IronRingmail             = TEXT("IronRingmail");

    /** Bronze-tier cuirass. Chapter 2 standard armor. */
    inline const FName BronzeCuirass            = TEXT("BronzeCuirass");

    /** Silver-tier scale mail. Chapter 3 mid-game upgrade. */
    inline const FName SilverScalemail          = TEXT("SilverScalemail");

    /** Gold-tier masterwork mail. Chapter 4 best medium armor. */
    inline const FName GoldMastermail           = TEXT("GoldMastermail");

    /**
     * Resonant-tier aegis mail — enchanted with protective sigils.
     * 2 enchantment slots. Balanced between all stat categories.
     */
    inline const FName ResonantAegismail        = TEXT("ResonantAegismail");

    /**
     * Null-forged mirrormail — reflects Null-element attacks at reduced power.
     * 3 enchantment slots. Endgame medium armor.
     */
    inline const FName NullforgedMirrormail     = TEXT("NullforgedMirrormail");


    // ─── LIGHT ARMOR — High SPD + RES. Mages, Channelers, Seers. ────────────

    /** Iron-tier wanderer clothes. Chapter 1 starter light armor. */
    inline const FName WanderersCloths          = TEXT("WanderersCloths");

    /** Bronze-tier adept robes. Chapter 2 mage upgrade. */
    inline const FName AdeptRobes               = TEXT("AdeptRobes");

    /** Silver-tier seer vestments. Chapter 3 mid-game mage armor. */
    inline const FName SeersVestments           = TEXT("SeersVestments");

    /** Gold-tier arcane robes. Chapter 4 high-tier mage armor. */
    inline const FName ArcaneRobes              = TEXT("ArcaneRobes");

    /**
     * Resonant-tier mystic vestments — ley-thread weave, channels MAG growth.
     * Adds small MAGBonus (rare for light armor). 2 enchantment slots.
     */
    inline const FName ResonantMysticVestments  = TEXT("ResonantMysticVestments");

    /**
     * Null-forged void robes — woven from Seraphveil-adjacent ley material.
     * Highest RES in the game. 3 enchantment slots. NG+ tier.
     */
    inline const FName NullforgedVoidRobes      = TEXT("NullforgedVoidRobes");


    // ─── KINGDOM-FLAVORED ARMOR ───────────────────────────────────────────────

    /**
     * Rimvael glacier-steel plate — Ice-kingdom heavy armor (Chapter 2–3).
     * Crafted from glacial crystal. Provides Ice elemental resistance as RES.
     */
    inline const FName RimvaelFrostplate        = TEXT("RimvaelFrostplate");

    /**
     * Embral forge-iron heavy plate — Fire-kingdom Chapter 3 heavy armor.
     * Smelted at the Scorchwall. High DEF with notable RES to fire damage.
     */
    inline const FName EmbralforgePlate         = TEXT("EmbralforgePlate");

    /**
     * Maren tidal mail — Water-kingdom medium armor (Chapter 2).
     * Tidecrystal-reinforced links. Popular among Maren Harbor guards.
     */
    inline const FName MarenTidalmail           = TEXT("MarenTidalmail");

    /**
     * Durmghal deep-iron cuirass — Earth-kingdom heavy armor (Chapter 3).
     * Forged in the Deepring. Extremely dense; no SPD penalty in this tier
     * because Durmghal smiths carve flex-channels into the metal.
     */
    inline const FName DurmghalDeepironskin     = TEXT("DurmghalDeepironskin");

    /**
     * Lúmaveth dawn-weave robes — Light-kingdom mage armor (Chapter 4).
     * Moonveil-silk threaded with fae light. Highest RES in the Gold tier.
     */
    inline const FName LumavethDawnweave        = TEXT("LumavethDawnweave");

    /**
     * Noxvael shadowleathers — Shadow-kingdom light armor (Chapter 3).
     * Treated with shadow essence. High SPD and moderate RES.
     */
    inline const FName NoxvaelShadowleathers    = TEXT("NoxvaelShadowleathers");

    /**
     * Ferakhul warbeast-hide cuirass — Earth-kingdom medium armor (Chapter 4).
     * Made from predator hides. High DEF with surprisingly good SPD.
     */
    inline const FName FerakhulWarbeasthide     = TEXT("FerakhulWarbeasthide");

    /**
     * Aethori storm-weave vestments — Air-kingdom light armor (Chapter 3).
     * Lightweight aerial-silk construction. Highest SPD in the Silver tier.
     */
    inline const FName AethoriStormweave        = TEXT("AethoriStormweave");

    /**
     * Selmyra veil-cloths — starting armor sold in Firstaria (Chapter 1).
     * Lighter than WanderersCloths but with slightly better RES.
     * Traditionally worn by Selmyran acolytes.
     */
    inline const FName SelmyraVeilcloths        = TEXT("SelmyraVeilcloths");

    /**
     * Traderna guard mail — Iron-tier city guard medium armor (Chapter 1).
     * Standard issue for Traderna city guards; sold at the Iron Exchange.
     */
    inline const FName TradernaGuardmail        = TEXT("TradernaGuardmail");


    // ─── SPECIAL / NAMED ARMOR ───────────────────────────────────────────────

    /**
     * Vethran restoration suit — unique Resonant-tier artifact (Chapter 5).
     * Recovered from Vethran ruins. Self-repairs small amounts of DEF each rest.
     * 3 enchantment slots. Requires lore investigation quest before purchase.
     */
    inline const FName VethranRestorationSuit   = TEXT("VethranRestorationSuit");

    /**
     * Archon-bound plate — unique Null-forged endgame armor (Chapter 6 / NG+).
     * Forged using material from a destroyed Null Anchor. Highest DEF in the game.
     * 3 enchantment slots. VDataRegistry key item — only one exists in the game.
     */
    inline const FName ArchonboundArmor         = TEXT("ArchonboundArmor");

    /**
     * Channeler's battle-robe — Silver-tier hybrid caster/fighter armor.
     * Used by the Mirrorclad and Bloodrite classes. High RES + small MAGBonus.
     * 1 enchantment slot.
     */
    inline const FName ChannelerRobes           = TEXT("ChannelerRobes");

} // namespace VArmorIDs


// =============================================================================
// 3. ARMOR DEFAULT-VALUE DEFINITIONS
// =============================================================================

/**
 * VArmorDefs
 *
 * One FVArmorDef per armor piece. These are the expected field values for each
 * Content Browser DataAsset. VDataRegistry validates loaded assets against
 * these defaults during startup.
 *
 * Gold values follow GDD §8.2 economy scale (sell / buy = ×2):
 *   Iron tier:       40–80g sell
 *   Bronze tier:     80–150g sell
 *   Silver tier:     150–280g sell
 *   Gold tier:       280–500g sell
 *   Resonant tier:   500–900g sell
 *   Null-forged:     900–1500g sell
 *   Kingdom-flavored: priced between adjacent tiers
 *
 * Stat baseline guide (Chapter 1 Normal, from Phase 92 stat budgets):
 *   Heavy DEF target:  Iron=8, Bronze=14, Silver=22, Gold=34, Resonant=48, NF=65
 *   Medium DEF target: Iron=5, Bronze=10, Silver=16, Gold=26, Resonant=38, NF=52
 *   Light DEF target:  Iron=3, Bronze=6,  Silver=10, Gold=16, Resonant=24, NF=32
 *
 * FVArmorDef fields: { ItemID, DEF, RES, SPD, ATK, MAG, MaxHP, MaxMP, Lv, Slots, Gold }
 */
namespace VArmorDefs
{
    // ─── HEAVY ARMOR ─────────────────────────────────────────────────────────

    /** Ch.1 heavy armor. Sell: 45g. Buy: 90g. */
    inline const FVArmorDef IronBrigandine        = { VArmorIDs::IronBrigandine,        8,  3, 0, 0, 0,  0,  0,  1, 1,  45 };

    /** Ch.2 heavy armor. Sell: 90g. Buy: 180g. */
    inline const FVArmorDef BronzeBreastplate     = { VArmorIDs::BronzeBreastplate,    14,  5, 0, 0, 0,  0,  0,  8, 1,  90 };

    /** Ch.3 heavy plate. Sell: 160g. Buy: 320g. */
    inline const FVArmorDef SilverFullplate       = { VArmorIDs::SilverFullplate,      22,  8, 0, 0, 0,  0,  0, 15, 1, 160 };

    /** Ch.4 sentinel plate. Sell: 300g. Buy: 600g. */
    inline const FVArmorDef GoldSentinelPlate     = { VArmorIDs::GoldSentinelPlate,    34, 12, 0, 0, 0,  0,  0, 22, 2, 300 };

    /** Ch.5 Resonant plate. Sell: 600g. Buy: 1200g. Crafted via Resonant Ore recipe. */
    inline const FVArmorDef ResonantCitadelArmor  = { VArmorIDs::ResonantCitadelArmor, 48, 18, 0, 0, 0,  0,  0, 30, 2, 600 };

    /** Ch.6 / NG+ Null-forged plate. Sell: 1200g. Buy: 2400g. MaxHP bonus from Null material. */
    inline const FVArmorDef NullforgedEternalArmor = { VArmorIDs::NullforgedEternalArmor, 65, 25, 0, 0, 0, 80, 0, 40, 3, 1200 };


    // ─── MEDIUM ARMOR ────────────────────────────────────────────────────────

    /** Ch.1 medium armor. Sell: 30g. Buy: 60g. */
    inline const FVArmorDef IronRingmail          = { VArmorIDs::IronRingmail,          5,  2, 2, 0, 0,  0,  0,  1, 1,  30 };

    /** Ch.2 cuirass. Sell: 75g. Buy: 150g. */
    inline const FVArmorDef BronzeCuirass         = { VArmorIDs::BronzeCuirass,        10,  4, 3, 0, 0,  0,  0,  8, 1,  75 };

    /** Ch.3 scale mail. Sell: 140g. Buy: 280g. */
    inline const FVArmorDef SilverScalemail       = { VArmorIDs::SilverScalemail,      16,  6, 4, 0, 0,  0,  0, 15, 1, 140 };

    /** Ch.4 masterwork mail. Sell: 275g. Buy: 550g. */
    inline const FVArmorDef GoldMastermail        = { VArmorIDs::GoldMastermail,       26,  9, 5, 0, 0,  0,  0, 22, 2, 275 };

    /** Ch.5 Resonant mail. Sell: 550g. Buy: 1100g. */
    inline const FVArmorDef ResonantAegismail     = { VArmorIDs::ResonantAegismail,    38, 14, 7, 0, 0,  0,  0, 30, 2, 550 };

    /** Ch.6 / NG+ Null-forged mail. Sell: 1100g. Buy: 2200g. */
    inline const FVArmorDef NullforgedMirrormail  = { VArmorIDs::NullforgedMirrormail, 52, 20, 8, 0, 0,  0,  0, 40, 3, 1100 };


    // ─── LIGHT ARMOR ─────────────────────────────────────────────────────────

    /** Ch.1 wanderer clothes. Sell: 20g. Buy: 40g. High SPD for early-game mages. */
    inline const FVArmorDef WanderersCloths       = { VArmorIDs::WanderersCloths,       3,  4,  5, 0, 0,  0,  0,  1, 1,  20 };

    /** Ch.2 adept robes. Sell: 60g. Buy: 120g. */
    inline const FVArmorDef AdeptRobes            = { VArmorIDs::AdeptRobes,             6,  7,  6, 0, 0,  0,  0,  8, 1,  60 };

    /** Ch.3 seer vestments. Sell: 120g. Buy: 240g. */
    inline const FVArmorDef SeersVestments        = { VArmorIDs::SeersVestments,        10, 12,  8, 0, 0,  0,  0, 15, 1, 120 };

    /** Ch.4 arcane robes. Sell: 240g. Buy: 480g. */
    inline const FVArmorDef ArcaneRobes           = { VArmorIDs::ArcaneRobes,           16, 18, 10, 0, 0,  0,  0, 22, 2, 240 };

    /**
     * Ch.5 Resonant vestments. Sell: 500g. Buy: 1000g.
     * Unique: provides small MAGBonus (+8) in addition to standard light-armor stats.
     */
    inline const FVArmorDef ResonantMysticVestments = { VArmorIDs::ResonantMysticVestments, 24, 26, 12, 0, 8, 0, 30, 30, 2, 500 };

    /**
     * Ch.6 / NG+ void robes. Sell: 1000g. Buy: 2000g.
     * Highest RES in the game. Provides MaxMPBonus (+50) from Seraphveil material.
     */
    inline const FVArmorDef NullforgedVoidRobes   = { VArmorIDs::NullforgedVoidRobes,   32, 35, 14, 0,12,  0, 50, 40, 3, 1000 };


    // ─── KINGDOM-FLAVORED ARMOR ───────────────────────────────────────────────
    //
    // Priced between adjacent standard tiers. Chapter range noted per piece.
    // FVArmorDef fields: { ItemID, DEF, RES, SPD, ATK, MAG, MaxHP, MaxMP, Lv, Slots, Gold }

    /** Ch.2-3 Ice-kingdom heavy. Rimvael glacial-steel. Sell: 120g. */
    inline const FVArmorDef RimvaelFrostplate     = { VArmorIDs::RimvaelFrostplate,    18, 10, 0, 0, 0, 0, 0, 12, 1, 120 };

    /** Ch.3 Fire-kingdom heavy. Embral forge-iron. Sell: 170g. */
    inline const FVArmorDef EmbralforgePlate      = { VArmorIDs::EmbralforgePlate,     24, 15, 0, 0, 0, 0, 0, 17, 1, 170 };

    /** Ch.2 Water-kingdom medium. Maren tidecrystal mail. Sell: 80g. */
    inline const FVArmorDef MarenTidalmail        = { VArmorIDs::MarenTidalmail,       12,  8, 4, 0, 0, 0, 0, 10, 1,  80 };

    /** Ch.3 Earth-kingdom heavy. Durmghal deep-iron. Sell: 150g. */
    inline const FVArmorDef DurmghalDeepironskin  = { VArmorIDs::DurmghalDeepironskin, 20,  6, 2, 0, 0, 0, 0, 18, 1, 150 };

    /** Ch.4 Light-kingdom mage robes. Lúmaveth dawn-weave. Sell: 200g. High RES. */
    inline const FVArmorDef LumavethDawnweave     = { VArmorIDs::LumavethDawnweave,    12, 22,12, 0, 0, 0, 0, 20, 1, 200 };

    /** Ch.3 Shadow-kingdom light armor. Noxvael shadow-essence treated. Sell: 130g. */
    inline const FVArmorDef NoxvaelShadowleathers = { VArmorIDs::NoxvaelShadowleathers,14, 10, 9, 0, 0, 0, 0, 16, 1, 130 };

    /** Ch.4 Earth-kingdom medium. Ferakhul predator hide. Sell: 260g. */
    inline const FVArmorDef FerakhulWarbeasthide  = { VArmorIDs::FerakhulWarbeasthide, 28,  8, 6, 0, 0, 0, 0, 24, 1, 260 };

    /** Ch.3 Air-kingdom light armor. Aethori storm-silk weave. Sell: 110g. Highest Ch.3 SPD. */
    inline const FVArmorDef AethoriStormweave     = { VArmorIDs::AethoriStormweave,     8, 14,14, 0, 0, 0, 0, 14, 1, 110 };

    /** Ch.1 Selmyra acolyte vestments. Sell: 15g. Slightly better RES than WanderersCloths. */
    inline const FVArmorDef SelmyraVeilcloths     = { VArmorIDs::SelmyraVeilcloths,     4,  5, 6, 0, 0, 0, 0,  3, 0,  15 };

    /** Ch.1 Traderna guard mail. Sell: 35g. Standard city guard issue. */
    inline const FVArmorDef TradernaGuardmail     = { VArmorIDs::TradernaGuardmail,      6,  3, 3, 0, 0, 0, 0,  4, 1,  35 };


    // ─── SPECIAL / NAMED ARMOR ────────────────────────────────────────────────

    /**
     * Vethran restoration suit. Unique Resonant-tier (Ch.5). Sell: 800g.
     * MaxHP bonus from Vethran self-repair material.
     * 3 enchantment slots.
     */
    inline const FVArmorDef VethranRestorationSuit = { VArmorIDs::VethranRestorationSuit, 45, 20, 10, 0, 0, 60, 0, 35, 3, 800 };

    /**
     * Archon-bound plate. Unique Null-forged (Ch.6/NG+). Sell: 2000g.
     * Highest DEF in the game. Large MaxHP bonus from Null Anchor material.
     * 3 enchantment slots. Drop from specific Archon rematch (NG+ only).
     */
    inline const FVArmorDef ArchonboundArmor       = { VArmorIDs::ArchonboundArmor,       70, 30, 5, 0, 0,120, 0, 45, 3, 2000 };

    /**
     * Channeler's battle-robe. Silver-tier hybrid (Ch.3). Sell: 145g.
     * Unusual combination of decent DEF + SPD + MAGBonus.
     * Used by Mirrorclad and Bloodrite classes.
     * 1 enchantment slot.
     */
    inline const FVArmorDef ChannelerRobes         = { VArmorIDs::ChannelerRobes,          8, 15,  7, 0,10,  0, 20, 15, 1, 145 };

} // namespace VArmorDefs
