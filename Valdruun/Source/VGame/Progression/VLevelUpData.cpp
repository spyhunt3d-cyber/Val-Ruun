#include "VLevelUpData.h"
#include "VGameConstants.h"


// =============================================================================
// STATIC HELPERS
// =============================================================================

int32 UVLevelUpData::GetSkillPointsForLevel(int32 NewLevel)
{
    // GDD § 5.3: Characters earn 2 SP per level, plus 1 bonus SP every 5 levels.
    // This matches the formula in AVBaseCharacter::LevelUp() exactly.
    // VExperienceManager also uses ValdruunConstants::SkillPointsPerLevel /
    // SkillPointBonusInterval directly  -  this function is here for Blueprint access
    // and as a convenience reference.
    int32 SP = ValdruunConstants::SkillPointsPerLevel;   // 2 base

    if (NewLevel > 0 && NewLevel % ValdruunConstants::SkillPointBonusInterval == 0)
    {
        SP += 1;   // Bonus at Lv5, 10, 15, 20, 25, 30
    }

    return SP;
}

FText UVLevelUpData::GetLandmarkBonusText(int32 NewLevel)
{
    // GDD § 5.2  -  Landmark Level Bonuses.
    // These strings are intentionally short and player-facing.
    // For non-milestone levels, return an empty FText so callers can use IsEmpty()
    // to decide whether to show the landmark bonus panel in the widget.
    switch (NewLevel)
    {
    case 5:
        // Lv5: Second weapon slot unlocked.
        // VInventoryComponent gates equip-to-slot-1 behind Level >= SecondWeaponSlotLevel.
        // No explicit notification is needed  -  the gate lifts automatically at runtime.
        return FText::FromString(
            TEXT("Second weapon slot unlocked  -  carry and swap between two weapons freely."));

    case 10:
        // Lv10: Burst Phase window extends by 1 second.
        // VBurstSystem reads the character's Level at runtime to add BurstPhaseDurationLv10Bonus.
        // No explicit notification is needed.
        return FText::FromString(
            TEXT("Burst Phase extended by 1 second."));

    case 15:
        // Lv15: Half-race second passive permanently activates.
        // AVProtagonist::ApplyLandmarkBonus(15) calls VHalfRaceComponent::ActivateSecondaryPassive().
        return FText::FromString(
            TEXT("Half-race second passive permanently activated."));

    case 20:
        // Lv20: Class Mastery  -  +15% bonus to the class's primary stat.
        // Applied inside AVBaseCharacter::GetStatWithModifiers() once Level >= 20.
        return FText::FromString(
            TEXT("Class Mastery  -  +15% to your class's primary stat."));

    case 25:
        // Lv25: Forbidden Technique node becomes unlockable in the skill tree.
        // VSkillTree::CanUnlockNode checks MinLevel >= ValdruunConstants::ForbiddenTechniqueMinLevel (25).
        return FText::FromString(
            TEXT("Forbidden Technique is now unlockable in your skill tree."));

    case 30:
        // Lv30: Full Mastery  -  protagonist chooses one stat for permanent S-grade treatment.
        // AVProtagonist::ApplyLandmarkBonus(30) fires the selection screen (TODO Phase 17+).
        return FText::FromString(
            TEXT("Full Mastery reached  -  choose one stat for permanent S-grade treatment."));

    default:
        // Non-milestone level  -  no bonus to display.
        return FText::GetEmpty();
    }
}
