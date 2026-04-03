#pragma once

#include "CoreMinimal.h"
#include "VTypes.h"         // EVWeaponType, EVElementType

/**
 * VAllWeaponsData.h
 *
 * Static const definitions for all 15 weapon types in Valdruun.
 * (13 standard + 2 special mid-game discoveries)
 *
 * USAGE
 * ──────
 * • Weapon UVWeaponData assets are named: DA_Weapon_<Tier><WeaponType>
 *   e.g. DA_Weapon_IronLongsword, DA_Weapon_ResonantOracleStaff
 * • Special weapons: DA_Weapon_VoidBlade, DA_Weapon_BoneLance
 * • VDataRegistry::GetWeapon(ID) is the correct lookup pattern.
 * • All 15 types share per-type skill tree nodes defined in VAllSkillsData.h.
 *
 * GDD references:
 *   §10 — Weapon Arsenal (type list, categories)
 *   §5.2 — Weapon slots, weapon skill trees
 *   §8.2 — Shop tiers by chapter (Iron→Bronze→Silver→Gold→Resonant)
 *
 * SECTIONS
 * ─────────
 * 1. FVWeaponTypeDef    — POD struct describing a weapon type's defaults
 * 2. VWeaponTypeIDs     — FName constants for each weapon type
 * 3. VWeaponTypeDefs    — Default stats per type (category-level, not tier-level)
 * 4. VWeaponBaseStats   — Base damage ranges per tier (used by all weapons)
 * 5. VWeaponTierIDs     — FName asset IDs for every tier variant of each weapon type
 */


// =============================================================================
// 1. WEAPON TYPE DEFINITION POD STRUCT
// =============================================================================

/**
 * FVWeaponTypeDef
 *
 * Describes a weapon category — shared properties across all tier variants.
 * Tier-specific stats (BaseDamage, ATKBonus, RequiredLevel) are derived from
 * VWeaponBaseStats + the weapon's category modifiers below.
 *
 * DamageMod:     Multiplier applied to the base damage range for this category.
 *                e.g. Greatsword DamageMod=1.40 → hits harder than a Longsword.
 * SpeedMod:      Initiative modifier for this weapon type (added to user's SPD stat).
 *                Negative values mean slower first-action turns.
 * SkillTreeRef:  FName matching the VAllSkillsData weapon skill section for this type.
 */
struct FVWeaponTypeDef
{
    FName           WeaponTypeID;
    EVWeaponType    WeaponType          = EVWeaponType::Longsword;
    EVElementType   DefaultElement      = EVElementType::None;
    float           DamageMod           = 1.0f;     // multiplier on base tier damage
    float           SpeedMod            = 0.0f;     // SPD stat modifier when equipped
    bool            bIsTwoHanded        = false;    // two-handed weapons block second slot at Lv5
    bool            bIsRanged           = false;    // ranged weapons hit Vanguard/Mid/Rearguard equally
    bool            bIsMagicWeapon      = false;    // uses MAG instead of ATK for damage scaling
    bool            bIsSpecialWeapon    = false;    // mid-game discovery, not in starting selection
    FName           SkillTreeRef;                   // matches VAllSkillsData section name
};


// =============================================================================
// 2. WEAPON TYPE ID CONSTANTS
// =============================================================================

/**
 * VWeaponTypeIDs
 *
 * FName constants for each weapon category. These are the keys used in
 * VDataRegistry's weapon type map and in VWeaponSkillTree::Initialize().
 */
namespace VWeaponTypeIDs
{
    // ─── BLADES ──────────────────────────────────────────────────────────────
    inline const FName Longsword        = TEXT("Longsword");    // GDD §10 Blades
    inline const FName Greatsword       = TEXT("Greatsword");
    inline const FName DualBlades       = TEXT("DualBlades");
    inline const FName Runesword        = TEXT("Runesword");    // elemental variant

    // ─── RANGED ──────────────────────────────────────────────────────────────
    inline const FName Shortbow         = TEXT("Shortbow");     // GDD §10 Ranged
    inline const FName SpiritRifle      = TEXT("SpiritRifle");
    inline const FName ThrowingKnives   = TEXT("ThrowingKnives");

    // ─── IMPACT ──────────────────────────────────────────────────────────────
    inline const FName WarHammer        = TEXT("WarHammer");    // GDD §10 Impact — Break specialist
    inline const FName BattleAxe        = TEXT("BattleAxe");
    inline const FName Gauntlets        = TEXT("Gauntlets");    // fists — counter-attack focus

    // ─── POLEARMS & STAVES ───────────────────────────────────────────────────
    inline const FName Spear            = TEXT("Spear");        // GDD §10 Polearms
    inline const FName BattleStaff      = TEXT("BattleStaff");  // physical/magic hybrid
    inline const FName OracleStaff      = TEXT("OracleStaff");  // pure magic weapon

    // ─── SPECIAL (mid-game discoveries) ──────────────────────────────────────
    /**
     * Void Blade — dropped in Seraphveil-controlled zones. Shadow element.
     * Not available in character creation or standard shops. GDD §10 special finds.
     */
    inline const FName VoidBlade        = TEXT("VoidBlade");

    /**
     * Bone Lance — Noxvael zone drop. Shadow/physical hybrid.
     * Not available in character creation or standard shops. GDD §10 special finds.
     */
    inline const FName BoneLance        = TEXT("BoneLance");

} // namespace VWeaponTypeIDs


// =============================================================================
// 3. WEAPON TYPE DEFAULT DEFINITIONS
// =============================================================================

/**
 * VWeaponTypeDefs
 *
 * One FVWeaponTypeDef per weapon category. DamageMod and SpeedMod are
 * balance references — the actual values are set in each UVWeaponData DataAsset
 * but these defaults are enforced by VDataRegistry validation.
 *
 * Balance notes from GDD §5.2:
 *   Greatsword: highest single-hit damage, lowest speed
 *   Dual Blades: lowest per-hit damage, hits twice per action
 *   Gauntlets: lowest damage, highest counter-attack bonus
 *   Oracle Staff: damage scales fully from MAG stat
 */
namespace VWeaponTypeDefs
{
    //                           TypeID                       WeaponType                     Element              DmgMod  SpdMod  2H     Ranged  Magic  Special SkillTreeRef
    inline constexpr FVWeaponTypeDef Longsword      = { VWeaponTypeIDs::Longsword,     EVWeaponType::Longsword,     EVElementType::None,   1.00f,  0.0f,  false, false, false, false, TEXT("WT_Longsword")    };
    inline constexpr FVWeaponTypeDef Greatsword     = { VWeaponTypeIDs::Greatsword,    EVWeaponType::Greatsword,    EVElementType::None,   1.40f, -4.0f,  true,  false, false, false, TEXT("WT_Greatsword")   };
    inline constexpr FVWeaponTypeDef DualBlades     = { VWeaponTypeIDs::DualBlades,    EVWeaponType::DualBlades,    EVElementType::None,   0.65f,  5.0f,  false, false, false, false, TEXT("WT_DualBlades")   };  // hits twice per action
    inline constexpr FVWeaponTypeDef Runesword      = { VWeaponTypeIDs::Runesword,     EVWeaponType::Runesword,     EVElementType::Fire,   0.85f,  0.0f,  false, false, false, false, TEXT("WT_Runesword")    };  // element set per asset
    inline constexpr FVWeaponTypeDef Shortbow       = { VWeaponTypeIDs::Shortbow,      EVWeaponType::Shortbow,      EVElementType::None,   0.80f,  3.0f,  false, true,  false, false, TEXT("WT_Shortbow")     };
    inline constexpr FVWeaponTypeDef SpiritRifle    = { VWeaponTypeIDs::SpiritRifle,   EVWeaponType::SpiritRifle,   EVElementType::Air,    0.90f, -2.0f,  false, true,  false, false, TEXT("WT_SpiritRifle")  };
    inline constexpr FVWeaponTypeDef ThrowingKnives = { VWeaponTypeIDs::ThrowingKnives,EVWeaponType::ThrowingKnives,EVElementType::None,   0.55f,  6.0f,  false, true,  false, false, TEXT("WT_ThrowingKnives")};  // hits 3 times
    inline constexpr FVWeaponTypeDef WarHammer      = { VWeaponTypeIDs::WarHammer,     EVWeaponType::WarHammer,     EVElementType::None,   1.20f, -5.0f,  true,  false, false, false, TEXT("WT_WarHammer")    };  // +1 Break damage
    inline constexpr FVWeaponTypeDef BattleAxe      = { VWeaponTypeIDs::BattleAxe,     EVWeaponType::BattleAxe,     EVElementType::None,   1.30f, -3.0f,  true,  false, false, false, TEXT("WT_BattleAxe")    };  // high bleed rate
    inline constexpr FVWeaponTypeDef Gauntlets      = { VWeaponTypeIDs::Gauntlets,     EVWeaponType::Gauntlets,     EVElementType::None,   0.70f,  2.0f,  false, false, false, false, TEXT("WT_Gauntlets")    };  // +counter damage
    inline constexpr FVWeaponTypeDef Spear          = { VWeaponTypeIDs::Spear,         EVWeaponType::Spear,         EVElementType::None,   1.10f,  1.0f,  true,  false, false, false, TEXT("WT_Spear")        };
    inline constexpr FVWeaponTypeDef BattleStaff    = { VWeaponTypeIDs::BattleStaff,   EVWeaponType::BattleStaff,   EVElementType::Earth,  1.00f, -1.0f,  true,  false, false, false, TEXT("WT_BattleStaff")  };  // split ATK/MAG scaling
    inline constexpr FVWeaponTypeDef OracleStaff    = { VWeaponTypeIDs::OracleStaff,   EVWeaponType::OracleStaff,   EVElementType::None,   0.60f, -2.0f,  true,  false, true,  false, TEXT("WT_OracleStaff")  };  // full MAG scaling
    inline constexpr FVWeaponTypeDef VoidBlade      = { VWeaponTypeIDs::VoidBlade,     EVWeaponType::VoidBlade,     EVElementType::Shadow, 1.15f,  3.0f,  false, false, false, true,  TEXT("WT_VoidBlade")    };
    inline constexpr FVWeaponTypeDef BoneLance      = { VWeaponTypeIDs::BoneLance,     EVWeaponType::BoneLance,     EVElementType::Shadow, 1.25f, -1.0f,  true,  false, false, true,  TEXT("WT_BoneLance")    };

} // namespace VWeaponTypeDefs


// =============================================================================
// 4. BASE DAMAGE RANGES PER TIER
// =============================================================================

/**
 * VWeaponBaseStats
 *
 * Tier-level damage values before per-type DamageMod is applied.
 * The actual BaseDamage in a UVWeaponData asset = TierBase × WeaponType.DamageMod.
 * ATKBonus is the flat stat added to the wielder's ATK while this weapon is equipped.
 * RequiredLevel gates equipping (enforced by VInventoryComponent).
 *
 * GDD §8.2 shop tier schedule:
 *   Iron: Prologue–Ch.1 | Bronze: Ch.1–Ch.2 | Silver: Ch.3–Ch.4
 *   Gold: Ch.5–Ch.6     | Resonant: Ch.7–Ch.8
 */
namespace VWeaponBaseStats
{
    /** BaseDamage for a Longsword (DamageMod=1.0) at this tier. Others scale from here. */
    struct FVWeaponTierStats
    {
        float   BaseDamage;         // before DamageMod
        float   ATKBonus;           // flat ATK boost while equipped
        int32   RequiredLevel;      // minimum character level to equip
        int32   GoldValue;          // sell price (buy = GoldValue × 2)
    };

    /** Iron tier — Prologue → Ch.1. Starting equipment range. */
    inline constexpr FVWeaponTierStats Iron     = { 22.0f, 3.0f,  1,  40 };

    /** Bronze tier — Ch.1 → Ch.2. First major equipment upgrade. */
    inline constexpr FVWeaponTierStats Bronze   = { 45.0f, 8.0f,  5,  120 };

    /** Silver tier — Ch.3 → Ch.4. Mid-game standard. */
    inline constexpr FVWeaponTierStats Silver   = { 78.0f, 15.0f, 10, 280 };

    /** Gold tier — Ch.5 → Ch.6. Late-game standard. */
    inline constexpr FVWeaponTierStats Gold     = { 122.0f, 25.0f, 18, 600 };

    /**
     * Resonant tier — Ch.7 → Ch.8. Endgame ley-infused weapons.
     * RequiredLevel=24 ensures they're late Ch.7 acquisitions.
     */
    inline constexpr FVWeaponTierStats Resonant = { 195.0f, 38.0f, 24, 1200 };

} // namespace VWeaponBaseStats


// =============================================================================
// 5. WEAPON ASSET ID TABLE
// =============================================================================

/**
 * VWeaponAssetIDs
 *
 * FName asset identifiers for every tier variant of each weapon type.
 * These match the Content Browser asset names:
 *   DA_Weapon_IronLongsword, DA_Weapon_BronzeLongsword, etc.
 *
 * Special weapons exist at a single tier (no tier progression).
 * VDataRegistry uses these IDs to register soft object paths at startup.
 */
namespace VWeaponAssetIDs
{
    // ─── LONGSWORD ────────────────────────────────────────────────────────────
    inline const FName Longsword_Iron       = TEXT("IronLongsword");
    inline const FName Longsword_Bronze     = TEXT("BronzeLongsword");
    inline const FName Longsword_Silver     = TEXT("SilverLongsword");
    inline const FName Longsword_Gold       = TEXT("GoldLongsword");
    inline const FName Longsword_Resonant   = TEXT("ResonantLongsword");

    // ─── GREATSWORD ───────────────────────────────────────────────────────────
    inline const FName Greatsword_Iron      = TEXT("IronGreatsword");
    inline const FName Greatsword_Bronze    = TEXT("BronzeGreatsword");
    inline const FName Greatsword_Silver    = TEXT("SilverGreatsword");
    inline const FName Greatsword_Gold      = TEXT("GoldGreatsword");
    inline const FName Greatsword_Resonant  = TEXT("ResonantGreatsword");

    // ─── DUAL BLADES ──────────────────────────────────────────────────────────
    inline const FName DualBlades_Iron      = TEXT("IronDualBlades");
    inline const FName DualBlades_Bronze    = TEXT("BronzeDualBlades");
    inline const FName DualBlades_Silver    = TEXT("SilverDualBlades");
    inline const FName DualBlades_Gold      = TEXT("GoldDualBlades");
    inline const FName DualBlades_Resonant  = TEXT("ResonantDualBlades");

    // ─── RUNESWORD ────────────────────────────────────────────────────────────
    /** Runeswords are elemental — assets are named by element, not tier alone. */
    inline const FName Runesword_FireBronze  = TEXT("BronzeRunesword_Fire");
    inline const FName Runesword_IceBronze   = TEXT("BronzeRunesword_Ice");
    inline const FName Runesword_FireSilver  = TEXT("SilverRunesword_Fire");
    inline const FName Runesword_IceSilver   = TEXT("SilverRunesword_Ice");
    inline const FName Runesword_LightGold   = TEXT("GoldRunesword_Light");
    inline const FName Runesword_ShadowGold  = TEXT("GoldRunesword_Shadow");
    inline const FName Runesword_NullResonant= TEXT("ResonantRunesword_Null"); // endgame

    // ─── SHORTBOW ─────────────────────────────────────────────────────────────
    inline const FName Shortbow_Iron        = TEXT("IronShortbow");
    inline const FName Shortbow_Bronze      = TEXT("BronzeShortbow");
    inline const FName Shortbow_Silver      = TEXT("SilverShortbow");
    inline const FName Shortbow_Gold        = TEXT("GoldShortbow");
    inline const FName Shortbow_Resonant    = TEXT("ResonantShortbow");

    // ─── SPIRIT RIFLE ─────────────────────────────────────────────────────────
    inline const FName SpiritRifle_Iron     = TEXT("IronSpiritRifle");
    inline const FName SpiritRifle_Bronze   = TEXT("BronzeSpiritRifle");
    inline const FName SpiritRifle_Silver   = TEXT("SilverSpiritRifle");
    inline const FName SpiritRifle_Gold     = TEXT("GoldSpiritRifle");
    inline const FName SpiritRifle_Resonant = TEXT("ResonantSpiritRifle");

    // ─── THROWING KNIVES ──────────────────────────────────────────────────────
    inline const FName ThrowingKnives_Iron     = TEXT("IronThrowingKnives");
    inline const FName ThrowingKnives_Bronze   = TEXT("BronzeThrowingKnives");
    inline const FName ThrowingKnives_Silver   = TEXT("SilverThrowingKnives");
    inline const FName ThrowingKnives_Gold     = TEXT("GoldThrowingKnives");
    inline const FName ThrowingKnives_Resonant = TEXT("ResonantThrowingKnives");

    // ─── WAR HAMMER ───────────────────────────────────────────────────────────
    inline const FName WarHammer_Iron       = TEXT("IronWarHammer");
    inline const FName WarHammer_Bronze     = TEXT("BronzeWarHammer");
    inline const FName WarHammer_Silver     = TEXT("SilverWarHammer");
    inline const FName WarHammer_Gold       = TEXT("GoldWarHammer");
    inline const FName WarHammer_Resonant   = TEXT("ResonantWarHammer");

    // ─── BATTLE AXE ───────────────────────────────────────────────────────────
    inline const FName BattleAxe_Iron       = TEXT("IronBattleAxe");
    inline const FName BattleAxe_Bronze     = TEXT("BronzeBattleAxe");
    inline const FName BattleAxe_Silver     = TEXT("SilverBattleAxe");
    inline const FName BattleAxe_Gold       = TEXT("GoldBattleAxe");
    inline const FName BattleAxe_Resonant   = TEXT("ResonantBattleAxe");

    // ─── GAUNTLETS ────────────────────────────────────────────────────────────
    inline const FName Gauntlets_Iron       = TEXT("IronGauntlets");
    inline const FName Gauntlets_Bronze     = TEXT("BronzeGauntlets");
    inline const FName Gauntlets_Silver     = TEXT("SilverGauntlets");
    inline const FName Gauntlets_Gold       = TEXT("GoldGauntlets");
    inline const FName Gauntlets_Resonant   = TEXT("ResonantGauntlets");

    // ─── SPEAR ────────────────────────────────────────────────────────────────
    inline const FName Spear_Iron           = TEXT("IronSpear");
    inline const FName Spear_Bronze         = TEXT("BronzeSpear");
    inline const FName Spear_Silver         = TEXT("SilverSpear");
    inline const FName Spear_Gold           = TEXT("GoldSpear");
    inline const FName Spear_Resonant       = TEXT("ResonantSpear");

    // ─── BATTLE STAFF ─────────────────────────────────────────────────────────
    inline const FName BattleStaff_Iron     = TEXT("IronBattleStaff");
    inline const FName BattleStaff_Bronze   = TEXT("BronzeBattleStaff");
    inline const FName BattleStaff_Silver   = TEXT("SilverBattleStaff");
    inline const FName BattleStaff_Gold     = TEXT("GoldBattleStaff");
    inline const FName BattleStaff_Resonant = TEXT("ResonantBattleStaff");

    // ─── ORACLE STAFF ─────────────────────────────────────────────────────────
    inline const FName OracleStaff_Iron     = TEXT("IronOracleStaff");
    inline const FName OracleStaff_Bronze   = TEXT("BronzeOracleStaff");
    inline const FName OracleStaff_Silver   = TEXT("SilverOracleStaff");
    inline const FName OracleStaff_Gold     = TEXT("GoldOracleStaff");
    inline const FName OracleStaff_Resonant = TEXT("ResonantOracleStaff");

    // ─── SPECIAL WEAPONS (single-asset, no tier progression) ─────────────────

    /**
     * Void Blade — Silver-tier equivalent damage, Shadow element.
     * Drops from Seraphveil enemy zones, Ch.3+. GDD §10.
     */
    inline const FName VoidBlade            = TEXT("VoidBlade");

    /**
     * Bone Lance — Gold-tier equivalent damage, Shadow element.
     * Drops in Noxvael dungeons, Ch.4+. GDD §10.
     */
    inline const FName BoneLance            = TEXT("BoneLance");

} // namespace VWeaponAssetIDs
