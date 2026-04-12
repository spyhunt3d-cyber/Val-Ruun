// VEnemyAIDecisionTree.cpp
// Enemy AI skill selection pipeline implementation.
//
// Pipeline per turn (called from VEnemyAIController::HandleTurnBegun):
//   1. GetSkillsForPhase(PhaseIndex)  — get phase-appropriate skill list
//   2. FilterEligibleSkills()          — remove cooldown/HP/difficulty failures
//   3. ComputeWeights()               — apply behaviour-mode multipliers
//   4. WeightedRandomIndex()          — pick one skill
//   5. RegisterSkillUsed()            — put selected skill on cooldown
//   (TickCooldowns is called at end of the enemy's full turn execution)

#include "VEnemyAIDecisionTree.h"
#include "Characters/VBaseCharacter.h"
#include "VGameConstants.h"

// -----------------------------------------------------------------------
// Setup
// -----------------------------------------------------------------------

void UVEnemyAIDecisionTree::Initialize(UVEnemySkillSet* InSkillSet, const FString& OwnerName)
{
    if (!InSkillSet)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VEnemyAIDecisionTree::Initialize — SkillSet is null for '%s'. "
                 "SelectSkill will always return null. Use legacy AI path instead."),
            *OwnerName);
        return;
    }

    CachedSkillSet = InSkillSet;
    CachedOwnerName = OwnerName;

    // Validate the asset once at init time so designers catch missing BasicAttackFallback early.
    CachedSkillSet->ValidateSkillSet(OwnerName);
}

// -----------------------------------------------------------------------
// Primary selection entry point
// -----------------------------------------------------------------------

UVEnemySkillData* UVEnemyAIDecisionTree::SelectSkill(
    int32 CurrentPhaseIndex,
    float EnemyHPPercent,
    EVAIBehaviorMode BehaviorMode,
    bool bIsNullbornDiff,
    const TArray<AVBaseCharacter*>& AlivePartyMembers)
{
    if (!CachedSkillSet)
    {
        // Not initialized — caller should have checked IsInitialized().
        UE_LOG(LogTemp, Warning,
            TEXT("VEnemyAIDecisionTree::SelectSkill called without a valid SkillSet on '%s'."),
            *CachedOwnerName);
        return nullptr;
    }

    // Passive mode: enemy takes no meaningful action this turn.
    // Return the basic attack fallback (lowest-impact option available).
    if (BehaviorMode == EVAIBehaviorMode::Passive)
    {
        return CachedSkillSet->BasicAttackFallback.Get();
    }

    // --- Step 1: Get phase-appropriate skill list ---
    TArray<UVEnemySkillData*> PhaseSkills = CachedSkillSet->GetSkillsForPhase(CurrentPhaseIndex);

    // --- Step 2: Filter by cooldown, HP thresholds, and difficulty ---
    TArray<UVEnemySkillData*> Eligible = FilterEligibleSkills(PhaseSkills, EnemyHPPercent, bIsNullbornDiff);

    // All skills filtered out — fall back to the guaranteed basic attack.
    if (Eligible.Num() == 0)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VEnemyAIDecisionTree::SelectSkill — no eligible skills for '%s' (phase %d, HP %.0f%%). "
                 "Using BasicAttackFallback."),
            *CachedOwnerName, CurrentPhaseIndex, EnemyHPPercent * 100.0f);
        return CachedSkillSet->BasicAttackFallback.Get();
    }

    // --- Step 3: Apply behaviour-mode weight multipliers ---
    TArray<float> Weights = ComputeWeights(Eligible, BehaviorMode);

    // --- Step 4: Weighted random roll ---
    int32 SelectedIndex = WeightedRandomIndex(Weights);
    if (SelectedIndex == INDEX_NONE)
    {
        // Should not happen after the Eligible.Num() == 0 guard above — safety fallback.
        return CachedSkillSet->BasicAttackFallback.Get();
    }

    return Eligible[SelectedIndex];
}

// -----------------------------------------------------------------------
// Cooldown management
// -----------------------------------------------------------------------

void UVEnemyAIDecisionTree::TickCooldowns()
{
    // Decrement all active counters. Collect entries that hit zero for cleanup.
    TArray<FName> Expired;
    for (auto& Pair : SkillCooldowns)
    {
        Pair.Value = FMath::Max(0, Pair.Value - 1);
        if (Pair.Value == 0)
        {
            Expired.Add(Pair.Key);
        }
    }

    // Remove entries that have cooled down to keep the map tidy.
    for (const FName& ID : Expired)
    {
        SkillCooldowns.Remove(ID);
    }
}

void UVEnemyAIDecisionTree::RegisterSkillUsed(UVEnemySkillData* SkillData)
{
    if (!SkillData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VEnemyAIDecisionTree::RegisterSkillUsed — null SkillData on '%s'. "
                 "Cooldown not registered."),
            *CachedOwnerName);
        return;
    }

    // Clamp cooldown to designer-safe bounds.
    int32 Cooldown = FMath::Clamp(
        SkillData->CooldownTurns,
        ValdruunConstants::EnemySkillMinCooldownTurns,
        ValdruunConstants::EnemySkillMaxCooldownTurns);

    SkillCooldowns.Add(SkillData->SkillID, Cooldown);
}

int32 UVEnemyAIDecisionTree::GetRemainingCooldown(FName SkillID) const
{
    const int32* Found = SkillCooldowns.Find(SkillID);
    return Found ? *Found : 0;
}

// -----------------------------------------------------------------------
// Pipeline step 2: Filter
// -----------------------------------------------------------------------

TArray<UVEnemySkillData*> UVEnemyAIDecisionTree::FilterEligibleSkills(
    const TArray<UVEnemySkillData*>& Candidates,
    float EnemyHPPercent,
    bool bIsNullbornDiff) const
{
    TArray<UVEnemySkillData*> Result;
    Result.Reserve(Candidates.Num());

    for (UVEnemySkillData* Skill : Candidates)
    {
        if (!Skill)
        {
            continue; // Null entries are designer errors — skip silently.
        }

        // Cooldown check: skill is unavailable while its counter > 0.
        const int32* CooldownRemaining = SkillCooldowns.Find(Skill->SkillID);
        if (CooldownRemaining && *CooldownRemaining > 0)
        {
            continue;
        }

        // Difficulty gate: bNullbornOnly skills only appear on Hard difficulty.
        if (Skill->bNullbornOnly && !bIsNullbornDiff)
        {
            continue;
        }

        // HP range check: skill must be within [RequiredMinHPPercent, RequiredMaxHPPercent].
        if (EnemyHPPercent > Skill->RequiredMaxHPPercent ||
            EnemyHPPercent < Skill->RequiredMinHPPercent)
        {
            continue;
        }

        Result.Add(Skill);
    }

    return Result;
}

// -----------------------------------------------------------------------
// Pipeline step 3: Compute weights
// -----------------------------------------------------------------------

TArray<float> UVEnemyAIDecisionTree::ComputeWeights(
    const TArray<UVEnemySkillData*>& FilteredSkills,
    EVAIBehaviorMode BehaviorMode) const
{
    TArray<float> Weights;
    Weights.Reserve(FilteredSkills.Num());

    for (UVEnemySkillData* Skill : FilteredSkills)
    {
        float Weight = static_cast<float>(Skill->SelectionWeight);

        switch (BehaviorMode)
        {
        case EVAIBehaviorMode::Erratic:
            // Complete randomisation — replaces the designer weight entirely.
            Weight = static_cast<float>(FMath::RandRange(1, 100));
            break;

        case EVAIBehaviorMode::Aggressive:
            // Boost offensive skills.
            if (Skill->SkillType == EVEnemySkillType::PhysicalAttack ||
                Skill->SkillType == EVEnemySkillType::ElementalAttack ||
                Skill->SkillType == EVEnemySkillType::AoEAttack ||
                Skill->SkillType == EVEnemySkillType::Signature)
            {
                Weight *= ValdruunConstants::AIAggressiveDamageWeightMultiplier;
            }
            break;

        case EVAIBehaviorMode::Defensive:
            // Boost survivability skills.
            if (Skill->SkillType == EVEnemySkillType::Shield ||
                Skill->SkillType == EVEnemySkillType::SelfBuff)
            {
                Weight *= ValdruunConstants::AIDefensiveSkillWeightMultiplier;
            }
            break;

        case EVAIBehaviorMode::Desperate:
            // Heavily favour boss-unique abilities when near death.
            if (Skill->SkillType == EVEnemySkillType::Signature ||
                Skill->SkillType == EVEnemySkillType::NullAbility)
            {
                Weight *= ValdruunConstants::AIDesperateSignatureWeightMultiplier;
            }
            break;

        case EVAIBehaviorMode::Balanced:
        case EVAIBehaviorMode::Passive:
        default:
            // Balanced/Passive: use base weight unchanged.
            break;
        }

        Weights.Add(FMath::Max(1.0f, Weight)); // Floor at 1 — a skill always has some chance.
    }

    return Weights;
}

// -----------------------------------------------------------------------
// Pipeline step 4: Weighted random roll
// -----------------------------------------------------------------------

int32 UVEnemyAIDecisionTree::WeightedRandomIndex(const TArray<float>& Weights) const
{
    if (Weights.Num() == 0)
    {
        return INDEX_NONE;
    }

    // Compute the total weight sum.
    float TotalWeight = 0.0f;
    for (float W : Weights)
    {
        TotalWeight += W;
    }

    if (TotalWeight <= 0.0f)
    {
        return 0; // Degenerate case — just return the first entry.
    }

    // Pick a random value in [0, TotalWeight) and walk the array.
    float Roll = FMath::FRand() * TotalWeight;
    float Accumulated = 0.0f;

    for (int32 i = 0; i < Weights.Num(); ++i)
    {
        Accumulated += Weights[i];
        if (Roll < Accumulated)
        {
            return i;
        }
    }

    // Floating point edge case: roll landed exactly on TotalWeight.
    return Weights.Num() - 1;
}
