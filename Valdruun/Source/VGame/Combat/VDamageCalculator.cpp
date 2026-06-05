#include "Combat/VDamageCalculator.h"
#include "Combat/VElementalTable.h"
#include "VGameConstants.h"
#include "VTypes.h"


// =============================================================================
// INTERNAL HELPER — STATUS MODIFIER APPLICATION
// =============================================================================

void UVDamageCalculator::ApplyStatusModifiers(
    FVCharacterStats& InOutAttacker,
    FVCharacterStats& InOutDefender,
    const FVDamageParams& Params)
{
    // ── Attacker effects ─────────────────────────────────────────────────────

    for (const FVStatusEffectInstance& Effect : Params.ActiveAttackerEffects)
    {
        switch (Effect.Type)
        {
            case EVStatusEffect::Frenzy:
            {
                // Frenzy: ATK +50% while stacks are active.
                // GDD § 3.4 — "Frenzy: +50% ATK, -30% DEF until stacks clear."
                // The DEF penalty is on the Frenzy carrier; here we only touch ATK.
                InOutAttacker.ATK *= (1.0f + ValdruunConstants::FrenzyATKBonus);
                break;
            }

            case EVStatusEffect::NullriftStack:
            {
                // Each Nullrift stack penalises ALL stats by 20% (additive per stack).
                // Clamp stacks to the defined maximum so a bug can't produce a negative stat.
                const int32 ClampedStacks = FMath::Clamp(
                    Effect.Stacks, 0, ValdruunConstants::NullriftMaxStacks);
                const float Penalty = ValdruunConstants::NullriftStatPenaltyPerStack * ClampedStacks;
                InOutAttacker.ATK *= FMath::Max(0.0f, 1.0f - Penalty);
                InOutAttacker.MAG *= FMath::Max(0.0f, 1.0f - Penalty);
                break;
            }

            default:
                // Other effects (Burn, Bleed, etc.) do not alter ATK/MAG directly.
                break;
        }
    }

    // ── Defender effects ─────────────────────────────────────────────────────

    for (const FVStatusEffectInstance& Effect : Params.ActiveDefenderEffects)
    {
        switch (Effect.Type)
        {
            case EVStatusEffect::Brunt:
            {
                // Brunt: DEF and RES each reduced by 15%.
                // GDD § 3.4 — "Brunt: DEF -15%, 3 turns."
                // Applied to both physical DEF and elemental RES.
                InOutDefender.DEF *= (1.0f - ValdruunConstants::BruntDefPenalty);
                InOutDefender.RES *= (1.0f - ValdruunConstants::BruntDefPenalty);
                break;
            }

            case EVStatusEffect::NullriftStack:
            {
                // NullriftStack also degrades the defender's defensive stats.
                const int32 ClampedStacks = FMath::Clamp(
                    Effect.Stacks, 0, ValdruunConstants::NullriftMaxStacks);
                const float Penalty = ValdruunConstants::NullriftStatPenaltyPerStack * ClampedStacks;
                InOutDefender.DEF *= FMath::Max(0.0f, 1.0f - Penalty);
                InOutDefender.RES *= FMath::Max(0.0f, 1.0f - Penalty);
                break;
            }

            default:
                break;
        }
    }

    // Clamp both stat pools to >= 1.0 to prevent the defense formula from
    // collapsing to zero or going negative.
    InOutAttacker.ATK = FMath::Max(1.0f, InOutAttacker.ATK);
    InOutAttacker.MAG = FMath::Max(1.0f, InOutAttacker.MAG);
    InOutDefender.DEF = FMath::Max(1.0f, InOutDefender.DEF);
    InOutDefender.RES = FMath::Max(1.0f, InOutDefender.RES);
}


// =============================================================================
// ROW MULTIPLIER
// =============================================================================

float UVDamageCalculator::GetRowMultiplier(EVBattleRow AttackerRow, bool bIsPhysical)
{
    if (bIsPhysical)
    {
        // Physical melee: full power from Vanguard, penalised further back.
        // Source: VGameConstants MeleeDamageVanguard / Mid / Rearguard.
        switch (AttackerRow)
        {
            case EVBattleRow::Vanguard:  return ValdruunConstants::MeleeDamageVanguard;
            case EVBattleRow::Mid:       return ValdruunConstants::MeleeDamageMid;
            case EVBattleRow::Rearguard: return ValdruunConstants::MeleeDamageRearguard;
            default:                     return ValdruunConstants::MeleeDamageVanguard;
        }
    }
    else
    {
        // Magic / ranged: slightly penalised from Vanguard (cramped stance),
        // full power from Mid and Rearguard.
        // Source: VGameConstants MagicDamageVanguard / MagicDamageMidRear.
        switch (AttackerRow)
        {
            case EVBattleRow::Vanguard:  return ValdruunConstants::MagicDamageVanguard;
            case EVBattleRow::Mid:       return ValdruunConstants::MagicDamageMidRear;
            case EVBattleRow::Rearguard: return ValdruunConstants::MagicDamageMidRear;
            default:                     return ValdruunConstants::MagicDamageVanguard;
        }
    }
}


// =============================================================================
// PRIMARY CALCULATION
// =============================================================================

FVDamageResult UVDamageCalculator::CalculateDamage(const FVDamageParams& Params)
{
    FVDamageResult Result;

    // ── Step 1: Copy stats and apply status-effect modifiers ─────────────────

    // Work on mutable copies so the source stats are never changed.
    FVCharacterStats AttackerStats = Params.AttackerStats;
    FVCharacterStats DefenderStats = Params.DefenderStats;
    ApplyStatusModifiers(AttackerStats, DefenderStats, Params);

    // ── Step 2: Base damage — ATK (physical) or MAG (magic) × skill multiplier ─

    // Physical hits use ATK + DEF; magic hits use MAG + RES.
    const float OffensiveStat  = Params.bIsPhysical ? AttackerStats.ATK : AttackerStats.MAG;
    const float DefensiveStat  = Params.bIsPhysical ? DefenderStats.DEF  : DefenderStats.RES;

    Result.BaseDamage = OffensiveStat * Params.SkillMultiplier;

    // ── Step 3: Elemental modifier ────────────────────────────────────────────

    Result.ElementMultiplier = VElementalTable::GetMultiplier(
        Params.AttackElement, Params.DefenderElement);

    Result.bWasWeakness = VElementalTable::IsWeakness(
        Params.AttackElement, Params.DefenderElement);
    Result.bWasResisted = VElementalTable::IsResisted(
        Params.AttackElement, Params.DefenderElement);

    // ── Step 4: Row position modifier ────────────────────────────────────────

    Result.RowMultiplier = GetRowMultiplier(Params.AttackerRow, Params.bIsPhysical);

    // ── Step 5: Defense reduction (soft cap formula) ──────────────────────────

    // True Damage skips this step entirely — Resonance Magic bypasses all DEF/RES.
    // bIsTrueDamage is set by Resonance-based skills (VethranBolt, ResonanceLock,
    // VethranCascade) and the Null Pulse weave reaction. When true, DefenseReduction
    // is left at 0.0 so (1 - DefenseReduction) = 1.0, meaning no defense applies.
    // Source: GDD Phase 53 — Resonance Magic / True Damage mechanic.
    if (Params.bIsTrueDamage)
    {
        // True Damage: defense is ignored. Reduction factor stays at 0.0.
        Result.DefenseReduction = 0.0f;
        Result.bWasTrueDamage   = true;
    }
    else
    {
        // Standard formula: DEF / (DEF + 100)
        // At DEF = 100 → 50% reduction.  At DEF = 200 → 66.7%.  Never reaches 100%.
        // The "(1 - DefenseReduction)" term is what multiplies BaseDamage.
        // Source: GDD § 3.1 — "Defense Reduction = DEF / (DEF + 100)"
        Result.DefenseReduction = DefensiveStat / (DefensiveStat + 100.0f);
    }

    // ── Step 6: Stagger modifier ──────────────────────────────────────────────

    // A Staggered defender takes 1.5× damage for StaggerDurationTurns (2) turns.
    // VBreakSystem::IsStaggered() should be checked and stored in bIsStaggered
    // by the caller before invoking CalculateDamage.
    Result.StaggerMultiplier = Params.bIsStaggered
        ? ValdruunConstants::StaggerDamageMultiplier
        : 1.0f;

    // ── Step 7: Critical hit modifier ────────────────────────────────────────

    // bIsCritical is pre-resolved by UVCriticalHitSystem::RollCrit() in the caller.
    Result.CritMultiplier = Params.bIsCritical
        ? ValdruunConstants::CritDamageMultiplier
        : 1.0f;

    Result.bWasCritical = Params.bIsCritical;

    // ── Step 8: Assemble final damage ─────────────────────────────────────────

    // Full formula (GDD § 3.1) + Phase 104 weather modifier:
    //   FinalDamage = BaseDamage
    //               × ElementMod
    //               × RowMod
    //               × (1 − DefenseReduction)
    //               × StaggerMod
    //               × CritMod
    //               × DifficultyMod
    //               × WeatherMod     (1.0 if no weather; Phase 104)
    Result.FinalDamage = Result.BaseDamage
                       * Result.ElementMultiplier
                       * Result.RowMultiplier
                       * (1.0f - Result.DefenseReduction)
                       * Result.StaggerMultiplier
                       * Result.CritMultiplier
                       * Params.DifficultyMultiplier
                       * Params.WeatherMultiplier;  // Phase 104

    // Store the weather modifier in the result for Blueprint display and
    // the VSkillPreviewWidget "Weather: +10%" tooltip.
    Result.WeatherMultiplier    = Params.WeatherMultiplier;
    Result.bWasWeatherModified  = !FMath::IsNearlyEqual(Params.WeatherMultiplier, 1.0f, 0.001f);

    // ── Step 9: Minimum damage clamp ─────────────────────────────────────────

    // Every hit must deal at least 1 damage.  Prevents edge cases where a very
    // high-DEF target with no vulnerability would show "0" in the combat log.
    Result.FinalDamage = FMath::Max(1.0f, Result.FinalDamage);

    return Result;
}
