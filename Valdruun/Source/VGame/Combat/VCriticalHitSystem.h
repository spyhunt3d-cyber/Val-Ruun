#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VCriticalHitSystem.generated.h"

/**
 * UVCriticalHitSystem
 *
 * Stateless helper class for critical hit roll resolution.
 *
 * CRITICAL HIT RULES (GDD § 3.1):
 *   Base crit chance:  5%  (BaseCritChance in VGameConstants.h)
 *   Crit damage:      ×1.5 (CritDamageMultiplier in VGameConstants.h)
 *
 * All characters share the same base crit chance.  Skills that improve crit
 * (e.g. Ruinedge T3 ShatterEdge, Nullhunter passive) pass an additive
 * BonusCritChance to RollCrit().
 *
 * The result of RollCrit() is stored in FVDamageParams::bIsCritical before
 * calling UVDamageCalculator::CalculateDamage().  This separation lets the
 * combat system display the crit indicator before the damage number lands.
 *
 * This class has no state.  All functions are static.  No component needed.
 *
 * GDD reference: § 3.1 — Critical Hit section
 * Constants:     VGameConstants.h (BaseCritChance, CritDamageMultiplier)
 * Architecture:  ARCHITECTURE.md § 2 — VCriticalHitSystem spec
 */
UCLASS()
class VALDRUUN_API UVCriticalHitSystem : public UObject
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────────
    // ROLL
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Roll for a critical hit and return whether it landed.
     *
     * Total crit chance = BaseCritChance (0.05) + BonusCritChance (additive).
     * Uses FMath::FRand() for the roll — fair uniform [0.0, 1.0) distribution.
     * Clamped to [0.0, 1.0] so no skill combination can guarantee a crit.
     *
     * Call this BEFORE UVDamageCalculator::CalculateDamage() and store the
     * result in FVDamageParams::bIsCritical.
     *
     * @param BonusCritChance  Additive bonus from skills, buffs, or equipment
     *                         (e.g. 0.10 for +10%).  Defaults to 0.0.
     * @return                 True if the roll succeeded (a crit landed).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Critical",
              meta = (DisplayName = "Roll Critical Hit"))
    static bool RollCrit(float BonusCritChance = 0.0f);


    // ─────────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Return the effective crit chance for a character with a given skill bonus.
     *
     * Convenience function for UI display (e.g. showing "Crit: 15%" on a skill tooltip).
     * Identical math to RollCrit but does not perform the roll.
     *
     * @param BonusCritChance  Additive bonus from skills/buffs.
     * @return                 Total crit chance, clamped to [0.0, 1.0].
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Critical",
              meta = (DisplayName = "Get Effective Crit Chance"))
    static float GetEffectiveCritChance(float BonusCritChance = 0.0f);
};
