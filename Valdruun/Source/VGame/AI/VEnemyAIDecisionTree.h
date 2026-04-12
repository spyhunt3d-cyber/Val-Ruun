// VEnemyAIDecisionTree.h
// The skill selection brain for an enemy AI turn.
//
// This is a UObject (NOT a UActorComponent) — it is owned as a UPROPERTY on
// VEnemyAIController and created with NewObject<>(this) in OnPossess().
// It has no Tick, no BeginPlay — it is a pure decision-making utility object.
//
// DESIGN: The decision tree uses a 5-step pipeline each turn:
//   1. GetSkillsForPhase() from the SkillSet — gets the right list for boss phases
//   2. Filter — removes skills on cooldown or outside HP/difficulty requirements
//   3. Apply behaviour mode — multiplies weights based on EVAIBehaviorMode
//   4. Weighted random roll — picks one skill from the surviving candidates
//   5. TickCooldowns() — decrements all cooldown counters at end of turn
//
// If all skills are filtered out, BasicAttackFallback is returned automatically.
//
// THREAD SAFETY: Not thread safe. Called only from the game thread via
// VEnemyAIController::HandleTurnBegun().

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VEnemySkillData.h"
#include "VEnemySkillSet.h"
#include "VEnemyAIDecisionTree.generated.h"

// Forward declarations — only pointers used in method signatures.
class AVBaseCharacter;

/**
 * UVEnemyAIDecisionTree
 *
 * Selects which skill an enemy should use on its turn.
 * Owned by UVEnemyAIController — one instance per controller.
 */
UCLASS()
class VGAME_API UVEnemyAIDecisionTree : public UObject
{
    GENERATED_BODY()

public:

    // -------------------------------------------------------------------------
    // Setup (called from VEnemyAIController::OnPossess)
    // -------------------------------------------------------------------------

    /**
     * Binds this decision tree to a skill set and validates the asset.
     * Must be called immediately after NewObject<>() in OnPossess.
     * Logs a warning if SkillSet is null (caller should check SkillSet before creating).
     *
     * @param InSkillSet   The enemy's skill repertoire DataAsset.
     * @param OwnerName    Actor display name — used in log messages for readability.
     */
    void Initialize(UVEnemySkillSet* InSkillSet, const FString& OwnerName);

    // -------------------------------------------------------------------------
    // Primary selection entry point (called each turn)
    // -------------------------------------------------------------------------

    /**
     * Selects the best skill for this turn using the 5-step pipeline.
     * Returns BasicAttackFallback if all skills are filtered out.
     * Never returns null as long as Initialize() was called with a valid SkillSet.
     *
     * @param CurrentPhaseIndex   Boss phase (0-based). Regular enemies pass 0.
     * @param EnemyHPPercent      Current HP / MaxHP [0.0 – 1.0].
     * @param BehaviorMode        Current tactical posture (set by phase or HP thresholds).
     * @param bIsNullbornDiff     True if difficulty is The Nullborn (Hard).
     * @param AlivePartyMembers   The living party — used for targeting-type context.
     * @return                    Selected UVEnemySkillData* — never null after valid Initialize().
     */
    UFUNCTION(BlueprintCallable, Category = "AI Decision Tree")
    UVEnemySkillData* SelectSkill(
        int32 CurrentPhaseIndex,
        float EnemyHPPercent,
        EVAIBehaviorMode BehaviorMode,
        bool bIsNullbornDiff,
        const TArray<AVBaseCharacter*>& AlivePartyMembers);

    // -------------------------------------------------------------------------
    // Cooldown management (called at end of every enemy turn)
    // -------------------------------------------------------------------------

    /**
     * Decrements all active cooldown counters by 1.
     * Call this at the END of the enemy's turn (after the skill is executed),
     * NOT at the start — otherwise the skill used THIS turn would immediately
     * count down one tick before the turn resolves.
     *
     * Also decrements counters for skills NOT used this turn, so a skill on a
     * 2-turn cooldown becomes available again two full enemy turns later.
     */
    UFUNCTION(BlueprintCallable, Category = "AI Decision Tree")
    void TickCooldowns();

    /**
     * Puts a skill on cooldown after it is used.
     * VEnemyAIController calls this immediately after SelectSkill() returns a skill.
     * The cooldown is taken from SkillData->CooldownTurns, clamped to
     * [EnemySkillMinCooldownTurns, EnemySkillMaxCooldownTurns].
     *
     * @param SkillData  The skill that was just selected and queued for execution.
     */
    UFUNCTION(BlueprintCallable, Category = "AI Decision Tree")
    void RegisterSkillUsed(UVEnemySkillData* SkillData);

    // -------------------------------------------------------------------------
    // Queries
    // -------------------------------------------------------------------------

    /**
     * Returns how many turns remain before a skill is available again.
     * 0 = ready to use. Used by debug HUD displays and plan validation.
     *
     * @param SkillID  The FName ID of the skill to check.
     * @return         Turns remaining; 0 if not on cooldown or ID unknown.
     */
    UFUNCTION(BlueprintPure, Category = "AI Decision Tree")
    int32 GetRemainingCooldown(FName SkillID) const;

    /**
     * Returns true if Initialize() was called with a non-null SkillSet.
     * VEnemyAIController checks this before calling SelectSkill.
     */
    UFUNCTION(BlueprintPure, Category = "AI Decision Tree")
    bool IsInitialized() const { return CachedSkillSet != nullptr; }

private:

    // -------------------------------------------------------------------------
    // Internal pipeline steps
    // -------------------------------------------------------------------------

    /**
     * Step 2 — Filter: removes skills that fail cooldown, HP, or difficulty checks.
     * Returns only the skills eligible to be selected this turn.
     *
     * @param Candidates       Skills from GetSkillsForPhase() — the raw phase list.
     * @param EnemyHPPercent   Enemy's current HP fraction [0,1].
     * @param bIsNullbornDiff  True on Hard difficulty — allows bNullbornOnly skills.
     * @return                 Filtered list of eligible skills (may be empty).
     */
    TArray<UVEnemySkillData*> FilterEligibleSkills(
        const TArray<UVEnemySkillData*>& Candidates,
        float EnemyHPPercent,
        bool bIsNullbornDiff) const;

    /**
     * Step 3 — Apply behaviour mode: adjusts each skill's effective weight.
     * Returns a parallel array of weights corresponding 1:1 with FilteredSkills.
     *
     * Weight rules:
     *   Aggressive: damage types (Physical/Elemental/AoE) × AIAggressiveDamageWeightMultiplier
     *   Defensive:  shield/buff types (Shield/SelfBuff/Defensive) × AIDefensiveSkillWeightMultiplier
     *   Desperate:  Signature/NullAbility × AIDesperateSignatureWeightMultiplier
     *   Erratic:    all weights replaced by FMath::RandRange(1, 100) — pure chaos
     *   Passive:    not handled here; caller returns BasicAttackFallback early
     *   Balanced:   weights used unchanged from UVEnemySkillData::SelectionWeight
     *
     * @param FilteredSkills  Skills that passed the filter step.
     * @param BehaviorMode    The AI's current tactical posture.
     * @return                Float weights parallel to FilteredSkills.
     */
    TArray<float> ComputeWeights(
        const TArray<UVEnemySkillData*>& FilteredSkills,
        EVAIBehaviorMode BehaviorMode) const;

    /**
     * Step 4 — Weighted random roll: picks one index from the weight array.
     * Uses FMath::FRand() so the result is repeatable when a seed is set (useful for tests).
     * Returns INDEX_NONE if Weights is empty.
     *
     * @param Weights  Parallel weight array from ComputeWeights.
     * @return         Selected array index, or INDEX_NONE.
     */
    int32 WeightedRandomIndex(const TArray<float>& Weights) const;

    // -------------------------------------------------------------------------
    // State
    // -------------------------------------------------------------------------

    /** The skill repertoire assigned in Initialize(). Never reassigned after that. */
    UPROPERTY()
    TObjectPtr<UVEnemySkillSet> CachedSkillSet;

    /**
     * Cooldown counters keyed by SkillID FName.
     * A skill is on cooldown when its value > 0.
     * TickCooldowns() decrements all entries; 0-value entries are cleaned up lazily.
     */
    TMap<FName, int32> SkillCooldowns;

    /** Cached owner name for log messages — set once in Initialize(). */
    FString CachedOwnerName;
};
