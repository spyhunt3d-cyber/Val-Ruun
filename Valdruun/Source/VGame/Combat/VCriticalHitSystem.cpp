#include "Combat/VCriticalHitSystem.h"
#include "VGameConstants.h"


// =============================================================================
// ROLL
// =============================================================================

bool UVCriticalHitSystem::RollCrit(float BonusCritChance)
{
    // Total crit chance is the base (5%) plus any additive skill or buff bonus.
    // Clamp the total to [0.0, 1.0] — no combination of skills can guarantee a crit.
    const float TotalChance = FMath::Clamp(
        ValdruunConstants::BaseCritChance + BonusCritChance,
        0.0f,
        1.0f);

    // FMath::FRand() returns a uniform float in [0.0, 1.0).
    // A roll strictly less than TotalChance is a crit.
    return FMath::FRand() < TotalChance;
}


// =============================================================================
// QUERY
// =============================================================================

float UVCriticalHitSystem::GetEffectiveCritChance(float BonusCritChance)
{
    // Same calculation as RollCrit but without the random roll.
    // Used by skill tooltips and stat screens to display "Crit: X%".
    return FMath::Clamp(
        ValdruunConstants::BaseCritChance + BonusCritChance,
        0.0f,
        1.0f);
}
