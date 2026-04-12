// VEnemySkillSet.cpp
// Implementation of UVEnemySkillSet query methods.
// All skill selection logic lives in VEnemyAIDecisionTree — this file only
// answers structural questions about which skills exist for a given phase.

#include "VEnemySkillSet.h"

// -----------------------------------------------------------------------
// UVEnemySkillSet
// -----------------------------------------------------------------------

TArray<UVEnemySkillData*> UVEnemySkillSet::GetSkillsForPhase(int32 PhaseIndex) const
{
    // Phase 0 always uses the base Skills array — no override needed for initial phase.
    if (PhaseIndex > 0)
    {
        for (const FVPhaseSkillOverride& Override : PhaseSkillOverrides)
        {
            if (Override.PhaseIndex == PhaseIndex && Override.Skills.Num() > 0)
            {
                // Convert TArray<TObjectPtr<>> to TArray<raw ptr> for Blueprint compat.
                TArray<UVEnemySkillData*> Result;
                Result.Reserve(Override.Skills.Num());
                for (const TObjectPtr<UVEnemySkillData>& Skill : Override.Skills)
                {
                    if (Skill.Get())
                    {
                        Result.Add(Skill.Get());
                    }
                }
                return Result;
            }
        }
    }

    // No matching override — return the base list.
    TArray<UVEnemySkillData*> Result;
    Result.Reserve(Skills.Num());
    for (const TObjectPtr<UVEnemySkillData>& Skill : Skills)
    {
        if (Skill.Get())
        {
            Result.Add(Skill.Get());
        }
    }
    return Result;
}

EVAIBehaviorMode UVEnemySkillSet::GetBehaviorModeForPhase(int32 PhaseIndex) const
{
    // Phase 0 has no override by design — boss starts Balanced.
    for (const FVPhaseSkillOverride& Override : PhaseSkillOverrides)
    {
        if (Override.PhaseIndex == PhaseIndex)
        {
            return Override.BehaviorModeOnEnter;
        }
    }
    return EVAIBehaviorMode::Balanced;
}

bool UVEnemySkillSet::ValidateSkillSet(const FString& OwnerName) const
{
    bool bValid = true;

    // BasicAttackFallback must always be assigned — the decision tree relies on it.
    if (!BasicAttackFallback.Get())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VEnemySkillSet::ValidateSkillSet — BasicAttackFallback is null on '%s'. "
                 "The AI will have no attack when all skills are on cooldown."),
            *OwnerName);
        bValid = false;
    }

    // An empty base skill list is legal (boss uses only phase overrides), but worth flagging.
    if (Skills.Num() == 0 && PhaseSkillOverrides.Num() == 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VEnemySkillSet::ValidateSkillSet — Skills array is empty and no phase overrides exist on '%s'. "
                 "Only the BasicAttackFallback will ever be used."),
            *OwnerName);
    }

    return bValid;
}
