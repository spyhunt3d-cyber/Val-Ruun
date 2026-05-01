#pragma once

#include "CoreMinimal.h"
#include "VTypes.generated.h"

/**
 * VTypes.h
 *
 * All shared enums and structs for Valdruun.
 * Include this file anywhere you need game-wide type definitions.
 * No logic lives here — only data type definitions.
 */


// =========================================================
// ELEMENT SYSTEM
// =========================================================

/**
 * The nine elemental types in Valdruun.
 * Each of the 9 kingdoms has one primary element.
 * Null is the Seraphveil's anti-element — it erases rather than destroys.
 */
UENUM(BlueprintType)
enum class EVElementType : uint8
{
    Ice     UMETA(DisplayName = "Ice"),
    Fire    UMETA(DisplayName = "Fire"),
    Water   UMETA(DisplayName = "Water"),
    Earth   UMETA(DisplayName = "Earth"),
    Air     UMETA(DisplayName = "Air"),
    Light   UMETA(DisplayName = "Light"),
    Shadow  UMETA(DisplayName = "Shadow"),
    Null    UMETA(DisplayName = "Null"),    // Seraphveil element — bypasses resistances
    None    UMETA(DisplayName = "None")    // Non-elemental physical attacks
};


// =========================================================
// STATUS EFFECTS
// =========================================================

/**
 * All 14 status effects. See VGameConstants.h for numeric values.
 * Applied and ticked by VStatusEffectManager.
 */
UENUM(BlueprintType)
enum class EVStatusEffect : uint8
{
    None,
    Bleed,          // 5% max HP/turn, 3 turns
    Poison,         // 3% max HP/turn, 3 turns
    Burn,           // 4% max HP/turn, 3 turns — fire-based
    Stun,           // Lose all actions, 1 turn
    Dizzy,          // -30% accuracy, 2 turns
    Frozen,         // No actions; next physical hit +50% damage
    Blind,          // -40% accuracy, cannot see enemy HP, 2 turns
    Slow,           // SPD halved, acts last, 2 turns
    Paranoia,       // Attacks random entity (friend or foe), 1 turn
    NullriftStack,  // Stacking debuff (max 5), -20% all stats per stack
    Stagger,        // Enemy-only: lose turn + 1.5x damage received, 2 turns
    Frenzy,         // +50% ATK -30% DEF until stacks clear
    Brunt,          // DEF -15%, 3 turns
    Echo            // Copies next skill used against bearer, 2 turns
};


// =========================================================
// DIFFICULTY
// =========================================================

/**
 * Three difficulty modes. Changeable at any inn, any time.
 * All achievements available on all difficulties.
 */
UENUM(BlueprintType)
enum class EVDifficulty : uint8
{
    WovenPath   UMETA(DisplayName = "The Woven Path"),   // Easy
    Unveiled    UMETA(DisplayName = "The Unveiled"),     // Normal
    Nullborn    UMETA(DisplayName = "The Nullborn")      // Hard
};


// =========================================================
// RACES
// =========================================================

/**
 * The 8 playable races. Each has a half-race variant.
 * Half-race is chosen on Screen 2 of character creation.
 */
UENUM(BlueprintType)
enum class EVRaceType : uint8
{
    Rimvael     UMETA(DisplayName = "Rimvael"),      // Ice kingdom
    Aethori     UMETA(DisplayName = "Aethori"),      // Air kingdom
    Maren       UMETA(DisplayName = "Maren"),        // Water kingdom
    Embral      UMETA(DisplayName = "Embral"),        // Fire kingdom
    Dwarf       UMETA(DisplayName = "Dwarf"),         // Earth/Durmghal
    LuminaeFae  UMETA(DisplayName = "Luminae Fae"),  // Light kingdom
    Umbrel      UMETA(DisplayName = "Umbrel"),        // Shadow kingdom
    Ferali      UMETA(DisplayName = "Ferali")         // Beastkin/Ferakhul
};

/**
 * Half-race variant names for each race.
 * The player selects one of these on character creation Screen 2.
 */
UENUM(BlueprintType)
enum class EVHalfRaceType : uint8
{
    Frostkin    UMETA(DisplayName = "Frostkin"),    // Half-Rimvael
    Galeborn    UMETA(DisplayName = "Galeborn"),    // Half-Aethori
    Tidesoul    UMETA(DisplayName = "Tidesoul"),    // Half-Maren
    Ashblood    UMETA(DisplayName = "Ashblood"),    // Half-Embral
    Stonemarked UMETA(DisplayName = "Stonemarked"), // Half-Dwarf
    Glimmerborn UMETA(DisplayName = "Glimmerborn"),// Half-Fae
    Veilborn    UMETA(DisplayName = "Veilborn"),    // Half-Umbrel
    Wildheart   UMETA(DisplayName = "Wildheart")   // Half-Ferali
};


// =========================================================
// CHARACTER STAT IDENTITY (Phase 70 — Full Mastery selection)
// =========================================================

/**
 * Identifies one of the seven character stats by name.
 * Used by the Full Mastery (Level 30) system to record which stat the player
 * chose to receive permanent S-tier retroactive growth.
 * EVCharacterStatID::None = Full Mastery not yet chosen.
 *
 * GDD reference: § 5.2 — Landmark Level Bonuses (Level 30)
 */
UENUM(BlueprintType)
enum class EVCharacterStatID : uint8
{
    None    UMETA(DisplayName = "None (not yet chosen)"),
    HP      UMETA(DisplayName = "HP"),
    MP      UMETA(DisplayName = "MP"),
    ATK     UMETA(DisplayName = "ATK"),
    DEF     UMETA(DisplayName = "DEF"),
    SPD     UMETA(DisplayName = "SPD"),
    MAG     UMETA(DisplayName = "MAG"),
    RES     UMETA(DisplayName = "RES")
};


// =========================================================
// STAT GROWTH GRADES
// =========================================================

/**
 * Letter-grade growth rate for a single stat within a class.
 * Assigned per-stat in FVStatGrowthProfile and stored on UVClassBase.
 * VClassBase::ApplyStatGrowth() converts these to flat per-level amounts
 * using the lookup constants in VGameConstants.h.
 *
 * GDD reference: § 5.4 — Stat Growth by Class
 */
UENUM(BlueprintType)
enum class EVStatGrowthGrade : uint8
{
    S   UMETA(DisplayName = "S"),   // Highest growth — class primary stat
    A   UMETA(DisplayName = "A"),   // High growth
    B   UMETA(DisplayName = "B"),   // Average growth
    C   UMETA(DisplayName = "C"),   // Low growth
    D   UMETA(DisplayName = "D")    // Minimal growth — class dump stat
};


// =========================================================
// STAT GROWTH PROFILE STRUCT
// =========================================================

/**
 * The full growth grade set for one class — one grade per stat.
 * Stored on UVClassBase and used by ApplyStatGrowth() each time a
 * character of that class levels up.
 *
 * Set this in the editor on each class's UVClassBase DataAsset instance.
 * See GDD § 5.4 for the full grade table (Ruinedge, Gravewarden, etc.).
 */
USTRUCT(BlueprintType)
struct FVStatGrowthProfile
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth Grades")
    EVStatGrowthGrade HP = EVStatGrowthGrade::B;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth Grades")
    EVStatGrowthGrade MP = EVStatGrowthGrade::B;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth Grades")
    EVStatGrowthGrade ATK = EVStatGrowthGrade::B;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth Grades")
    EVStatGrowthGrade DEF = EVStatGrowthGrade::B;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth Grades")
    EVStatGrowthGrade SPD = EVStatGrowthGrade::B;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth Grades")
    EVStatGrowthGrade MAG = EVStatGrowthGrade::B;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth Grades")
    EVStatGrowthGrade RES = EVStatGrowthGrade::B;
};


// =========================================================
// CLASSES
// =========================================================

/**
 * The 11 playable classes.
 * See docs/game-bible for full skill trees.
 */
UENUM(BlueprintType)
enum class EVClassType : uint8
{
    Ruinedge        UMETA(DisplayName = "Ruinedge"),
    Mirrorclad      UMETA(DisplayName = "Mirrorclad"),
    Gravewarden     UMETA(DisplayName = "Gravewarden"),
    Loomcaster      UMETA(DisplayName = "Loomcaster"),
    Nullhunter      UMETA(DisplayName = "Nullhunter"),
    Spiritcaller    UMETA(DisplayName = "Spiritcaller"),
    Veilthread      UMETA(DisplayName = "Veilthread"),
    Voidtracker     UMETA(DisplayName = "Voidtracker"),
    Stormcaller     UMETA(DisplayName = "Stormcaller"),
    ResonanceBlade  UMETA(DisplayName = "Resonance Blade"),
    BloodriteHealer UMETA(DisplayName = "Bloodrite Healer"),
    /** Sentinel — weapon skill node; not owned by any class. */
    None            UMETA(DisplayName = "None (Weapon Skill)")
};


// =========================================================
// WEAPONS
// =========================================================

/**
 * The 13 playable weapons.
 * Plus Void Blade and Bone Lance as rare mid-game discoverable weapons.
 */
UENUM(BlueprintType)
enum class EVWeaponType : uint8
{
    // Blades
    Longsword,
    Greatsword,
    DualBlades,
    Runesword,
    // Ranged
    Shortbow,
    SpiritRifle,
    ThrowingKnives,
    // Impact
    WarHammer,
    BattleAxe,
    Gauntlets,
    // Polearms & Staves
    Spear,
    BattleStaff,
    OracleStaff,
    // Special (found mid-game, not starting weapons)
    VoidBlade       UMETA(DisplayName = "Void Blade"),
    BoneLance       UMETA(DisplayName = "Bone Lance"),
    /** Sentinel — class skill node; not owned by any weapon tree. */
    None            UMETA(DisplayName = "None (Class Skill)")
};


// =========================================================
// COMBAT ROW POSITIONS
// =========================================================

/**
 * The three battlefield rows.
 * Damage multipliers per row are in VGameConstants.h.
 */
UENUM(BlueprintType)
enum class EVBattleRow : uint8
{
    Vanguard    UMETA(DisplayName = "Vanguard"),   // Front — full melee damage
    Mid         UMETA(DisplayName = "Mid"),         // Middle — reduced melee, full magic
    Rearguard   UMETA(DisplayName = "Rearguard")   // Back — minimal melee, full ranged
};


// =========================================================
// ENCHANTMENT SYSTEM (Phase 101)
// =========================================================

/**
 * EVEnchantmentType
 *
 * The three categories of ley-infused enchantments that can be applied to
 * equipped weapons and armor at an Enchanting station (GDD § 8 — Crafting).
 *
 * Imprint  — Weapon augment. Adds flat ATK and/or MAG bonus. May override the
 *            weapon's element for purely cosmetic purposes (element override in
 *            damage calculation requires a future VDamageCalculator extension).
 *
 * Weave    — Stat-linked. Grants a flat bonus to a single character stat
 *            (ATK, DEF, RES, SPD, MAG, or MaxHP) while the enchanted piece is
 *            equipped. Scales with the item's quality tier implicitly (higher-
 *            tier items accept higher Enchanting-level recipes).
 *
 * Binding  — Ley-seal. Provides a flat RES bonus and/or elemental resistance.
 *            Elemental resistance reduces incoming damage of that element type.
 *            The resistance float is used by VDamageCalculator when available.
 */
UENUM(BlueprintType)
enum class EVEnchantmentType : uint8
{
    None     = 0  UMETA(DisplayName = "None"),
    Imprint  = 1  UMETA(DisplayName = "Imprint"),   // Weapon augment — ATK/MAG flat bonus
    Weave    = 2  UMETA(DisplayName = "Weave"),      // Stat-linked — flat bonus to one stat
    Binding  = 3  UMETA(DisplayName = "Binding"),    // Ley-seal — flat RES + elemental resist
};


// =========================================================
// SKILL NODE TYPES
// =========================================================

UENUM(BlueprintType)
enum class EVSkillNodeType : uint8
{
    Standard,   // Normal skill node
    Signature,  // Tier 4, 3 SP cost, unlocks at Lv16+
    Forbidden,  // Tier 5, 5 SP cost, unlocks at Lv25+, uses all MP
    Mastery     // Weapon tree capstone
};


// =========================================================
// CITY STANDING
// =========================================================

/**
 * Reputation levels with each city. Independent per city.
 * See VGameConstants.h for price modifiers.
 */
UENUM(BlueprintType)
enum class EVStandingLevel : uint8
{
    Exiled      = 0 UMETA(DisplayName = "Exiled"),      // Guards attack on sight
    Suspicious  = 1 UMETA(DisplayName = "Suspicious"),  // Prices +20%
    Neutral     = 2 UMETA(DisplayName = "Neutral"),     // Standard access
    Known       = 3 UMETA(DisplayName = "Known"),       // Minor perks
    Honored     = 4 UMETA(DisplayName = "Honored"),     // Discounts, priority
    Revered     = 5 UMETA(DisplayName = "Revered")      // Full access + secrets
};


// =========================================================
// ACCESSIBILITY
// =========================================================

/**
 * Colorblind display modes (GDD § 13 — Accessibility).
 * When active, all color-coded game elements (Null Shield gems, status icons,
 * element indicators) use colorblind-safe palettes.
 * Blueprint/Material Parameter Collections respond to VValdruunGameInstance::OnSettingsChanged.
 */
UENUM(BlueprintType)
enum class EVColorblindMode : uint8
{
    None         UMETA(DisplayName = "None"),           // Default palette
    Protanopia   UMETA(DisplayName = "Protanopia"),     // Red-weak — reds appear dark
    Deuteranopia UMETA(DisplayName = "Deuteranopia"),   // Green-weak — greens appear dark
    Tritanopia   UMETA(DisplayName = "Tritanopia")      // Blue-yellow — blues appear green
};

/**
 * Text size options (GDD § 13 — Accessibility).
 * Applied globally to all UMG text via VValdruunGameInstance::GetTextSizeMultiplier().
 * Scale multipliers: Small=0.80, Normal=1.00, Large=1.20, ExtraLarge=1.50.
 */
UENUM(BlueprintType)
enum class EVTextSize : uint8
{
    Small       UMETA(DisplayName = "Small (80%)"),
    Normal      UMETA(DisplayName = "Normal (100%)"),
    Large       UMETA(DisplayName = "Large (120%)"),
    ExtraLarge  UMETA(DisplayName = "Extra Large (150%)")
};


// =========================================================
// WEATHER
// =========================================================

/**
 * Weather types that can be active in a zone.
 * Defined here (not in VWeatherSystem.h) so that VZoneData and other data assets
 * can reference weather without pulling in the full subsystem header.
 *
 * Numeric modifiers (WeatherElementBonus, etc.) are in VGameConstants.h.
 */
UENUM(BlueprintType)
enum class EVWeatherType : uint8
{
    /** No weather effects — baseline combat state */
    Clear       UMETA(DisplayName = "Clear"),

    /** Overcast — no elemental modifiers, slight ambient dimming */
    Cloudy      UMETA(DisplayName = "Cloudy"),

    /**
     * Rain — Water spells +10% damage, Fire spells -10% damage.
     * Clears Burn status on all combatants at turn start.
     */
    Rain        UMETA(DisplayName = "Rain"),

    /**
     * Storm — Air spells +10% damage. Lightning-element skills (Stormcaller)
     * gain +10% as well. Heavy rain also applies Rain's Fire penalty.
     */
    Storm       UMETA(DisplayName = "Storm"),

    /**
     * Snow — Ice spells +10% damage. Ground-based movement slowed.
     * Applies Slow status to non-flying enemies at battle start.
     */
    Snow        UMETA(DisplayName = "Snow"),

    /**
     * Fog — All combatants suffer -15% accuracy.
     * Night encounters during Fog have +1 enemy spawn.
     */
    Fog         UMETA(DisplayName = "Fog"),

    /**
     * Sandstorm — Earth spells +10% damage. All combatants -15% accuracy.
     * Appears only in Keldrath (desert kingdom).
     */
    Sandstorm   UMETA(DisplayName = "Sandstorm"),

    /**
     * Blizzard — Ice spells +10% damage. All combatants -25% accuracy.
     * Appears only in Rimfrost (ice kingdom) in winter months.
     */
    Blizzard    UMETA(DisplayName = "Blizzard")
};


// =========================================================
// CHARACTER STATS STRUCT
// =========================================================

/**
 * All base stats for a character.
 * Used by VBaseCharacter and serialized in the save system.
 */
USTRUCT(BlueprintType)
struct FVCharacterStats
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float MaxHP = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float CurrentHP = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float MaxMP = 50.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float CurrentMP = 50.0f;

    /** Physical attack power */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float ATK = 10.0f;

    /** Physical defense */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float DEF = 10.0f;

    /** Speed — determines turn order in combat */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float SPD = 10.0f;

    /** Magic attack power */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float MAG = 10.0f;

    /** Elemental resistance */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float RES = 10.0f;

    /**
     * Hit-chance multiplier (1.0 = 100% base accuracy).
     * Status effects reduce this at runtime:
     *   Dizzy: Accuracy *= (1 - DizzyAccuracyPenalty)  → ×0.70
     *   Blind: Accuracy *= (1 - BlindAccuracyPenalty)  → ×0.60
     * Weather penalties (Fog, Sandstorm, Blizzard) are applied separately by
     * VWeatherSystem::GetAccuracyPenalty() at the moment a skill is executed.
     * Equipment and skills can raise this above 1.0 to offset penalties.
     *
     * Phase 98 addition — closes the Phase 4 TODO in VStatusEffectManager.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float Accuracy = 1.0f;

    /** Current level (1–30 standard, 1–50 in NG+) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
    int32 Level = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
    float CurrentXP = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
    float XPToNextLevel = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
    int32 SkillPointsAvailable = 0;

    /**
     * The stat chosen by the player at Level 30 (Full Mastery landmark).
     * Once set, VStatRecalculationSystem applies a retroactive S-tier growth
     * bonus to this stat for all levels gained up to 30.
     * EVCharacterStatID::None means the choice has not been made yet.
     * Only meaningful on the protagonist — companions do not have Full Mastery.
     *
     * IMPORTANT: this field must be persisted. VSaveManager reads it from
     * FVCharacterStats and writes it back when saving.
     *
     * Phase 70 addition.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
    EVCharacterStatID FullMasteryStat = EVCharacterStatID::None;
};


// =========================================================
// STATUS EFFECT INSTANCE
// =========================================================

/**
 * A single active status effect on a character.
 * The StatusEffectManager holds a TArray of these per character.
 */
USTRUCT(BlueprintType)
struct FVStatusEffectInstance
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Status Effect")
    EVStatusEffect Type = EVStatusEffect::None;

    /** Turns remaining before this effect expires (0 = permanent until cleared) */
    UPROPERTY(BlueprintReadOnly, Category = "Status Effect")
    int32 TurnsRemaining = 0;

    /** For NullriftStack only — current stack count */
    UPROPERTY(BlueprintReadOnly, Category = "Status Effect")
    int32 Stacks = 1;

    /** Who applied this effect (for damage attribution) */
    UPROPERTY(BlueprintReadOnly, Category = "Status Effect")
    TWeakObjectPtr<AActor> Instigator;
};


// =========================================================
// COMPANION IDs (as FNames for use in maps)
// =========================================================

// Use these constants when referencing companions by ID.
// Avoids typos from raw string literals throughout the codebase.
namespace VCompanionIDs
{
    const FName Keth        = FName("Keth");
    const FName Seriva      = FName("Seriva");
    const FName Voss        = FName("Voss");
    const FName Sylara      = FName("Sylara");
    const FName Cassin      = FName("Cassin");
    const FName Talvara     = FName("Talvara");
    const FName Essa        = FName("Essa");
    const FName Davan       = FName("Davan");
}


// =========================================================
// KINGDOM IDs
// =========================================================

/**
 * FName identifiers for the 9 kingdoms of Valdruun.
 * Used by VAudioManager to look up regional music data assets,
 * and by any future system that needs to identify a kingdom without
 * coupling to race or city data.
 *
 * The 9 kingdoms map to the 9 elemental identities:
 *   Selmyra    → human/None    Rimvael     → Ice
 *   Aethori    → Air           MarenCourt  → Water
 *   Embral     → Fire          Durmghal    → Earth
 *   Lumaveth   → Light         Noxvael     → Shadow
 *   Ferakhul   → Ferali/None
 */
namespace VKingdomIDs
{
    const FName Selmyra    = FName("Selmyra");    // Human heartland, None element
    const FName Rimvael    = FName("Rimvael");    // Ice kingdom
    const FName Aethori    = FName("Aethori");    // Air kingdom — sky islands
    const FName MarenCourt = FName("MarenCourt"); // Water kingdom — tidal coast
    const FName Embral     = FName("Embral");     // Fire kingdom
    const FName Durmghal   = FName("Durmghal");   // Earth/dwarven underhome
    const FName Lumaveth   = FName("Lumaveth");   // Light/fae kingdom
    const FName Noxvael    = FName("Noxvael");    // Shadow kingdom — underground
    const FName Ferakhul   = FName("Ferakhul");   // Beastkin territory
}


// =========================================================
// CITY IDs
// =========================================================

namespace VCityIDs
{
    // ── Selmyra ──────────────────────────────────────────────────────────────
    inline const FName Firstaria    = FName("Firstaria");
    inline const FName Traderna     = FName("Traderna");
    inline const FName Fraterna     = FName("Fraterna");

    // ── Rimvael ──────────────────────────────────────────────────────────────
    inline const FName Frostmark    = FName("Frostmark");
    inline const FName Iceveil      = FName("Iceveil");
    inline const FName Vethkarr     = FName("Vethkarr");

    // ── Aethori ──────────────────────────────────────────────────────────────
    inline const FName Gusthaven    = FName("Gusthaven");
    inline const FName Cloudfall    = FName("Cloudfall");
    inline const FName Solanthi     = FName("Solanthi");

    // ── Maren ────────────────────────────────────────────────────────────────
    inline const FName Shallowfen   = FName("Shallowfen");
    inline const FName Tidegate     = FName("Tidegate");
    inline const FName Thymerel     = FName("Thymerel");

    // ── Embral ───────────────────────────────────────────────────────────────
    inline const FName Cinderhollow = FName("Cinderhollow");
    inline const FName Scorchwall   = FName("Scorchwall");
    inline const FName Korratheum   = FName("Korratheum");

    // ── Durmghal ─────────────────────────────────────────────────────────────
    inline const FName Deepvein     = FName("Deepvein");
    inline const FName Irongate     = FName("Irongate");
    inline const FName DurmghalDeep = FName("DurmghalDeep");

    // ── Lumaveth ─────────────────────────────────────────────────────────────
    inline const FName Dawnmere     = FName("Dawnmere");
    inline const FName TheFirstlight= FName("TheFirstlight");
    inline const FName LumavethPrime= FName("LumavethPrime");

    // ── Noxvael ──────────────────────────────────────────────────────────────
    inline const FName Veilwatch    = FName("Veilwatch");
    inline const FName Duskfall     = FName("Duskfall");
    inline const FName NoxvaelDepths= FName("NoxvaelDepths");

    // ── Ferakhul ─────────────────────────────────────────────────────────────
    inline const FName Pridefields  = FName("Pridefields");
    inline const FName Thornreach   = FName("Thornreach");
    inline const FName Maulvast     = FName("Maulvast");

    // ── Legacy names (kept for compatibility) ────────────────────────────────
    inline const FName Vaerholm     = FName("Vaerholm");
    inline const FName Durmvast     = FName("Durmvast");
    inline const FName Kelvoss      = FName("Kelvoss");
    inline const FName Aethonvel    = FName("Aethonvel");
    inline const FName Rimvalrest   = FName("Rimvalrest");
    inline const FName Marecove     = FName("Marecove");
    inline const FName Noxhaven     = FName("Noxhaven");
    inline const FName Ferakhulgate = FName("Ferakhulgate");
}


// =========================================================
// PET SYSTEM (Phase 15)
// =========================================================

/**
 * Which pet species this data asset represents.
 * Used by Blueprint subclasses to select the correct animation set and ability.
 */
UENUM(BlueprintType)
enum class EVPetType : uint8
{
    Cat  UMETA(DisplayName = "Cat"),   // Kenai — Nekomata three-tailed cat
    Dog  UMETA(DisplayName = "Dog")    // Diesel — Barghest phantom hound
};

/**
 * Overworld behavior states for a pet companion actor.
 * The state machine is ticked every frame in AVPetCompanionActor.
 *
 *  Inactive  → Following  (on spawn, if protagonist is valid)
 *  Following → Idle       (protagonist stationary for PetIdleTimeoutSeconds)
 *  Idle      → Following  (protagonist moves again)
 *  Any state → teleport   (distance > PetTeleportDistanceThreshold — no state change,
 *                          actor location is set directly then continues normal state)
 */
UENUM(BlueprintType)
enum class EVPetState : uint8
{
    Inactive    UMETA(DisplayName = "Inactive"),    // Not spawned / hidden
    Following   UMETA(DisplayName = "Following"),   // Trotting behind player via trail
    Idle        UMETA(DisplayName = "Idle"),         // Sitting — player has been still
    PickedUp    UMETA(DisplayName = "PickedUp")      // Carried on player (future anim hook)
};


// =========================================================
// OVERWORLD PARTY TRAIL (Phase 15B)
// =========================================================

/**
 * Identifies which slot in the shared breadcrumb trail a follower occupies.
 *
 * Each slot reads a different index into the protagonist's position history,
 * so each follower appears to walk the exact same path but at a staggered delay.
 * Lateral offsets are applied per-slot to prevent everyone stacking in one line.
 *
 * Slot breadcrumb index = (slot ordinal + 1) × ValdruunConstants::TrailSlotIndexSpacing:
 *   CompanionSlot0 = index 55  (≈0.9s lag at 60fps)
 *   CompanionSlot1 = index 110 (≈1.8s lag)
 *   CompanionSlot2 = index 165 (≈2.8s lag)
 *   PetSlot0       = index 220 (≈3.7s lag) — Kenai
 *   PetSlot1       = index 275 (≈4.6s lag) — Diesel
 *
 * See VOverworldFollowSubsystem for usage.
 */
UENUM(BlueprintType)
enum class EVTrailSlot : uint8
{
    CompanionSlot0  UMETA(DisplayName = "Companion Slot 0"),  // First companion in party
    CompanionSlot1  UMETA(DisplayName = "Companion Slot 1"),  // Second companion in party
    CompanionSlot2  UMETA(DisplayName = "Companion Slot 2"),  // Third companion in party
    PetSlot0        UMETA(DisplayName = "Pet Slot 0"),         // Kenai (or first active pet)
    PetSlot1        UMETA(DisplayName = "Pet Slot 1")          // Diesel (or second active pet)
};


// =========================================================
// ACHIEVEMENT SYSTEM (Phase 21)
// =========================================================

/**
 * The nine categories that group the 22 achievements in Valdruun.
 * Displayed as filter tabs in the achievement menu screen.
 * Each category has a matching UVAchievementCategoryData DataAsset.
 */
UENUM(BlueprintType)
enum class EVAchievementCategory : uint8
{
    Story           UMETA(DisplayName = "Story"),           // Completing the main narrative
    Choice          UMETA(DisplayName = "Choice"),          // Major decision outcomes
    Relationship    UMETA(DisplayName = "Relationship"),    // Companion approval milestones
    Combat          UMETA(DisplayName = "Combat"),          // Battle-specific feats
    Exploration     UMETA(DisplayName = "Exploration"),     // World discovery and collection
    Guild           UMETA(DisplayName = "Guild"),           // Unveiled Network progression
    Challenge       UMETA(DisplayName = "Challenge"),       // Difficult optional conditions
    Secret          UMETA(DisplayName = "Secret"),          // Hidden — shows ??? until unlocked
    Endgame         UMETA(DisplayName = "Endgame")          // Finale and NG+ milestones
};

/**
 * Rarity tier for an achievement — determines the weight and visual flair
 * of the unlock notification.
 *
 * Rarity does NOT affect gameplay — it is purely a prestige indicator.
 * All achievements available on all difficulty settings (GDD § 4.1).
 */
UENUM(BlueprintType)
enum class EVAchievementRarity : uint8
{
    Common  UMETA(DisplayName = "Common"),   // Standard — story milestones and basics
    Rare    UMETA(DisplayName = "Rare"),     // Requires noticeable effort or care
    Epic    UMETA(DisplayName = "Epic"),     // Challenging or missable feats
    Secret  UMETA(DisplayName = "Secret")   // Hidden achievements — always Epic level
};

/**
 * Which popup animation plays when this achievement is unlocked.
 * VAchievementWidget Blueprint selects the animation based on this value.
 *
 *  Standard  — Simple slide-in, icon + name, standard duration
 *  Dramatic  — Longer pause, full-screen flash for a beat (blocked by bReducedVisualEffects)
 *  Secret    — Special reveal animation showing ??? then dissolving to the real name
 */
UENUM(BlueprintType)
enum class EVUnlockAnimation : uint8
{
    Standard    UMETA(DisplayName = "Standard"),    // Normal unlock notification
    Dramatic    UMETA(DisplayName = "Dramatic"),    // Epic/story beats — brief screen flash
    Secret      UMETA(DisplayName = "Secret")       // Secrets: ??? → reveal animation
};


// =========================================================
// CODEX CATEGORIES (Phase 24)
// =========================================================

/**
 * The 9 thematic categories in the Codex / Lore system.
 * Each category has its own tab in VCodexWidget and a
 * corresponding UVCodexCategoryData display asset.
 *
 * Unlock gating varies by category:
 *   Kingdoms         — visiting the kingdom for the first time
 *   Races            — recruiting a companion of that race, or visiting that kingdom
 *   TheSeraphveil    — unlocks progressively as the story truth is revealed
 *   MagicAndLeyLines — found in the world, given by Loomkeeper NPCs
 *   TheThreeReligions — visiting temples, dialogue with priests
 *   TheVethranAge    — playing Memory Stones (via SetsFlag on VMemoryStoneData)
 *   Companions       — recruiting each companion
 *   NullriftAndAnchors — quest progression and Nullrift exposure events
 *   TheArchons       — defeating each Archon boss
 *
 * GDD reference: § 1 (Vethran Age), § 3 (Seraphveil), § 4 (Religions), § 5 (Magic)
 * Phase 24 — Codex / Lore System
 */
UENUM(BlueprintType)
enum class EVCodexCategory : uint8
{
    Kingdoms            UMETA(DisplayName = "The Nine Kingdoms"),
    Races               UMETA(DisplayName = "Races of Valdruun"),
    TheSeraphveil       UMETA(DisplayName = "The Seraphveil"),
    MagicAndLeyLines    UMETA(DisplayName = "Magic & Ley Lines"),
    TheThreeReligions   UMETA(DisplayName = "The Three Religions"),
    TheVethranAge       UMETA(DisplayName = "The Vethran Age"),
    Companions          UMETA(DisplayName = "Companions"),
    NullriftAndAnchors  UMETA(DisplayName = "Nullrift & The Anchors"),
    TheArchons          UMETA(DisplayName = "The Archons")
};


// =============================================================================
// PHASE 25 — SPAWN SYSTEM
// =============================================================================

/**
 * EVRespawnCondition
 *
 * Controls when (and whether) a VSpawnVolume repopulates its enemies.
 *
 * GDD rule: enemies should NOT respawn continuously — that enables infinite
 * grinding loops. The safe default is OnChapterTransition. Never is for
 * boss zones. OnPlayerDistance is for specific overworld roaming zones
 * where the designer explicitly wants encounter refresh on player exit.
 *
 * Phase 25 — Spawn System
 */
UENUM(BlueprintType)
enum class EVRespawnCondition : uint8
{
    /** Enemies never respawn after being defeated. Use for boss zones and
     *  scripted one-time encounters. The volume stays empty permanently
     *  once all enemies are killed. */
    Never               UMETA(DisplayName = "Never"),

    /** Enemies respawn only when the chapter advances.
     *  This is the GDD-preferred default — it prevents grinding while still
     *  refilling zones naturally as the story progresses.
     *  VSpawnManager::TriggerChapterTransitionRespawn() handles this. */
    OnChapterTransition UMETA(DisplayName = "On Chapter Transition"),

    /** Enemies respawn when the player travels far enough away from the zone
     *  (>= SpawnPlayerExitRadius in VGameConstants.h) and then returns.
     *  Use sparingly — only for specific roaming overworld zones where
     *  the designer explicitly wants encounter refresh on re-entry. */
    OnPlayerDistance    UMETA(DisplayName = "On Player Distance")
};


/**
 * EVArenaType
 *
 * The physical setting of a combat encounter. Used by VEncounterData to
 * tell the battle system what background, lighting, and layout to load,
 * and by VCameraManager to apply the correct combat camera profile.
 *
 * Phase 25 — Spawn System
 */
UENUM(BlueprintType)
enum class EVArenaType : uint8
{
    /** Open outdoor environment — fields, roads, ruins.
     *  Standard camera height and no ceiling constraint. */
    Outdoor         UMETA(DisplayName = "Outdoor"),

    /** Interior dungeon corridor or chamber.
     *  Tighter camera FOV, dungeon-specific lighting. */
    Dungeon         UMETA(DisplayName = "Dungeon"),

    /** City street or indoor building encounter.
     *  Urban environment, NPC spectators possible in Blueprint. */
    City            UMETA(DisplayName = "City"),

    /** Dedicated boss arena chamber.
     *  Activates boss camera mode (SetBossFightMode) and boss music. */
    BossChamber     UMETA(DisplayName = "Boss Chamber")
};


/**
 * EVTimeOfDayMask
 *
 * Bitmask flags used by VSpawnVolume::TimeOfDayMask to specify which
 * time zones allow enemy spawning. OR the flags together in the editor.
 *
 * Ordinal values map to bit indices — e.g. Dawn = 0 means bit 0 (value 0x01).
 * This matches EVTimeZone ordinals so CanSpawnNow() can convert directly:
 *   allowed = (TimeOfDayMask & (1 << static_cast<int32>(CurrentZone))) != 0
 *
 * Default: all 4 bits set (spawns in all time zones).
 *
 * Phase 25 — Spawn System
 */
UENUM(BlueprintType, meta=(Bitflags, UseEnumValuesAsMaskValuesInEditor="true"))
enum class EVTimeOfDayMask : uint8
{
    /** Spawns allowed during Dawn (6–8 AM in-game). */
    Dawn    = 0 UMETA(DisplayName = "Dawn"),

    /** Spawns allowed during Day (8 AM–6 PM in-game). */
    Day     = 1 UMETA(DisplayName = "Day"),

    /** Spawns allowed during Dusk (6–8 PM in-game). */
    Dusk    = 2 UMETA(DisplayName = "Dusk"),

    /** Spawns allowed during Night (8 PM–6 AM in-game). */
    Night   = 3 UMETA(DisplayName = "Night")
};
ENUM_CLASS_FLAGS(EVTimeOfDayMask);


// =============================================================================
// PHASE 26 — NPC SYSTEM
// =============================================================================

/**
 * EVNPCType
 *
 * The functional role of a named or generic NPC in the world.
 * Determines which components are attached to AVNPCCharacter and
 * which interaction prompt the player sees.
 *
 * KeyNPC is a special designation for named story-critical characters
 * (Elder Bram, Lord Serath, Aveth) — they ignore RequiredStanding gates
 * and are never despawned during level transitions.
 *
 * Phase 26 — NPC System
 */
UENUM(BlueprintType)
enum class EVNPCType : uint8
{
    Generic         UMETA(DisplayName = "Generic"),           // Ambient NPC, dialogue only
    Shopkeeper      UMETA(DisplayName = "Shopkeeper"),        // Has VShopkeeperComponent
    GuildContact    UMETA(DisplayName = "Guild Contact"),     // Has VGuildContactComponent
    QuestGiver      UMETA(DisplayName = "Quest Giver"),       // Starts a quest on interact
    Innkeeper       UMETA(DisplayName = "Innkeeper"),         // Registered at AVInnInteractable
    Blacksmith      UMETA(DisplayName = "Blacksmith"),        // Shopkeeper variant — weapons/armor
    Alchemist       UMETA(DisplayName = "Alchemist"),         // Shopkeeper variant — consumables
    Runesoul        UMETA(DisplayName = "Runesoul"),          // Shopkeeper variant — enchanting mats
    TravelingMerchant UMETA(DisplayName = "Traveling Merchant"), // Fettlewick — itinerant rare shop
    KeyNPC          UMETA(DisplayName = "Key NPC")            // Story-critical; never despawns
};


/**
 * EVShopTier
 *
 * The quality tier of a shopkeeper's inventory.
 * Higher tiers carry rarer items and are found in larger cities.
 * Resonant tier is only accessible if the player is Revered (or has Black Market access).
 *
 * GDD § 8.2 — Economy: "shop quality scales with city importance."
 * Phase 26 — NPC System
 */
UENUM(BlueprintType)
enum class EVShopTier : uint8
{
    Iron        UMETA(DisplayName = "Iron"),        // Hamlet shops — basic consumables
    Bronze      UMETA(DisplayName = "Bronze"),      // Town shops — standard equipment
    Silver      UMETA(DisplayName = "Silver"),      // Capital shops — quality gear
    Gold        UMETA(DisplayName = "Gold"),        // Rare specialists — high-end stock
    Resonant    UMETA(DisplayName = "Resonant")     // Secret tier — Revered / Black Market only
};


/**
 * EVActionIntentType
 *
 * Telegraphs what action an enemy intends to take on their next turn.
 * Shown as a small icon overlay on the enemy's portrait in VTurnPortraitWidget.
 *
 * Availability is difficulty-gated (Phase 33 — Combat Turn Order Widget):
 *   The Woven Path:  Always shown for all enemies.
 *   The Unveiled:    Only shown when earned (Hunter's Mark, Foresight,
 *                    Resonance Scan, or prior Bestiary entry for this enemy).
 *   The Nullborn:    Never shown except PhaseTransition (fairness rule).
 *
 * PhaseTransition is shown on ALL difficulties 2 turns before an Archon
 * crosses a HP phase threshold — players need time to prepare.
 *
 * Phase 33 — Combat Turn Order Widget
 */
UENUM(BlueprintType)
enum class EVActionIntentType : uint8
{
    Unknown         UMETA(DisplayName = "Unknown"),          // No data — icon hidden
    PhysicalAttack  UMETA(DisplayName = "Physical Attack"),  // Sword icon
    MagicAttack     UMETA(DisplayName = "Magic Attack"),     // Magic circle icon
    AoEAttack       UMETA(DisplayName = "AoE Attack"),       // Expanding circle icon
    Buff            UMETA(DisplayName = "Buff"),             // Upward arrow icon
    Guard           UMETA(DisplayName = "Guard"),            // Shield icon
    HighDamage      UMETA(DisplayName = "High Damage"),      // Skull icon — telegraphed heavy hit
    NullAttack      UMETA(DisplayName = "Null Attack"),      // Silver-white pulse icon
    Summon          UMETA(DisplayName = "Summon"),           // Spawn icon
    PhaseTransition UMETA(DisplayName = "Phase Transition")  // Warning diamond — boss only
};


/**
 * EVChainTargets
 *
 * Who is affected when a chain reaction fires its bonus effect.
 * Set on UVChainReactionData::AffectedTargets — VChainReactionTracker
 * passes this to the battle manager so it knows how to apply the chain bonus.
 *
 * Phase 34 — Chain Reaction Tracker
 */
UENUM(BlueprintType)
enum class EVChainTargets : uint8
{
    Single  UMETA(DisplayName = "Single Target"), // Only the direct target of the triggering hit
    Row     UMETA(DisplayName = "Entire Row"),     // All enemies in the same battle row as the target
    All     UMETA(DisplayName = "All Enemies")     // Every living enemy on the field
};


// =============================================================================
// PHASE 36 — ZONE & LEVEL MANAGER
// =============================================================================

/**
 * EVKingdom
 *
 * The nine kingdoms of Valdruun, plus None for unclaimed / border territory.
 * Each kingdom has a distinct elemental identity that governs regional weather,
 * enemy types, and ley line resonance in that area.
 *
 * Kingdom → Dominant Element mapping (GDD § 1 — World Overview):
 *   Selmyra    → None     (human heartland — politically neutral, no dominant element)
 *   Rimvael    → Ice      (ice kingdom — perpetual winter, frozen tundra)
 *   Aethori    → Air      (sky islands — floating landmasses, wind magic)
 *   MarenCourt → Water    (tidal coast — reef cities, tidal temples)
 *   Embral     → Fire     (volcanic kingdom — forge cities, ember plains)
 *   Durmghal   → Earth    (dwarven underhome — underground halls, stone magic)
 *   Lumaveth   → Light    (fae kingdom — crystal forests, dawn rituals)
 *   Noxvael    → Shadow   (shadow kingdom — underground cities, veil magic)
 *   Ferakhul   → None     (beastkin territory — primal lands, no dominant magic)
 *
 * Used by: UVZoneData, UVKingdomDisplayData, UVZoneManager (EVKingdom→FName conversion)
 * GDD reference: § 1 — World Overview, § 2 — Nine Kingdoms
 * Phase 36 — Zone & Level Manager
 */
UENUM(BlueprintType)
enum class EVKingdom : uint8
{
    None        UMETA(DisplayName = "None"),           // Unclaimed / border territory
    Selmyra     UMETA(DisplayName = "Selmyra"),        // Human heartland — None element
    Rimvael     UMETA(DisplayName = "Rimvael"),        // Ice kingdom — perpetual winter
    Aethori     UMETA(DisplayName = "Aethori"),        // Air kingdom — sky islands
    MarenCourt  UMETA(DisplayName = "Maren Court"),    // Water kingdom — tidal coast
    Embral      UMETA(DisplayName = "Embral"),         // Fire kingdom — volcanic terrain
    Durmghal    UMETA(DisplayName = "Durmghal"),       // Earth / dwarven underhome
    Lumaveth    UMETA(DisplayName = "Lumaveth"),       // Light / fae crystal forests
    Noxvael     UMETA(DisplayName = "Noxvael"),        // Shadow kingdom — underground
    Ferakhul    UMETA(DisplayName = "Ferakhul")        // Beastkin territory — primal lands
};


/**
 * EVZoneType
 *
 * The functional category of a zone. Determines spawn rules, time-of-day
 * behaviour, and Nullrift damage rules without requiring per-zone overrides.
 *
 * Safe zones (City and SafeZone types):
 *   • No enemy spawn volumes active
 *   • No Nullrift passive damage to party members
 *   • Cities are always safe. Inns within cities are also safe.
 *
 * Dungeon zones:
 *   • Timeless — VTimeSubsystem is paused while the party is inside
 *   • Day/night NPC schedules do not advance inside dungeons
 *   • Time resumes when the party exits back to Overworld or City
 *
 * BossArena zones:
 *   • Treated as Dungeon for time purposes (timeless)
 *   • No ambient enemy spawns — only the boss encounter is active
 *   • Usually loaded as a separate level from the dungeon that contains it
 *
 * GDD reference: § 9 — Dungeon Design Standards, § 7 — City Structure
 * Phase 36 — Zone & Level Manager
 */
UENUM(BlueprintType)
enum class EVZoneType : uint8
{
    /** Urban hub zone. Always a safe zone — no enemy spawns, no Nullrift damage.
     *  Time continues normally inside cities. NPCs follow their schedules. */
    City        UMETA(DisplayName = "City"),

    /** Open outdoor zone between cities. Enemies may spawn. Time advances.
     *  Nullrift level and weather actively affect the player. */
    Overworld   UMETA(DisplayName = "Overworld"),

    /** Underground or enclosed dungeon. Timeless — VTimeSubsystem paused.
     *  Enemy spawns active. Nullrift can be at elevated starting levels. */
    Dungeon     UMETA(DisplayName = "Dungeon"),

    /** Dedicated boss encounter arena. Timeless (same as Dungeon).
     *  No ambient enemy spawns — only the encounter triggers the battle. */
    BossArena   UMETA(DisplayName = "Boss Arena"),

    /** Generic safe resting area (inn interior, campfire, rest point).
     *  No enemy spawns. No Nullrift damage. Time continues (not timeless). */
    SafeZone    UMETA(DisplayName = "Safe Zone")
};


/**
 * EVGameSpeedContext
 *
 * The four separate speed-multiplier contexts in VGameSpeedManager.
 * Each has its own speed setting so players can tune them independently.
 *
 * Phase 33 Patch B — Game Speed Multiplier System
 */
UENUM(BlueprintType)
enum class EVGameSpeedContext : uint8
{
    Combat    UMETA(DisplayName = "Combat"),    // Turn transitions, enemy action delays
    Dialogue  UMETA(DisplayName = "Dialogue"),  // Text scroll, auto-advance timer
    Overworld UMETA(DisplayName = "Overworld"), // Character animations out of combat
    Cutscene  UMETA(DisplayName = "Cutscene")   // Panel display duration in TypeB cinematics
};


/**
 * EVTargetScope
 *
 * Describes who a skill can target. Used by VInCombatSkillMenuWidget to
 * build the compact "Target:" line in the pre-confirm skill preview panel.
 *
 * Set by designers on UVSkillNode::TargetScope.
 *
 * Phase 33 Patch — Pre-Confirm Skill Preview
 * Phase 49 (VDamageCalculator) will consume this for AoE damage routing.
 */
UENUM(BlueprintType)
enum class EVTargetScope : uint8
{
    SingleEnemy    UMETA(DisplayName = "Single Enemy"),    // One enemy the player selects
    AllEnemies     UMETA(DisplayName = "All Enemies"),     // Every enemy on the field
    VanguardRow    UMETA(DisplayName = "Vanguard Row"),    // All enemies in Vanguard
    MidRow         UMETA(DisplayName = "Mid Row"),         // All enemies in Mid
    RearguardRow   UMETA(DisplayName = "Rearguard Row"),   // All enemies in Rearguard
    Self           UMETA(DisplayName = "Self"),            // Caster only
    SingleAlly     UMETA(DisplayName = "Single Ally"),     // One party member the player selects
    AllAllies      UMETA(DisplayName = "All Allies")       // Entire party
};


// =============================================================================
// BUFF / DEBUFF TYPES (Phase 50 — Skill Effect Executor)
// =============================================================================

/**
 * EVBuffStatTarget
 *
 * Which stat a buff or debuff modifies.
 * Used by FVActiveBuff to know which field of FVCharacterStats to adjust.
 * Applied as: EffectiveStat = BaseStat * (1.0 + Multiplier) in GetStatWithModifiers().
 */
UENUM(BlueprintType)
enum class EVBuffStatTarget : uint8
{
    ATK        UMETA(DisplayName = "ATK"),        // Physical attack power
    DEF        UMETA(DisplayName = "DEF"),        // Physical defense
    SPD        UMETA(DisplayName = "SPD"),        // Speed (turn order)
    MAG        UMETA(DisplayName = "MAG"),        // Magic attack power
    RES        UMETA(DisplayName = "RES"),        // Magic defense
    CritChance UMETA(DisplayName = "CritChance") // Critical hit chance (additive %)
};

/**
 * FVActiveBuff
 *
 * A temporary stat modifier granted by a buff skill.
 * Stored in AVBaseCharacter::ActiveBuffs.
 * Ticked down by VCombatComponent at the start of each of the owner's turns.
 *
 * Applied by UVSkillEffectBuff::Execute().
 * Read by AVBaseCharacter::GetStatWithModifiers() (Phase 51 will wire this).
 *
 * BuffID uses SkillNodeID + stat name to prevent duplicate stacking:
 *   e.g. "Warcry_ATK" — casting Warcry again refreshes, doesn't double-stack.
 *
 * GDD reference: § 5 (Skill System — buff skills), § 7 (Mirrorclad class)
 * Phase 50 — Skill Effect Executor
 */
USTRUCT(BlueprintType)
struct FVActiveBuff
{
    GENERATED_BODY()

    /** Unique name that prevents duplicate stacking (SkillNodeID + "_" + StatName). */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    FName BuffID;

    /** Which stat this buff modifies. */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    EVBuffStatTarget StatTarget = EVBuffStatTarget::ATK;

    /** Fractional multiplier: positive = buff, negative = debuff.
     *  Applied as EffectiveStat = BaseStat * (1.0 + Multiplier).
     *  Example: 0.25 adds 25%, -0.20 removes 20%. */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    float Multiplier = 0.0f;

    /** Turns remaining on this buff. Decremented by VCombatComponent. */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    int32 TurnsRemaining = 0;

    /** True if this came from an enemy skill (debuff on a party member).
     *  UI shows debuffs in red, buffs in blue. */
    UPROPERTY(BlueprintReadOnly, Category = "Buff")
    bool bIsDebuff = false;
};


// =============================================================================
// QTE PARRY (Phase 49 extension — QTE Parry System)
// =============================================================================

/**
 * EVQTEPromptButton
 *
 * The four button types used in the QTE parry sequence.
 * Maps to face buttons: A/B/X/Y (Xbox) or Cross/Circle/Square/Triangle (PlayStation).
 * The game generates a random 3-button sequence from these four values each time
 * an enemy attack commits and the parry window opens.
 *
 * Blueprint UI: display as coloured icons matching the platform's controller face buttons.
 *   ButtonA = Blue  (Cross / A)
 *   ButtonB = Red   (Circle / B)
 *   ButtonC = Pink  (Square / X)
 *   ButtonD = Yellow(Triangle / Y)
 *
 * GDD reference: § 3.1 — Parry (QTE variant)
 */
UENUM(BlueprintType)
enum class EVQTEPromptButton : uint8
{
    ButtonA  UMETA(DisplayName = "Button A"),  // Cross / A  — Blue
    ButtonB  UMETA(DisplayName = "Button B"),  // Circle / B — Red
    ButtonC  UMETA(DisplayName = "Button C"),  // Square / X — Pink
    ButtonD  UMETA(DisplayName = "Button D")   // Triangle/Y — Yellow
};


// =============================================================================
// PHASE 59 — BLUEPRINT EVENT HOOK LIBRARY
// =============================================================================

/**
 * EVTraversalPathType
 *
 * The type of overworld traversal the party is currently performing.
 * Passed to TriggerTraversalStarted() in VBlueprintEventLibrary and stored
 * as transient state on UVGameEventDispatcher (no save entry needed — state
 * resets naturally on zone transition or zone load).
 *
 * Used by Blueprint animation controllers and VBlueprintQueryLibrary::IsTraversing().
 *
 * Phase 59 — Blueprint Event Hook Library
 */
UENUM(BlueprintType)
enum class EVTraversalPathType : uint8
{
    /** Normal overworld walking — standard character animation. */
    Standard   UMETA(DisplayName = "Standard"),

    /** Phase 59 generic — vertical traversal. Kept for backward compat.
     *  Prefer Climb or Descend for new content. */
    Climbing   UMETA(DisplayName = "Climbing"),

    /** Submerged movement — reduced speed, breath meter active.
     *  VBlueprintQueryLibrary::IsUnderwater() returns true while this is active. */
    Underwater UMETA(DisplayName = "Underwater"),

    /** Phase 59 generic — aerial traversal. Kept for backward compat.
     *  Prefer WindCurrent for new content. */
    Aerial     UMETA(DisplayName = "Aerial"),

    // -------------------------------------------------------------------------
    // Phase 80 — Guided Traversal System (8 specific types)
    // -------------------------------------------------------------------------

    /** Upward cliff / ladder / vine path. Maps to EVAnimationState::ClimbUp.
     *  Used in Ferakhul, Lumaveth, and Durmghal cliff sections. */
    Climb          UMETA(DisplayName = "Climb"),

    /** Downward cliff / ladder path. Maps to EVAnimationState::ClimbDown.
     *  Same spline format as Climb but motion goes bottom-to-top anchor. */
    Descend        UMETA(DisplayName = "Descend"),

    /** Rope bridge or tightrope crossing. Maps to EVAnimationState::RopeCross.
     *  Used in Aethori mountain passes. Galeborn passive gives +30% speed. */
    RopeBridge     UMETA(DisplayName = "Rope Bridge"),

    /** Wind current carrier — Aethori sky platforms. Maps to EVAnimationState::WindFloat.
     *  Galeborn passive gives +30% speed via TraversalGalbornWindBonus constant. */
    WindCurrent    UMETA(DisplayName = "Wind Current"),

    /** Mine lift platform (vertical transport). Maps to EVAnimationState::LiftRide.
     *  Used in Durmghal. Ascent uses TraversalLiftAscendMultiplier (0.5f = 2x duration). */
    MineLift       UMETA(DisplayName = "Mine Lift"),

    /** Root-climb traversal — Lumaveth and Ferakhul ancient-tree paths.
     *  Maps to EVAnimationState::RootClimb. Diagonal spline sections. */
    RootClimb      UMETA(DisplayName = "Root Climb"),

    /** Ice ledge shuffle — Rimvael frozen cliff traverse.
     *  Maps to EVAnimationState::IceLedge. Horizontal ledge splines only. */
    IceLedge       UMETA(DisplayName = "Ice Ledge"),

    /** Shadow-step descent — Noxvael vertical plunge sections.
     *  Maps to EVAnimationState::ShadowDescend. Fast; no blocking. */
    ShadowDescend  UMETA(DisplayName = "Shadow Descend")
};


// =============================================================================
// PHASE 80 — GUIDED TRAVERSAL SYSTEM
// =============================================================================

/**
 * EVLiftState
 *
 * Finite state machine for VLiftActor (mine lift / platform lift).
 * The lift cycles: AtBottom → Ascending → AtTop → Descending → AtBottom.
 * Ascent uses TraversalLiftAscendMultiplier (0.5f) making it twice as slow
 * as descent. Tick is only enabled while in Ascending or Descending state.
 *
 * Phase 80 — Guided Traversal System
 */
UENUM(BlueprintType)
enum class EVLiftState : uint8
{
    /** Lift is stationary at its lower platform — ready to board. */
    AtBottom   UMETA(DisplayName = "At Bottom"),

    /** Lift is moving upward. Duration = TraversalDuration / TraversalLiftAscendMultiplier. */
    Ascending  UMETA(DisplayName = "Ascending"),

    /** Lift is stationary at its upper platform — ready to board. */
    AtTop      UMETA(DisplayName = "At Top"),

    /** Lift is moving downward. Duration = TraversalDuration (base). */
    Descending UMETA(DisplayName = "Descending")
};


// =============================================================================
// PHASE 68 — BUTTON PROMPTS & INVENTORY SORT
// =============================================================================

/**
 * EVInputDeviceType
 *
 * The three supported input device families in Valdruun.
 * AVValdruunPlayerController detects the current device by overriding InputKey()
 * and broadcasts OnInputDeviceChanged whenever the active family switches.
 *
 * VButtonPromptWidget subscribes to that delegate and swaps its icon from
 * the correct FVButtonIconSet inside UVButtonPromptLibrary.
 *
 * PlayStation vs Xbox is not detectable at the UE5 key level — the
 * bIsPlayStationPlatform bool on AVValdruunPlayerController is the authoring-time
 * gate that selects between the two gamepad icon sets.
 *
 * Phase 68 — Button Prompt System
 */
UENUM(BlueprintType)
enum class EVInputDeviceType : uint8
{
    /** Keyboard and mouse input (WASD, Space, E, mouse buttons). */
    KeyboardMouse      UMETA(DisplayName = "Keyboard / Mouse"),

    /** Xbox gamepad input (A, B, X, Y, LB, RB, LT, RT, etc.). */
    XboxGamepad        UMETA(DisplayName = "Xbox Gamepad"),

    /** PlayStation gamepad input (Cross, Circle, Square, Triangle, L1, R1, etc.). */
    PlayStationGamepad UMETA(DisplayName = "PlayStation Gamepad")
};

/**
 * EVInventorySortMode
 *
 * The five sort modes available in VInventoryWidget.
 * C++ handles Default (flat array) and ByQuantityDescending (pure count sort).
 * ByType, ByNameAscending, and ByValueDescending require DataAsset lookups
 * via UVDataRegistry and are delegated to Blueprint (Phase 58 pattern).
 *
 * VInventoryWidget::NotifySortModeChanged() stores this and calls RefreshDisplay()
 * so Blueprint can read CurrentSortMode inside PopulateItemGrid and apply
 * the correct sort strategy.
 *
 * Phase 68 — Inventory Sort
 */
UENUM(BlueprintType)
enum class EVInventorySortMode : uint8
{
    /** No sort applied — flat TMap iteration order (hash-based, not deterministic). */
    Default              UMETA(DisplayName = "Default (Acquisition Order)"),

    /** Sort by EVItemType (Consumable, KeyItem, Material, etc.).
     *  Requires DataAsset lookup — Blueprint resolves via UVDataRegistry. */
    ByType               UMETA(DisplayName = "By Type"),

    /** Sort alphabetically by UVItemData::DisplayName (A–Z).
     *  Requires DataAsset lookup — Blueprint resolves via UVDataRegistry. */
    ByNameAscending      UMETA(DisplayName = "By Name (A–Z)"),

    /** Sort by UVItemData::GoldValue, highest first.
     *  Requires DataAsset lookup — Blueprint resolves via UVDataRegistry. */
    ByValueDescending    UMETA(DisplayName = "By Value (High–Low)"),

    /** Sort by stack count, highest first.
     *  Pure C++ — no DataAsset lookup. Use GetItemsSortedByQuantity(true). */
    ByQuantityDescending UMETA(DisplayName = "By Quantity (High–Low)")
};

/**
 * FVItemEntry
 *
 * A Blueprint-friendly flat item row used by VInventoryComponent's sort API.
 * Replaces TPair<FName, int32> for Blueprint-accessible iteration and sort.
 *
 * VInventoryComponent::GetAllItemsAsArray() flattens the internal TMap
 * into a TArray<FVItemEntry>, which Blueprint can iterate and sort.
 *
 * Defined in VTypes.h (not VInventoryComponent.h) so VInventoryWidget can
 * include it without introducing a circular dependency.
 *
 * Phase 68 — Inventory Sort
 */
USTRUCT(BlueprintType)
struct FVItemEntry
{
    GENERATED_BODY()

    /** The item's canonical identifier — matches UVItemData::ItemID. */
    UPROPERTY(BlueprintReadOnly, Category = "Inventory")
    FName ItemID;

    /** How many of this item the player currently holds. */
    UPROPERTY(BlueprintReadOnly, Category = "Inventory")
    int32 Count = 0;
};

// Note: EVTraversalPathType's closing brace is in the block above (after Aerial).


// =========================================================
// ZONE THREAT INTELLIGENCE (Phase 72)
// =========================================================

/**
 * Threat level for a zone — shown as a colored dot in map UI.
 * Populated on UVZoneThreatData per zone.
 * Used by VZoneTooltipWidget and VFastTravelWidget.
 */
UENUM(BlueprintType)
enum class EVThreatLevel : uint8
{
    Low     UMETA(DisplayName = "Low"),     // Green dot
    Medium  UMETA(DisplayName = "Medium"),  // Amber dot
    High    UMETA(DisplayName = "High"),    // Red dot
    Boss    UMETA(DisplayName = "Boss")     // Purple dot — Archon / boss arena
};

/**
 * How well-suited the current party is for a given zone.
 * Returned by VTacticalAdvisorSystem::GetPartyMatchState().
 * Shown as a green / amber / red dot in the fast travel list.
 *
 * IMPORTANT: do NOT add a None value — match state is always computed.
 * WellSuited is returned as the safe default when no ThreatData exists.
 */
UENUM(BlueprintType)
enum class EVPartyMatchState : uint8
{
    WellSuited      UMETA(DisplayName = "Well Suited"),      // Green
    PartiallySuited UMETA(DisplayName = "Partially Suited"), // Amber
    NotSuited       UMETA(DisplayName = "Not Suited")        // Red
};

/**
 * Quality tier of the dungeon briefing shown at the Guild Post.
 * Determined by Cassin's approval tier when the player accepts a dungeon quest.
 * Higher tiers unlock more detailed intel before the player commits.
 *
 * Cassin approval thresholds (from VGameConstants.h):
 *   Basic: approval 0–30  (Guarded — element type only)
 *   Full:  approval 31+   (Open — full weakness breakdown)
 *   Bond:  approval 86+   (Bond — all Seraphveil zone positions revealed)
 */
UENUM(BlueprintType)
enum class EVBriefingQuality : uint8
{
    Basic   UMETA(DisplayName = "Basic"),   // Element only
    Full    UMETA(DisplayName = "Full"),    // Weakness breakdown
    Bond    UMETA(DisplayName = "Bond")    // Cassin has marked all enemy positions
};

// =========================================================
// PHASE 73 — ENEMY SKILL SYSTEM & ARCHON AI
// =========================================================

/**
 * EVEnemySkillType — what category of action an enemy skill represents.
 * Used by VEnemySkillData to describe the skill and by VEnemyAIDecisionTree
 * to filter candidates by situation (e.g. prefer StatusApplication when the
 * target has no active debuffs, prefer Defensive/Shield when HP is low).
 */
UENUM(BlueprintType)
enum class EVEnemySkillType : uint8
{
    PhysicalAttack    UMETA(DisplayName = "Physical Attack"),     // Standard melee/ranged physical damage
    ElementalAttack   UMETA(DisplayName = "Elemental Attack"),    // Single-target elemental damage
    AoEAttack         UMETA(DisplayName = "AoE Attack"),          // Multi-target damage (row or full party)
    StatusApplication UMETA(DisplayName = "Status Application"),  // Applies a status effect without damage
    SelfBuff          UMETA(DisplayName = "Self Buff"),           // Buffs the enemy's own stats
    PartyDebuff       UMETA(DisplayName = "Party Debuff"),        // Debuffs the whole player party
    Shield            UMETA(DisplayName = "Shield"),              // Re-applies Null Shield layers mid-combat
    Summon            UMETA(DisplayName = "Summon"),              // Spawns additional enemy units
    PhaseTransition   UMETA(DisplayName = "Phase Transition"),    // Signals a boss phase change (auto-triggered, not selected)
    Signature         UMETA(DisplayName = "Signature"),           // Boss-unique named ability (e.g. Archon Rend)
    NullAbility       UMETA(DisplayName = "Null Ability"),        // Seraphveil: bypass resistances, cause NullriftStack
    MirrorAbility     UMETA(DisplayName = "Mirror Ability"),      // Seraphveil: reflects last player skill used
    GravityAbility    UMETA(DisplayName = "Gravity Ability")      // Seraphveil: HP-percent damage, cannot KO
};

/**
 * EVEnemyTargetType — who a skill targets.
 * Row-based options (VanguardRow / MidRow / RearRow) align with the 3-row
 * formation system; the AI does not need individual character references for
 * AoE rows — the battle manager resolves occupants from the current formation.
 */
UENUM(BlueprintType)
enum class EVEnemyTargetType : uint8
{
    SingleLowestHP      UMETA(DisplayName = "Single — Lowest HP"),        // Focused kill pressure
    SingleHighestThreat UMETA(DisplayName = "Single — Highest Threat"),   // Burst bar or recent damage output
    SingleRandom        UMETA(DisplayName = "Single — Random"),           // Unpredictable
    AllPartyMembers     UMETA(DisplayName = "All Party Members"),         // Full-party AoE
    VanguardRow         UMETA(DisplayName = "Vanguard Row"),              // Front row AoE
    MidRow              UMETA(DisplayName = "Mid Row"),                   // Middle row AoE
    RearRow             UMETA(DisplayName = "Rear Row"),                  // Back row AoE
    Self                UMETA(DisplayName = "Self"),                      // Self-targeting (buffs, heals)
    AllEnemyAllies      UMETA(DisplayName = "All Enemy Allies")           // Buffs all active enemy units
};

/**
 * EVAIBehaviorMode — the overall tactical posture of an enemy this turn.
 * Selected by VEnemyAIDecisionTree based on HP %, phase, and difficulty.
 * Influences skill weighting before the final weighted-random roll.
 *
 * Balanced:    default mode — all skill types considered normally
 * Aggressive:  up-weights damage skills; down-weights defensive
 * Defensive:   up-weights Shield/SelfBuff/HealSelf; avoids all-or-nothing swings
 * Erratic:     randomizes weights heavily (used by Null-corrupted enemies)
 * Desperate:   triggered at critical HP — strongly prefers Signature/NullAbility
 * Passive:     skip or minimal action (stunned variant; decision tree exits early)
 */
UENUM(BlueprintType)
enum class EVAIBehaviorMode : uint8
{
    Balanced   UMETA(DisplayName = "Balanced"),    // Default — all weights normal
    Aggressive UMETA(DisplayName = "Aggressive"),  // Favour damage skills
    Defensive  UMETA(DisplayName = "Defensive"),   // Favour shield and self-heal
    Erratic    UMETA(DisplayName = "Erratic"),     // Weights randomised (Null corruption)
    Desperate  UMETA(DisplayName = "Desperate"),   // Critical HP — Signature/Null priority
    Passive    UMETA(DisplayName = "Passive")      // Minimal action; tree exits early
};


// ─── Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks ───────────────────

/**
 * Identifies where a subtitle originated. Blueprint can apply different
 * visual treatment (position, font weight, background opacity) based on source.
 *
 * None     — no subtitle active
 * Dialogue — subtitle mirroring NPC dialogue spoken through VDialogueManager
 * Cutscene — subtitle shown during a pre-rendered or Sequencer cinematic
 *
 * Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks
 */
UENUM(BlueprintType)
enum class EVSubtitleSource : uint8
{
    None     UMETA(DisplayName = "None"),
    Dialogue UMETA(DisplayName = "Dialogue"),
    Cutscene UMETA(DisplayName = "Cutscene")
};


// ─── Phase 74 — Combat Banter & World Reactivity ─────────────────────────────

/**
 * EVBanterTrigger — the gameplay event that caused a banter line to be considered.
 *
 * VBanterManager binds to VGameEventDispatcher delegates and maps each incoming
 * event to one of these values before running the 6-gate eligibility filter.
 * Blueprint receives this value via FVBanterLine so it can apply context-specific
 * portrait framing or subtitle styling.
 *
 * None            — default / uninitialised
 * EnemyKilled     — a non-party character died in combat (enemy)
 * EnemyStaggered  — an enemy's Null Shield was fully broken (stagger)
 * BurstActivated  — a party member entered Burst Phase
 * AllyDowned      — a party member died in combat
 * CombatVictory   — the party won an encounter (bVictory == true from dispatcher)
 * ZoneEntered     — the party transitioned to a new zone
 * AnchorDestroyed — a Null Anchor was destroyed by the party
 * NullriftWarning — a zone's Nullrift level crossed the 0.5 threshold (debounced)
 * ChapterAnnounced — a new chapter began (chapter card shown)
 * LevelUp         — the protagonist gained a level
 *
 * Phase 74 — Combat Banter & World Reactivity
 */
UENUM(BlueprintType)
enum class EVBanterTrigger : uint8
{
    None             UMETA(DisplayName = "None"),
    EnemyKilled      UMETA(DisplayName = "Enemy Killed"),
    EnemyStaggered   UMETA(DisplayName = "Enemy Staggered"),
    BurstActivated   UMETA(DisplayName = "Burst Activated"),
    AllyDowned       UMETA(DisplayName = "Ally Downed"),
    CombatVictory    UMETA(DisplayName = "Combat Victory"),
    ZoneEntered      UMETA(DisplayName = "Zone Entered"),
    AnchorDestroyed  UMETA(DisplayName = "Anchor Destroyed"),
    NullriftWarning  UMETA(DisplayName = "Nullrift Warning"),
    ChapterAnnounced UMETA(DisplayName = "Chapter Announced"),
    LevelUp          UMETA(DisplayName = "Level Up")
};

// =============================================================================
// COMBAT — Interrupt System (Phase 75 — Target Lock, AOE Preview & Interrupts)
// =============================================================================

/**
 * EVInterruptType
 *
 * The kind of turn-order modification a skill can apply.
 * VTurnInterruptSystem::ApplyInterrupt() routes by this value.
 * GDD: § 3.1 — "Turn order can be modified by skills (delay, advance, interrupt)"
 */
UENUM(BlueprintType)
enum class EVInterruptType : uint8
{
    None        UMETA(DisplayName = "None"),
    Delay       UMETA(DisplayName = "Delay"),      // Push target's next turn back N positions
    Advance     UMETA(DisplayName = "Advance"),    // Pull target's next turn forward N positions
    InsertNow   UMETA(DisplayName = "Insert Now")  // Force target to act next (after current turn)
};

// =============================================================================
// ITEMS — Equipment Enhancement (Phase 77 — Crafting UI & Equipment Enhancement)
// =============================================================================

/**
 * EVEnhancementResult
 *
 * The outcome of a TryEnhanceWeapon() or TryEnhanceArmor() call.
 * Returned to the caller so Blueprint can display the appropriate feedback
 * (e.g. a toast notification on failure, a sparkle effect on success).
 *
 * Success              — Enhancement applied, materials and gold consumed.
 * AlreadyMaxLevel      — The asset is already at EnhancementMaxLevel (5).
 *                        No resources consumed.
 * InsufficientMaterials — The inventory does not hold enough Whetstone or
 *                        Reinforcement Kit items. No resources consumed.
 * InsufficientGold     — The player's gold is below the enhancement fee.
 *                        No resources consumed.
 *
 * Phase 77 — Crafting UI & Equipment Enhancement
 */
UENUM(BlueprintType)
enum class EVEnhancementResult : uint8
{
    Success               UMETA(DisplayName = "Success"),
    AlreadyMaxLevel       UMETA(DisplayName = "Already Max Level"),
    InsufficientMaterials UMETA(DisplayName = "Insufficient Materials"),
    InsufficientGold      UMETA(DisplayName = "Insufficient Gold")
};


// =============================================================================
// COMPANIONS — Relationships & Party Reactions (Phase 78)
// =============================================================================

/**
 * EVRelationshipTier
 *
 * The four tiers of a directional companion-to-companion relationship value.
 * Tier is derived at runtime from the numeric value tracked by
 * UVCompanionRelationshipManager. Thresholds live in VGameConstants.h.
 *
 * Distant  (value < 20):  default; no special modifiers or dialogue
 * Cordial  (20–49):       companions are comfortable around each other
 * Close    (50–79):       companions share candid opinions during banter
 * Bonded   (80–100):      deepest trust; unlocks pair-specific reaction lines
 *
 * Negative relationship values (dislike) are stored but still read as Distant —
 * they influence line selection weighting but do not add a new tier below Distant.
 *
 * Phase 78 — Companion Relationships & Party Reactions
 */
UENUM(BlueprintType)
enum class EVRelationshipTier : uint8
{
    Distant  UMETA(DisplayName = "Distant"),
    Cordial  UMETA(DisplayName = "Cordial"),
    Close    UMETA(DisplayName = "Close"),
    Bonded   UMETA(DisplayName = "Bonded")
};

/**
 * EVPartyReactionTrigger
 *
 * Gameplay events that prompt one party member to react to another's action.
 * UVPartyReactionSystem binds to VGameEventDispatcher delegates and maps
 * each incoming event to one of these values for DataAsset routing.
 *
 * None                   — no trigger (default/unset)
 * AllyLandedKillingBlow  — a companion or protagonist delivered the killing hit
 * AllyBurstActivated     — a party member triggered their Burst Phase
 * AllyDowned             — a party member reached 0 HP in combat
 * AllyUsedSignatureSkill — a companion used their class Forbidden Technique
 * CombatVictory          — the party won the battle (all enemies defeated)
 * BossDefeated           — specifically a boss or Archon was defeated
 * AllyLeveledUp          — a party member gained a level
 * AllyResurrected        — a downed ally was revived mid-combat
 *
 * Phase 78 — Companion Relationships & Party Reactions
 */
UENUM(BlueprintType)
enum class EVPartyReactionTrigger : uint8
{
    None                   UMETA(DisplayName = "None"),
    AllyLandedKillingBlow  UMETA(DisplayName = "Ally Landed Killing Blow"),
    AllyBurstActivated     UMETA(DisplayName = "Ally Burst Activated"),
    AllyDowned             UMETA(DisplayName = "Ally Downed"),
    AllyUsedSignatureSkill UMETA(DisplayName = "Ally Used Signature Skill"),
    CombatVictory          UMETA(DisplayName = "Combat Victory"),
    BossDefeated           UMETA(DisplayName = "Boss Defeated"),
    AllyLeveledUp          UMETA(DisplayName = "Ally Leveled Up"),
    AllyResurrected        UMETA(DisplayName = "Ally Resurrected")
};

/**
 * EVObservationTrigger
 *
 * World events that cause a companion to make an observation during exploration.
 * UVCompanionObservationSystem binds to VGameEventDispatcher for these events.
 * Observations are lower-priority than banter — they have longer cooldowns
 * and are more often one-shot (first-visit only).
 *
 * None                — no trigger (default/unset)
 * ZoneFirstVisit      — first time the party enters this specific zone
 * NullriftZoneEntered — entered a zone with active Nullrift corruption
 * AnchorDestroyed     — a Null Anchor was sealed (major story beat)
 * DayNightTransition  — the in-game time crossed dawn or dusk
 * RareLootFound       — a rare or legendary item was obtained
 * InnRestComplete     — the party finished resting at an inn
 * BossArenaEntered    — the party stepped into a boss arena zone
 *
 * Phase 78 — Companion Relationships & Party Reactions
 */
UENUM(BlueprintType)
enum class EVObservationTrigger : uint8
{
    None                UMETA(DisplayName = "None"),
    ZoneFirstVisit      UMETA(DisplayName = "Zone First Visit"),
    NullriftZoneEntered UMETA(DisplayName = "Nullrift Zone Entered"),
    AnchorDestroyed     UMETA(DisplayName = "Anchor Destroyed"),
    DayNightTransition  UMETA(DisplayName = "Day Night Transition"),
    RareLootFound       UMETA(DisplayName = "Rare Loot Found"),
    InnRestComplete     UMETA(DisplayName = "Inn Rest Complete"),
    BossArenaEntered    UMETA(DisplayName = "Boss Arena Entered")
};


// ─── Phase 82 — Combat Systems Completion ──────────────────────────────────

/**
 * EVCharacterCombatState
 * Tracks whether a party member is active, downed (KO'd but revivable),
 * freshly revived, or permanently dead (after downed timer expires).
 * Used by VDownedStateSystem to manage KO recovery windows.
 */
UENUM(BlueprintType)
enum class EVCharacterCombatState : uint8
{
    Active  UMETA(DisplayName = "Active"),
    Downed  UMETA(DisplayName = "Downed"),
    Revived UMETA(DisplayName = "Revived"),
    Dead    UMETA(DisplayName = "Dead")
};

/**
 * EVHazardType
 * Environmental hazard types placed in combat arenas.
 * Each type applies a different gameplay effect when a character
 * steps on or starts their turn in a hazard tile.
 */
UENUM(BlueprintType)
enum class EVHazardType : uint8
{
    LeyWeb           UMETA(DisplayName = "Ley Web"),           // Chance to Stun
    NullLabyrinth    UMETA(DisplayName = "Null Labyrinth"),    // Applies NullriftStack
    ResonanceChamber UMETA(DisplayName = "Resonance Chamber"), // Amplifies elemental damage
    FireTerrain      UMETA(DisplayName = "Fire Terrain"),      // Applies Burn
    IceTerrain       UMETA(DisplayName = "Ice Terrain"),       // Applies Slow
    NullriftPatch    UMETA(DisplayName = "Nullrift Patch"),    // Chance to add NullriftStack
    VoidCrack        UMETA(DisplayName = "Void Crack")         // Deals Null damage each turn
};

/**
 * EVEnemyDeathType
 * Determines which visual/audio death effect is played when an enemy dies.
 * Routed through VEnemyDeathSystem — Blueprint handles VFX/SFX per type.
 */
UENUM(BlueprintType)
enum class EVEnemyDeathType : uint8
{
    StandardPhysical   UMETA(DisplayName = "Standard Physical"),   // Generic defeated animation
    RiftbornDissolve   UMETA(DisplayName = "Riftborn Dissolve"),   // Riftborn enemies dissolve into void
    VeilboundCollapse  UMETA(DisplayName = "Veilbound Collapse"),  // Veilbound cultist shatter
    SeraphveilShatter  UMETA(DisplayName = "Seraphveil Shatter"),  // Seraphveil minions burst into light
    ArchonDestruction  UMETA(DisplayName = "Archon Destruction"),  // Full Archon defeat sequence
    RiftbornAbsorb     UMETA(DisplayName = "Riftborn Absorb")      // Absorbed back into the rift
};

/**
 * EVLogEntryType
 * Categories for combat log entries shown in VCombatLogWidget.
 * Each type maps to a distinct color and icon in Blueprint.
 */
UENUM(BlueprintType)
enum class EVLogEntryType : uint8
{
    Damage          UMETA(DisplayName = "Damage"),
    Heal            UMETA(DisplayName = "Heal"),
    Status          UMETA(DisplayName = "Status"),
    Break           UMETA(DisplayName = "Break"),
    Stagger         UMETA(DisplayName = "Stagger"),
    Miss            UMETA(DisplayName = "Miss"),
    Critical        UMETA(DisplayName = "Critical"),
    Flee            UMETA(DisplayName = "Flee"),
    WindUp          UMETA(DisplayName = "Wind Up"),
    Interrupt       UMETA(DisplayName = "Interrupt"),
    BurstPhase      UMETA(DisplayName = "Burst Phase"),
    ChainReaction   UMETA(DisplayName = "Chain Reaction"),
    PhaseTransition UMETA(DisplayName = "Phase Transition"),
    Death           UMETA(DisplayName = "Death"),
    Revival         UMETA(DisplayName = "Revival"),
    Banter          UMETA(DisplayName = "Banter"),
    Hazard          UMETA(DisplayName = "Hazard")
};

// ────────────────────────────────────────────────────────────────────────────

// ============================================================
// Phase 83 — Companion Exploration Abilities & World State
// ============================================================

/**
 * EVExplorationTrigger
 * Determines how a companion exploration ability activates.
 * Passive/OnProximity require tick; OnInteract is purely event-driven.
 */
UENUM(BlueprintType)
enum class EVExplorationTrigger : uint8
{
    Passive         UMETA(DisplayName = "Passive"),      // fires automatically while in zone
    OnProximity     UMETA(DisplayName = "On Proximity"), // fires when within ActivationRange
    OnInteract      UMETA(DisplayName = "On Interact")   // fires on explicit player trigger
};

/**
 * EVTerrainModifierType
 * Elemental terrain tags attached to VZoneData assets.
 * VElementalTerrainSystem exposes per-type query helpers.
 * Battle manager reads these at turn start to apply environmental effects.
 */
UENUM(BlueprintType)
enum class EVTerrainModifierType : uint8
{
    None        UMETA(DisplayName = "None"),
    FireZone    UMETA(DisplayName = "Fire Zone"),
    IceZone     UMETA(DisplayName = "Ice Zone"),
    NullZone    UMETA(DisplayName = "Null Zone"),
    WaterZone   UMETA(DisplayName = "Water Zone"),
    EarthZone   UMETA(DisplayName = "Earth Zone"),
    LightZone   UMETA(DisplayName = "Light Zone"),
    ShadowZone  UMETA(DisplayName = "Shadow Zone")
};

/**
 * EVScheduleExceptionType
 * Action applied to an NPC by VNPCScheduleExceptionSystem during scripted events.
 * Only HideNPC is handled in C++; ForceLocation/ForceDialogue/AddNPC delegate to Blueprint.
 */
UENUM(BlueprintType)
enum class EVScheduleExceptionType : uint8
{
    HideNPC         UMETA(DisplayName = "Hide NPC"),
    ForceLocation   UMETA(DisplayName = "Force Location"),
    ForceDialogue   UMETA(DisplayName = "Force Dialogue"),
    AddNPC          UMETA(DisplayName = "Add NPC")
};

// ── Phase 84 ──────────────────────────────────────────────────────────────

/**
 * EVQuestJournalTab
 * Active tab selection in VQuestJournalWidget.
 * Active = in-progress quests; Completed = finished quests; Log = narrative choices.
 */
UENUM(BlueprintType)
enum class EVQuestJournalTab : uint8
{
    Active      UMETA(DisplayName = "Active"),
    Completed   UMETA(DisplayName = "Completed"),
    Log         UMETA(DisplayName = "Narrative Log")
};

/**
 * EVQuestSortFilter
 * Sort/filter modes available in the Active tab of VQuestJournalWidget.
 */
UENUM(BlueprintType)
enum class EVQuestSortFilter : uint8
{
    Default             UMETA(DisplayName = "Default"),
    ByTier              UMETA(DisplayName = "By Tier"),
    GuildOnly           UMETA(DisplayName = "Guild Only"),
    MainQuestOnly       UMETA(DisplayName = "Main Quest Only")
};

// ── Phase 85 ──────────────────────────────────────────────────────────────

/**
 * EVFormationType
 *
 * Formation mode for VCompanionFollowFormation.
 * The component selects SingleFile automatically in narrow corridors.
 * VFormation is reserved for a future 3-companion pattern — it behaves as Loose.
 */
UENUM(BlueprintType)
enum class EVFormationType : uint8
{
    /** Default: companion 0 behind-right, companion 1 behind-left. */
    Loose       UMETA(DisplayName = "Loose"),
    /** Reserved for future 3-companion diagonal pattern. Behaves as Loose. */
    VFormation  UMETA(DisplayName = "V-Formation"),
    /** Companions stack directly behind — auto-selected in narrow corridors. */
    SingleFile  UMETA(DisplayName = "Single File")
};

/**
 * EVGalleryCategory
 *
 * Tab/category filter in VCutsceneGalleryWidget.
 */
UENUM(BlueprintType)
enum class EVGalleryCategory : uint8
{
    StoryMoments     UMETA(DisplayName = "Story Moments"),
    CompanionScenes  UMETA(DisplayName = "Companion Scenes"),
    ArchonEncounters UMETA(DisplayName = "Archon Encounters"),
    MemoryStones     UMETA(DisplayName = "Memory Stones"),
    Endings          UMETA(DisplayName = "Endings")
};

/**
 * EVLootDespawnReason
 *
 * Why a loot pickup was removed by VLootDespawnSystem.
 * Broadcast alongside OnLootDespawned so Blueprint can play the correct feedback.
 */
UENUM(BlueprintType)
enum class EVLootDespawnReason : uint8
{
    TimerExpired  UMETA(DisplayName = "Timer Expired"),
    ZoneExited    UMETA(DisplayName = "Zone Exited"),
    Collected     UMETA(DisplayName = "Collected by Player"),
    ForceCleared  UMETA(DisplayName = "Force Cleared")
};

// ── Phase 86 ──────────────────────────────────────────────────────────────

/**
 * EVBattleState
 *
 * High-level state machine for the ATB combat loop managed by UVBattleManager.
 * Transitions are event-driven — each subsystem completes its work and triggers
 * the next state via delegate. The loop runs with zero Tick overhead between turns.
 *
 * Flow (single turn):
 *   Idle → Initializing → AwaitingInput → ResolvingAction →
 *   CheckingChains → ApplyingEffects → CheckingEndCondition
 *     → (loop back to AwaitingInput for next combatant) OR → Victory/Defeat
 */
UENUM(BlueprintType)
enum class EVBattleState : uint8
{
    /** No encounter is active. Default state between battles. */
    Idle                  UMETA(DisplayName = "Idle"),
    /** Encounter just initiated — setting up TurnQueue, spawning actors. */
    Initializing          UMETA(DisplayName = "Initializing"),
    /**
     * Waiting for the current combatant to choose and execute an action.
     * Player characters show the skill menu. Enemy AI runs decision tree.
     */
    AwaitingInput         UMETA(DisplayName = "Awaiting Input"),
    /** An action was chosen — damage/heal/buff/status is being resolved. */
    ResolvingAction       UMETA(DisplayName = "Resolving Action"),
    /**
     * Checking whether the just-resolved action triggered a chain reaction.
     * BattleManagerChainCheckDelay (0.15s) is observed before continuing.
     */
    CheckingChains        UMETA(DisplayName = "Checking Chains"),
    /**
     * Applying end-of-turn effects: status effect ticks, stagger countdown,
     * and momentum from the resolved action's result. Short window for VFX.
     */
    ApplyingEffects       UMETA(DisplayName = "Applying Effects"),
    /**
     * Checking whether combat should end: all enemies downed → Victory;
     * all party members downed → Defeat. If neither, advance to next turn.
     */
    CheckingEndCondition  UMETA(DisplayName = "Checking End Condition"),
    /** All enemies defeated — broadcasts OnCombatEnded(bVictory=true). */
    Victory               UMETA(DisplayName = "Victory"),
    /** All party members downed — broadcasts OnCombatEnded(bVictory=false). */
    Defeat                UMETA(DisplayName = "Defeat")
};

// ─────────────────────────────────────────────────────────────────────────────
// EVMasteryStatChoice
// Phase 95 — Lv30 permanent stat bonus choice.
//
// At level 30, the GDD (§ 5 — Progression) grants the protagonist a one-time
// permanent stat bonus chosen from this list. The selection is stored in
// FVProtagonistSaveData::SelectedMasteryBonus as a uint8 cast and applied by
// VExperienceManager when the choice is confirmed.
// ─────────────────────────────────────────────────────────────────────────────

UENUM(BlueprintType)
enum class EVMasteryStatChoice : uint8
{
    /** No choice made yet — default value used for freshly-created saves. */
    None   UMETA(DisplayName = "None"),
    /** +10% base ATK permanently. */
    ATK    UMETA(DisplayName = "+ATK"),
    /** +10% base DEF permanently. */
    DEF    UMETA(DisplayName = "+DEF"),
    /** +10% base MAG permanently. */
    MAG    UMETA(DisplayName = "+MAG"),
    /** +10% base RES permanently. */
    RES    UMETA(DisplayName = "+RES"),
    /** +10% base SPD permanently. */
    SPD    UMETA(DisplayName = "+SPD"),
    /** +15% base MaxHP permanently. */
    MaxHP  UMETA(DisplayName = "+MaxHP"),
    /** +15% base MaxMP permanently. */
    MaxMP  UMETA(DisplayName = "+MaxMP")
};

// ────────────────────────────────────────────────────────────────────────────
