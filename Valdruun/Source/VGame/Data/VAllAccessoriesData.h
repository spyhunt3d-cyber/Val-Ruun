#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"                // EVEquipmentSlot

/**
 * VAllAccessoriesData.h
 *
 * Static const definitions for every accessory (ring, amulet, talisman) in Valdruun.
 * Body armor definitions live in VAllArmorData.h.
 *
 * USAGE
 * ──────
 * • Content Browser accessory assets must be named: DA_Accessory_<AccessoryID>
 *   e.g. DA_Accessory_IronAmulet, DA_Accessory_LeylineAmber
 * • All FName IDs in VAccessoryIDs exactly match the ItemID field in each UVArmorData asset.
 * • VDataRegistry::GetAccessory(VAccessoryIDs::IronAmulet) is the correct lookup pattern.
 *
 * GDD references:
 *   §5.2 — Equipment Slots (Accessory slot — rings, amulets, talismans)
 *   §8.2 — Economy (accessory tier pricing)
 *
 * ACCESSORY DESIGN PHILOSOPHY
 * ─────────────────────────────
 * Accessories use the Accessory slot on UVArmorData (ValidSlot = EVEquipmentSlot::Accessory).
 * Unlike body armor, accessories primarily add:
 *   ATKBonus   — combat-focused accessories (BerserkerBand, StrengthBracelet)
 *   MAGBonus   — caster-focused accessories (ArcaneRing, LeylineAmber)
 *   MaxHPBonus — survivability accessories (GuardianTalisman, MarenCoralRing)
 *   MaxMPBonus — resource accessories (EtherBand, NullforgedFocusSeal)
 *   SPDBonus   — mobility accessories (SwiftnessBand, NullhuntersCrest)
 * Most accessories focus on 1–2 of these stats. A few higher-tier pieces
 * provide small bonuses across multiple categories.
 *
 * Body armor's DEF/RES/SPD fields stay at 0 for accessories (with rare exceptions).
 *
 * SECTIONS
 * ─────────
 * 1. FVAccessoryDef — POD struct for accessory data (re-uses stat field layout)
 * 2. VAccessoryIDs  — FName ID constants
 * 3. VAccessoryDefs — default-value instances, one per accessory
 */


// =============================================================================
// 1. ACCESSORY DEFINITION POD STRUCT
// =============================================================================

/**
 * FVAccessoryDef
 *
 * Plain-old-data mirror of the UVArmorData fields relevant to accessories.
 * All accessories have ValidSlot = EVEquipmentSlot::Accessory.
 *
 * Fields match UVArmorData stat fields (display assets are editor-assigned).
 * Note: DEFBonus / RESBonus / SPDBonus are included but typically 0 for accessories.
 */
struct FVAccessoryDef
{
    FName  ItemID;                   // Cross-reference to VItemData entry
    float  ATKBonus      = 0.0f;     // Flat ATK bonus (combat accessories)
    float  MAGBonus      = 0.0f;     // Flat MAG bonus (caster accessories)
    float  MaxHPBonus    = 0.0f;     // Flat MaxHP bonus (survival accessories)
    float  MaxMPBonus    = 0.0f;     // Flat MaxMP bonus (resource accessories)
    float  SPDBonus      = 0.0f;     // Flat SPD bonus (mobility accessories)
    float  DEFBonus      = 0.0f;     // Flat DEF bonus (defensive accessories — rare)
    float  RESBonus      = 0.0f;     // Flat RES bonus (resistance accessories — rare)
    int32  RequiredLevel = 1;        // Minimum level to equip
    int32  MaxEnchantSlots = 1;      // Enchantment slots (0 = not enchantable)
    int32  GoldValue     = 0;        // Sell price (buy = ×2)
};


// =============================================================================
// 2. ACCESSORY ID CONSTANTS
// =============================================================================

/**
 * VAccessoryIDs
 *
 * One FName constant per accessory. Use these instead of raw string literals.
 * Naming: descriptive type + material or function (e.g. IronAmulet, SwiftnessBand).
 */
namespace VAccessoryIDs
{
    // ─── SURVIVABILITY — MaxHP / MaxMP ────────────────────────────────────────

    /**
     * Iron Amulet — Chapter 1 starter survival accessory.
     * Small MaxHP boost for characters who need staying power early.
     */
    inline const FName IronAmulet               = TEXT("IronAmulet");

    /**
     * Guardian Talisman — Silver-tier MaxHP accessory.
     * Used by Wardens and tanks who need HP headroom for multi-hit encounters.
     */
    inline const FName GuardianTalisman         = TEXT("GuardianTalisman");

    /**
     * Ether Band — Chapter 2 MaxMP accessory.
     * Extends spell capacity for mages who run dry in long dungeon runs.
     */
    inline const FName EtherBand                = TEXT("EtherBand");

    /**
     * Maren Coral Ring — Water-kingdom accessory (Chapter 2–3).
     * Provides both MaxHP and MaxMP, reflecting Maren's balanced philosophy.
     */
    inline const FName MarenCoralRing           = TEXT("MarenCoralRing");

    /**
     * Vitacharm — Gold-tier MaxHP accessory.
     * Standard high-level survival piece before Resonant tier.
     */
    inline const FName Vitacharm                = TEXT("Vitacharm");

    /**
     * Durmghal Rockbrace — Earth-kingdom accessory (Chapter 3–4).
     * Crude but effective MaxHP boost from Durmghal mining traditions.
     */
    inline const FName DurmghalRockbrace        = TEXT("DurmghalRockbrace");


    // ─── COMBAT — ATK ────────────────────────────────────────────────────────

    /**
     * Bronze Ring — Chapter 1–2 offense accessory.
     * Small flat ATK bonus. Early game choice for physical characters.
     */
    inline const FName BronzeRing               = TEXT("BronzeRing");

    /**
     * Strength Bracelet — Silver-tier ATK accessory.
     * Favored by Warriors, Trackers, and Renegades.
     */
    inline const FName StrengthBracelet         = TEXT("StrengthBracelet");

    /**
     * Berserker Band — Gold-tier ATK accessory.
     * Worn by Ferakhul Warbeast hunters. Highest flat ATK before Resonant tier.
     */
    inline const FName BerserkerBand            = TEXT("BerserkerBand");

    /**
     * Embral Ember Ring — Fire-kingdom accessory (Chapter 3).
     * Forged in Embral volcanic heat. ATK bonus with fire-adjacent flavor.
     */
    inline const FName EmberRing                = TEXT("EmberRing");


    // ─── MAGIC — MAG ─────────────────────────────────────────────────────────

    /**
     * Silver Talisman — Silver-tier MAG accessory.
     * Basic caster upgrade used by Seers and Channelers.
     */
    inline const FName SilverTalisman           = TEXT("SilverTalisman");

    /**
     * Arcane Ring — Gold-tier MAG accessory.
     * Standard endgame caster piece before Resonant tier.
     */
    inline const FName ArcaneRing               = TEXT("ArcaneRing");

    /**
     * Leyline Amber — Resonant-tier MAG + MaxMP accessory.
     * Harvested from Ley Line intersection points. Dual bonus for sustained spellcasting.
     * 2 enchantment slots — common Resonant accessory for mage builds.
     */
    inline const FName LeylineAmber             = TEXT("LeylineAmber");

    /**
     * Lúmaveth Sunstone — Light-kingdom MAG accessory (Chapter 4–5).
     * Captured sunlight stored in fae crystal. Highest MAG in the Gold–Resonant range.
     */
    inline const FName LumavethSunstone         = TEXT("LumavethSunstone");

    /**
     * Rimvael Ice Crystal Pendant — Ice-kingdom accessory (Chapter 2–3).
     * Provides MAG + SPD from Rimvael glacier resonance. Popular with Rimvael mages.
     */
    inline const FName RimvaelIceCrystalPendant = TEXT("RimvaelIceCrystalPendant");


    // ─── MOBILITY — SPD ──────────────────────────────────────────────────────

    /**
     * Gold Charm — Chapter 3–4 SPD accessory.
     * Simple enchanted charm. Extra turn speed, nothing else.
     */
    inline const FName GoldCharm               = TEXT("GoldCharm");

    /**
     * Swiftness Band — Silver-tier SPD accessory.
     * Worn by Rogues and Trackers who build around turn order.
     */
    inline const FName SwiftnessBand           = TEXT("SwiftnessBand");

    /**
     * Nullhunter's Crest — Silver-tier SPD + ATK accessory.
     * Given to Unveiled Network operatives who hunt Null-affected targets.
     * Dual bonus for aggressive play styles.
     */
    inline const FName NullhuntersCrest        = TEXT("NullhuntersCrest");

    /**
     * Shadowshroud Amulet — Noxvael accessory (Chapter 3).
     * Shadow-essence infused. High SPD with small RES bonus for covert operatives.
     */
    inline const FName ShadowshroudAmulet      = TEXT("ShadowshroudAmulet");


    // ─── HIGH-TIER / SPECIAL ─────────────────────────────────────────────────

    /**
     * Resonant Orb — Resonant-tier ATK + MAG hybrid accessory.
     * Balanced between physical and magical offense. Rare drop from Warden-class enemies.
     * 2 enchantment slots.
     */
    inline const FName ResonantOrb             = TEXT("ResonantOrb");

    /**
     * Nullforged Focus Seal — Null-forged MAG + MaxMP accessory.
     * Endgame caster piece. Resists Nullrift Stack accumulation.
     * 3 enchantment slots. Chapter 6 / NG+ tier.
     */
    inline const FName NullforgedFocusSeal     = TEXT("NullforgedFocusSeal");

    /**
     * Vethran Memory Fragment — unique all-stats accessory.
     * A fragment of Vethran Soul Shell containing residual stat memory.
     * Small bonus to all five primary stats (ATK, MAG, MaxHP, MaxMP, SPD).
     * Cannot be enchanted — the Vethran matrix is already saturated.
     * GDD §1: "Personal armor that merged with its wearer."
     */
    inline const FName VethranMemoryFragment   = TEXT("VethranMemoryFragment");

} // namespace VAccessoryIDs


// =============================================================================
// 3. ACCESSORY DEFAULT-VALUE DEFINITIONS
// =============================================================================

/**
 * VAccessoryDefs
 *
 * One FVAccessoryDef per accessory piece.
 * FVAccessoryDef fields: { ItemID, ATK, MAG, MaxHP, MaxMP, SPD, DEF, RES, Lv, Slots, Gold }
 *
 * Gold values:
 *   Iron tier:    25–50g sell
 *   Bronze tier:  50–100g sell
 *   Silver tier:  100–200g sell
 *   Gold tier:    200–400g sell
 *   Resonant:     400–800g sell
 *   Null-forged:  800–1500g sell
 */
namespace VAccessoryDefs
{
    // ─── SURVIVABILITY ────────────────────────────────────────────────────────

    /** Ch.1 MaxHP amulet. +25 MaxHP. Sell: 25g. */
    inline const FVAccessoryDef IronAmulet           = { VAccessoryIDs::IronAmulet,           0,  0,  25,  0,  0, 0, 0,  1, 1,  25 };

    /** Ch.3 MaxHP talisman. +80 MaxHP. Sell: 130g. */
    inline const FVAccessoryDef GuardianTalisman     = { VAccessoryIDs::GuardianTalisman,      0,  0,  80,  0,  0, 0, 0, 14, 1, 130 };

    /** Ch.2 MaxMP band. +40 MaxMP. Sell: 60g. */
    inline const FVAccessoryDef EtherBand            = { VAccessoryIDs::EtherBand,             0,  0,   0, 40,  0, 0, 0,  8, 1,  60 };

    /** Ch.2-3 Maren ring. +35 MaxHP + 30 MaxMP. Sell: 90g. */
    inline const FVAccessoryDef MarenCoralRing       = { VAccessoryIDs::MarenCoralRing,        0,  0,  35, 30,  0, 0, 0, 10, 1,  90 };

    /** Ch.4 MaxHP charm. +120 MaxHP. Sell: 250g. */
    inline const FVAccessoryDef Vitacharm            = { VAccessoryIDs::Vitacharm,             0,  0, 120,  0,  0, 0, 0, 20, 1, 250 };

    /** Ch.3-4 Earth-kingdom MaxHP brace. +100 MaxHP. Sell: 150g. */
    inline const FVAccessoryDef DurmghalRockbrace    = { VAccessoryIDs::DurmghalRockbrace,     0,  0, 100,  0,  0, 0, 0, 16, 1, 150 };


    // ─── COMBAT — ATK ─────────────────────────────────────────────────────────

    /** Ch.1-2 ATK ring. +8 ATK. Sell: 40g. */
    inline const FVAccessoryDef BronzeRing           = { VAccessoryIDs::BronzeRing,            8,  0,   0,  0,  0, 0, 0,  5, 1,  40 };

    /** Ch.3 ATK bracelet. +20 ATK. Sell: 120g. */
    inline const FVAccessoryDef StrengthBracelet     = { VAccessoryIDs::StrengthBracelet,     20,  0,   0,  0,  0, 0, 0, 14, 1, 120 };

    /** Ch.4 ATK band. +35 ATK. Sell: 280g. */
    inline const FVAccessoryDef BerserkerBand        = { VAccessoryIDs::BerserkerBand,        35,  0,   0,  0,  0, 0, 0, 22, 1, 280 };

    /** Ch.3 Fire-kingdom ATK ring. +22 ATK. Sell: 140g. */
    inline const FVAccessoryDef EmberRing            = { VAccessoryIDs::EmberRing,            22,  0,   0,  0,  0, 0, 0, 16, 1, 140 };


    // ─── MAGIC — MAG ──────────────────────────────────────────────────────────

    /** Ch.3 MAG talisman. +18 MAG. Sell: 100g. */
    inline const FVAccessoryDef SilverTalisman       = { VAccessoryIDs::SilverTalisman,        0, 18,   0,  0,  0, 0, 0, 13, 1, 100 };

    /** Ch.4 MAG ring. +32 MAG. Sell: 220g. */
    inline const FVAccessoryDef ArcaneRing           = { VAccessoryIDs::ArcaneRing,            0, 32,   0,  0,  0, 0, 0, 20, 1, 220 };

    /** Ch.5 Resonant MAG+MaxMP. +45 MAG +50 MaxMP. Sell: 500g. 2 slots. */
    inline const FVAccessoryDef LeylineAmber         = { VAccessoryIDs::LeylineAmber,          0, 45,   0, 50,  0, 0, 0, 28, 2, 500 };

    /** Ch.4-5 Light-kingdom MAG. +42 MAG. Sell: 380g. */
    inline const FVAccessoryDef LumavethSunstone     = { VAccessoryIDs::LumavethSunstone,      0, 42,   0,  0,  0, 0, 0, 26, 1, 380 };

    /** Ch.2-3 Ice-kingdom MAG+SPD pendant. +14 MAG +4 SPD. Sell: 85g. */
    inline const FVAccessoryDef RimvaelIceCrystalPendant = { VAccessoryIDs::RimvaelIceCrystalPendant, 0, 14, 0, 0, 4, 0, 0, 10, 1, 85 };


    // ─── MOBILITY — SPD ───────────────────────────────────────────────────────

    /** Ch.3-4 SPD charm. +6 SPD. Sell: 160g. */
    inline const FVAccessoryDef GoldCharm            = { VAccessoryIDs::GoldCharm,             0,  0,   0,  0,  6, 0, 0, 18, 1, 160 };

    /** Ch.3 SPD band. +8 SPD. Sell: 110g. */
    inline const FVAccessoryDef SwiftnessBand        = { VAccessoryIDs::SwiftnessBand,         0,  0,   0,  0,  8, 0, 0, 14, 1, 110 };

    /** Ch.3 Unveiled SPD+ATK crest. +10 ATK +6 SPD. Sell: 150g. */
    inline const FVAccessoryDef NullhuntersCrest     = { VAccessoryIDs::NullhuntersCrest,     10,  0,   0,  0,  6, 0, 0, 16, 1, 150 };

    /** Ch.3 Noxvael SPD+RES amulet. +10 SPD +4 RES. Sell: 120g. */
    inline const FVAccessoryDef ShadowshroudAmulet   = { VAccessoryIDs::ShadowshroudAmulet,    0,  0,   0,  0, 10, 0, 4, 15, 1, 120 };


    // ─── HIGH-TIER / SPECIAL ──────────────────────────────────────────────────

    /**
     * Resonant orb. +30 ATK +30 MAG. Sell: 480g. 2 slots.
     * Warden enemy drop. Balanced offense for hybrid builds.
     */
    inline const FVAccessoryDef ResonantOrb         = { VAccessoryIDs::ResonantOrb,           30, 30,   0,  0,  0, 0, 0, 30, 2, 480 };

    /**
     * Null-forged focus seal. +55 MAG +80 MaxMP. Sell: 900g. 3 slots.
     * Ch.6 / NG+. Best-in-slot caster accessory.
     */
    inline const FVAccessoryDef NullforgedFocusSeal  = { VAccessoryIDs::NullforgedFocusSeal,   0, 55,   0, 80,  0, 0, 0, 40, 3, 900 };

    /**
     * Vethran Memory Fragment. All-stats. Sell: 0g (key-item-adjacent, cannot be sold).
     * +12 ATK +12 MAG +40 MaxHP +30 MaxMP +4 SPD.
     * 0 enchantment slots — Vethran matrix cannot be further augmented.
     */
    inline const FVAccessoryDef VethranMemoryFragment = { VAccessoryIDs::VethranMemoryFragment, 12, 12, 40, 30, 4, 0, 0, 35, 0, 0 };

} // namespace VAccessoryDefs
