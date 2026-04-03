#include "VClassDisplayData.h"


// =============================================================================
// HELPERS
// =============================================================================

bool UVClassDisplayData::IsWeaponRecommended(EVWeaponType Weapon) const
{
    // Linear search  -  RecommendedWeapons is small (2–4 entries per class).
    return RecommendedWeapons.Contains(Weapon);
}
