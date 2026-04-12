// VEnemySkillSet.h
// The complete skill repertoire for one enemy type, held as a DataAsset on UVEnemyData.
//
// A skill set contains:
//   - A list of available skills (UVEnemySkillData entries)
//   - A basic attack fallback (used when no skill passes the decision tree filters)
//   - Per-skill selection weights (override the default weight on each UVEnemySkillData)
//   - Phase overrides (boss-specific: different skill lists per combat phase)
//
// Create one DataAsset per enemy archetype: DA_SkillSet_<EnemyID>
// (e.g. DA_SkillSet_Ashwolf, DA_SkillSet_ArchonZerathel)

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VEnemySkillData.h"
#include "VEnemySkillSet.generated.h"

// Forward-declared below; full include is in the .h because TObjectPtr<UVEnemySkillData>
// appears inside a UPROPERTY-marked TArray — UE reflection needs the full type here.

/**
 * FVPhaseSkillOverride
 *
 * Replaces the base skill list with a new set when the boss enters a specific phase.
 * PhaseIndex is 0-based and matches VBossCharacter::CurrentPhaseIndex after transition.
 *
 * Example: PhaseIndex=1, Skills=[ScorchBreath_Enhanced, VolcanoSlam]
 * → when the boss enters phase 2, it uses these skills instead of the base list.
 *
 * Phases not listed here fall back to the base Skills array.
 */
USTRUCT(BlueprintType)
struct FVPhaseSkillOverride
{
    GENERATED_BODY()

    /** 0-based phase index this override applies to.
     *  Phase 0 = initial phase (before any transition). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
    int32 PhaseIndex = 1;

    /** Skills available in this phase. Replaces (does not append to) the base list.
     *  Leave empty to revert to the base list for this phase. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
    TArray<TObjectPtr<UVEnemySkillData>> Skills;

    /** Behaviour mode the AI adopts when entering this phase.
     *  Applied immediately on phase transition before the next turn selection. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
    EVAIBehaviorMode BehaviorModeOnEnter = EVAIBehaviorMode::Balanced;
};

/**
 * UVEnemySkillSet
 *
 * Container DataAsset that holds all skills for one enemy type.
 * Referenced by UVEnemyData::SkillSet (added in Task 6).
 * The AI decision tree calls GetSkillsForPhase(PhaseIndex) each turn to get
 * the correct skill list, then filters and weights to select one skill to use.
 */
UCLASS(BlueprintType)
class VGAME_API UVEnemySkillSet : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // -------------------------------------------------------------------------
    // Base skill list (used unless a PhaseSkillOverride covers the current phase)
    // -------------------------------------------------------------------------

    /** All skills available to this enemy in phase 0 (and any phase with no override).
     *  Maximum ValdruunConstants::EnemySkillSetMaxSkills (12) entries.
     *  The decision tree picks one per turn via weighted random after filtering. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills")
    TArray<TObjectPtr<UVEnemySkillData>> Skills;

    /** Fallback basic attack used when ALL skills in the current phase list are on
     *  cooldown or fail the HP / difficulty filter. Should be a simple PhysicalAttack
     *  with no cooldown and RequiredMaxHPPercent = 1.0.
     *  Must not be null — the decision tree asserts this in ValidateSkillSet(). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills")
    TObjectPtr<UVEnemySkillData> BasicAttackFallback;

    // -------------------------------------------------------------------------
    // Phase overrides (bosses only — leave empty for regular enemies)
    // -------------------------------------------------------------------------

    /** List of per-phase skill replacements.
     *  Looked up by PhaseIndex. If none matches the current phase, the base
     *  Skills array is used.
     *  Leave empty for non-boss enemies — they have only one phase. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase Overrides")
    TArray<FVPhaseSkillOverride> PhaseSkillOverrides;

    // -------------------------------------------------------------------------
    // Queries (called by VEnemyAIDecisionTree)
    // -------------------------------------------------------------------------

    /**
     * Returns the skill list appropriate for the given combat phase.
     * Searches PhaseSkillOverrides for a matching PhaseIndex.
     * Falls back to the base Skills array if no override matches.
     * PhaseIndex 0 always uses the base Skills array (no override needed).
     *
     * @param PhaseIndex  Current boss phase (0-based). Regular enemies always pass 0.
     * @return            TArray of skill DataAsset pointers for this phase.
     */
    UFUNCTION(BlueprintPure, Category = "Enemy Skill Set")
    TArray<UVEnemySkillData*> GetSkillsForPhase(int32 PhaseIndex) const;

    /**
     * Returns the BehaviorModeOnEnter for the given phase, or Balanced if no override.
     * Called by VBossCharacter::UpdatePhaseSkills after each phase transition.
     *
     * @param PhaseIndex  The phase the boss just entered.
     * @return            The EVAIBehaviorMode to adopt for the new phase.
     */
    UFUNCTION(BlueprintPure, Category = "Enemy Skill Set")
    EVAIBehaviorMode GetBehaviorModeForPhase(int32 PhaseIndex) const;

    /**
     * Basic validation: logs a warning if BasicAttackFallback is null or Skills is empty.
     * Called once by VEnemyAIDecisionTree::Initialize() so designers catch data errors early.
     *
     * @param OwnerName  Actor name of the enemy using this set (for readable log output).
     * @return           True if the set is valid; false if BasicAttackFallback is missing.
     */
    UFUNCTION(BlueprintCallable, Category = "Enemy Skill Set")
    bool ValidateSkillSet(const FString& OwnerName) const;
};
