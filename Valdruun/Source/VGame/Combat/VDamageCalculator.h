#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VDamageCalculator.generated.h"

// Forward declarations — full headers in .cpp.
struct FVStatusEffectInstance;


// =============================================================================
// INPUT / OUTPUT STRUCTS
// =============================================================================

/**
 * FVDamageParams
 *
 * All inputs required to resolve a single damage calculation.
 * Populate this struct and pass it to UVDamageCalculator::CalculateDamage().
 *
 * Stats should be base stats.  The calculator applies status-effect ATK/DEF
 * modifiers internally using the ActiveAttackerEffects / ActiveDefenderEffects
 * arrays.  Callers that want to pass already-modified stats should leave the
 * effect arrays empty.
 *
 * GDD reference: § 3.1 — ATB+ damage formula
 */
USTRUCT(BlueprintType)
struct VGAME_API FVDamageParams
{
    GENERATED_BODY()

    // ── Combatant stats ────────────────────────────────────────────────────

    /** Attacking character's base stats (ATK used for physical, MAG for magic). */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    FVCharacterStats AttackerStats;

    /** Defending character's base stats (DEF used for physical, RES for magic). */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    FVCharacterStats DefenderStats;

    // ── Skill info ─────────────────────────────────────────────────────────

    /**
     * Damage multiplier from the skill being used (e.g. 1.8 for RuinSlash,
     * 1.0 for a basic attack).  Multiply the attacker's ATK/MAG by this value
     * for BaseDamage.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    float SkillMultiplier = 1.0f;

    // ── Elemental info ─────────────────────────────────────────────────────

    /**
     * Element of the incoming hit.
     * Looked up in VElementalTable against DefenderElement to get the modifier.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    EVElementType AttackElement = EVElementType::None;

    /**
     * Primary element of the defending character or enemy.
     * EVElementType::None = non-elemental (physical defenders with no affinity).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    EVElementType DefenderElement = EVElementType::None;

    // ── Positioning ────────────────────────────────────────────────────────

    /**
     * Row the attacker is standing in.
     * Determines the row damage multiplier from VGameConstants.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    EVBattleRow AttackerRow = EVBattleRow::Vanguard;

    // ── Combat state ───────────────────────────────────────────────────────

    /**
     * Whether the hit already has crit resolved.
     * If true, CritDamageMultiplier (1.5) is applied.
     * Obtain this by calling UVCriticalHitSystem::RollCrit() beforehand.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    bool bIsCritical = false;

    /**
     * Whether the DEFENDER is currently Staggered.
     * If true, StaggerDamageMultiplier (1.5) is applied.
     * Read VBreakSystem::IsStaggered() on the defender before calling CalculateDamage.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    bool bIsStaggered = false;

    /**
     * True if this hit deals True Damage — the DefenseReduction step is skipped
     * entirely. FinalDamage ignores all DEF and RES on the defender.
     *
     * Set by Resonance-based skills (Nullhunter VethranBolt, ResonanceLock,
     * VethranCascade) and the Loomcaster Null Pulse weave reaction (Light + Shadow).
     * Resonance Magic is the only system in Valdruun that deals True Damage —
     * it is the direct counter to Null corruption and bypasses all natural defense.
     *
     * Callers use UVResonanceMagicSystem::MakeResonanceDamageParams() to obtain
     * a pre-populated FVDamageParams with this flag already set.
     *
     * GDD reference: Phase 53 — Resonance Magic System
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    bool bIsTrueDamage = false;

    /**
     * True if this is a physical hit; false if magic.
     * Physical uses AttackerStats.ATK and DefenderStats.DEF.
     * Magic   uses AttackerStats.MAG and DefenderStats.RES.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    bool bIsPhysical = true;

    // ── Weather modifier (Phase 104) ───────────────────────────────────────

    /**
     * Elemental bonus or penalty from the current zone's weather condition.
     * Obtain via UVWeatherCombatModifier::GetDamageMultiplier(World, ZoneID, Element).
     *
     * Examples:
     *   Rain  + Water attack  → 1.10 (+10% bonus)
     *   Rain  + Fire  attack  → 0.90 (-10% penalty)
     *   Snow  + Ice   attack  → 1.10
     *   Storm + Air   attack  → 1.10
     *   Clear / Cloudy / Fog  → 1.0  (no modifier)
     *
     * Default is 1.0 — skipping the lookup leaves the result unchanged.
     * Call UVWeatherCombatModifier::GetDamageMultiplier() in VSkillEffectDamage
     * BEFORE calling CalculateDamage().
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    float WeatherMultiplier = 1.0f;

    // ── Difficulty ─────────────────────────────────────────────────────────

    /**
     * Global difficulty damage modifier from VDifficultySubsystem.
     * For player-dealt damage: pass 1.0 (difficulty does not reduce player output).
     * For enemy-dealt damage:  pass the difficulty ATK multiplier
     *   (Easy = 0.60, Normal = 1.0, Hard = 1.50 — see VGameConstants.h).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    float DifficultyMultiplier = 1.0f;

    // ── Active status effects ──────────────────────────────────────────────

    /**
     * Status effects currently active on the ATTACKER.
     * The calculator checks for Frenzy (+50% ATK) and NullriftStacks (-20% per stack).
     * Leave empty if stats are already pre-modified.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    TArray<FVStatusEffectInstance> ActiveAttackerEffects;

    /**
     * Status effects currently active on the DEFENDER.
     * The calculator checks for Brunt (-15% DEF) and NullriftStacks.
     * Leave empty if stats are already pre-modified.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Damage")
    TArray<FVStatusEffectInstance> ActiveDefenderEffects;
};


/**
 * FVDamageResult
 *
 * The full resolved damage output from UVDamageCalculator::CalculateDamage().
 * FinalDamage is what you subtract from the defender's HP.
 * The breakdown fields are used by the combat HUD to display floating numbers,
 * hit-type indicators (Weakness!, Resist, etc.), and post-battle stats.
 *
 * GDD reference: § 3.1 — Damage display requirements
 */
USTRUCT(BlueprintType)
struct VGAME_API FVDamageResult
{
    GENERATED_BODY()

    // ── Final answer ───────────────────────────────────────────────────────

    /** The damage value to subtract from the defender's HP.  Always ≥ 0. */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    float FinalDamage = 0.0f;

    // ── Breakdown (for HUD floating numbers and post-battle stats) ─────────

    /** BaseDamage before all multipliers (ATK or MAG × SkillMultiplier). */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    float BaseDamage = 0.0f;

    /** Elemental effectiveness multiplier applied (2.0, 1.0, or 0.5). */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    float ElementMultiplier = 1.0f;

    /**
     * Row-position multiplier applied.
     * 1.0 Vanguard melee, 0.6 Mid melee, 0.3 Rearguard melee,
     * 0.8 Vanguard magic, 1.0 Mid/Rear magic — from VGameConstants.h.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    float RowMultiplier = 1.0f;

    /**
     * Defense reduction factor actually applied.
     * 1.0 minus this is what the formula multiplied damage by.
     * Formula: DEF / (DEF + 100) — soft cap with diminishing returns.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    float DefenseReduction = 0.0f;

    /** Stagger multiplier applied (1.5 if staggered, 1.0 otherwise). */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    float StaggerMultiplier = 1.0f;

    /** Critical hit multiplier applied (1.5 if critical, 1.0 otherwise). */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    float CritMultiplier = 1.0f;

    // ── Hit type flags (for HUD indicator text) ────────────────────────────

    /** True if the element hit a weakness (ElementMultiplier == 2.0). */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    bool bWasWeakness = false;

    /** True if the element was resisted (ElementMultiplier == 0.5). */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    bool bWasResisted = false;

    /** True if the hit was a critical (CritMultiplier == 1.5). */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    bool bWasCritical = false;

    /**
     * True if the DefenseReduction step was skipped (True Damage hit).
     * Blueprint combat HUD reads this to display "RESONANCE" instead of
     * a standard damage number, and to play the resonance-chord audio sting.
     * Only set when FVDamageParams::bIsTrueDamage was true on input.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    bool bWasTrueDamage = false;

    /**
     * True if a weather modifier (not 1.0) was applied to this hit.
     * Blueprint HUD can use this to show a small weather icon next to the
     * damage number (e.g. a rain drop when Water hits in Rain weather).
     * Phase 104 — Weather Combat Modifiers.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    bool bWasWeatherModified = false;

    /**
     * The actual WeatherMultiplier that was applied.
     * 1.0 when no weather modifier was active.
     * Stored so Blueprint VSkillPreviewWidget can show "Weather: +10%" tooltip.
     * Phase 104 — Weather Combat Modifiers.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Result")
    float WeatherMultiplier = 1.0f;
};


// =============================================================================
// DAMAGE CALCULATOR
// =============================================================================

/**
 * UVDamageCalculator
 *
 * Stateless math class that resolves all damage arithmetic for Valdruun.
 * Every combat system that needs a final damage value calls CalculateDamage()
 * rather than performing its own formula — this is the single source of truth.
 *
 * FORMULA (GDD § 3.1):
 *
 *   BaseDamage      = ATK (or MAG) × SkillMultiplier
 *   ElementMod      = VElementalTable::GetMultiplier(AttackElement, DefenderElement)
 *   RowMod          = row multiplier from VGameConstants (melee vs magic, row position)
 *   DefenseReduction = DEF (or RES) / (DEF + 100)   — soft cap, never reaches 1.0
 *   StaggerMod      = StaggerDamageMultiplier (1.5) if defender is Staggered, else 1.0
 *   CritMod         = CritDamageMultiplier (1.5) if bIsCritical, else 1.0
 *   DifficultyMod   = passed in via FVDamageParams
 *
 *   FinalDamage = BaseDamage
 *               × ElementMod
 *               × RowMod
 *               × (1 − DefenseReduction)
 *               × StaggerMod
 *               × CritMod
 *               × DifficultyMod
 *
 * Status effects that modify ATK/DEF are applied before the formula runs via
 * the helper ApplyStatusModifiers().
 *
 * This class has no state.  All functions are static.  No component needed.
 *
 * Architecture: ARCHITECTURE.md § 2 — VDamageCalculator spec
 * Constants:    VGameConstants.h (StaggerDamageMultiplier, CritDamageMultiplier,
 *               BaseCritChance, GuardDamageReduction, row multipliers)
 */
UCLASS()
class VGAME_API UVDamageCalculator : public UObject
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────────
    // PRIMARY ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Resolve damage for one hit and return the full breakdown.
     *
     * Steps (in order):
     *   1. Copy mutable stats from Params and call ApplyStatusModifiers().
     *   2. Compute BaseDamage from ATK/MAG × SkillMultiplier.
     *   3. Look up ElementMod from VElementalTable.
     *   4. Determine RowMod from AttackerRow + bIsPhysical.
     *   5. Compute DefenseReduction = DEF/(DEF+100) — soft cap.
     *   6. Apply StaggerMod if bIsStaggered.
     *   7. Apply CritMod if bIsCritical.
     *   8. Multiply by DifficultyMultiplier.
     *   9. Clamp FinalDamage to ≥ 1.0 (hits always do at least 1 damage).
     *  10. Fill FVDamageResult breakdown fields and return.
     *
     * @param Params  Fully populated FVDamageParams struct.
     * @return        Resolved FVDamageResult.  Use FinalDamage to reduce HP.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Damage",
              meta = (DisplayName = "Calculate Damage"))
    static FVDamageResult CalculateDamage(const FVDamageParams& Params);


    // ─────────────────────────────────────────────────────────────────────────
    // ROW MULTIPLIER HELPER
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Return the row-position damage multiplier for the given attack type.
     *
     * Physical melee:
     *   Vanguard  = 1.0  (MeleeDamageVanguard)
     *   Mid       = 0.6  (MeleeDamageMid)
     *   Rearguard = 0.3  (MeleeDamageRearguard)
     *
     * Magic / ranged (bIsPhysical = false):
     *   Vanguard         = 0.8   (MagicDamageVanguard — close range is awkward)
     *   Mid / Rearguard  = 1.0   (MagicDamageMidRear  — sweet spot for casters)
     *
     * @param AttackerRow  Row position of the attacker.
     * @param bIsPhysical  True for physical melee; false for magic / ranged.
     * @return             Row multiplier (float between 0.3 and 1.0).
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Damage")
    static float GetRowMultiplier(EVBattleRow AttackerRow, bool bIsPhysical);


private:

    // ─────────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Apply status-effect ATK/DEF modifiers to mutable stat copies.
     *
     * Modifiers applied for ATTACKER effects:
     *   Frenzy        : ATK  × (1 + FrenzyATKBonus)      (+50%)
     *   NullriftStack : ATK  × (1 − NullriftStatPenaltyPerStack × Stacks)
     *
     * Modifiers applied for DEFENDER effects:
     *   Brunt         : DEF  × (1 − BruntDefPenalty)      (−15%)
     *                   RES  × (1 − BruntDefPenalty)
     *   NullriftStack : DEF  × (1 − NullriftStatPenaltyPerStack × Stacks)
     *                   RES  × (1 − NullriftStatPenaltyPerStack × Stacks)
     *
     * Stats are clamped to ≥ 1.0 after modification to prevent zero or
     * negative defense values from making the formula undefined.
     *
     * @param InOutAttacker  Mutable copy of attacker stats — modified in place.
     * @param InOutDefender  Mutable copy of defender stats — modified in place.
     * @param Params         Original params (for reading effect arrays).
     */
    static void ApplyStatusModifiers(FVCharacterStats& InOutAttacker,
                                     FVCharacterStats& InOutDefender,
                                     const FVDamageParams& Params);
};
