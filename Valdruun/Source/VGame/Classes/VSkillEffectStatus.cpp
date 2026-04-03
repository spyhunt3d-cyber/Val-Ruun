#include "VSkillEffectStatus.h"
#include "VSkillNode.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VStatusEffectManager.h"


void UVSkillEffectStatus::Execute(
    AVBaseCharacter*                Caster,
    const TArray<AVBaseCharacter*>& Targets,
    const UVSkillNode*              SkillNode,
    UWorld*                         World)
{
    // Guard against missing skill data — status effect fields must be configured
    // on the UVSkillNode data asset in the Content Browser.
    if (!IsValid(SkillNode))
    {
        UE_LOG(LogTemp, Warning, TEXT("VSkillEffectStatus: SkillNode is null. Skipping."));
        return;
    }

    // EVStatusEffect::None means the designer did not configure an effect.
    // This is not an error — skill nodes with bIsStatusSkill but no configured
    // effect are silently skipped. The data asset needs to be filled in.
    if (SkillNode->AppliedStatusEffect == EVStatusEffect::None)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillEffectStatus: SkillNode '%s' has no AppliedStatusEffect configured. Skipping."),
            *SkillNode->NodeID.ToString());
        return;
    }

    // Apply the status effect to every valid, living target.
    for (AVBaseCharacter* Target : Targets)
    {
        if (!IsValid(Target) || !Target->IsAlive())
        {
            // Skip dead or invalid targets — no point applying Bleed to a corpse.
            continue;
        }

        if (!IsValid(Target->StatusEffectManager))
        {
            // All AVBaseCharacter instances should have a VStatusEffectManager.
            // Log a warning and continue rather than crashing.
            UE_LOG(LogTemp, Warning,
                TEXT("VSkillEffectStatus: Target '%s' has no StatusEffectManager. Skipping."),
                *Target->DisplayName.ToString());
            continue;
        }

        // Delegate to VStatusEffectManager — it owns the logic for stacking rules,
        // NullriftStack caps (max 5), and Stagger forwarding to VBreakSystem.
        Target->StatusEffectManager->ApplyEffect(
            SkillNode->AppliedStatusEffect,
            SkillNode->StatusEffectDuration);

        UE_LOG(LogTemp, Log,
            TEXT("VSkillEffectStatus: Applied %s (%d turns) to %s via skill %s"),
            *UEnum::GetValueAsString(SkillNode->AppliedStatusEffect),
            SkillNode->StatusEffectDuration,
            *Target->DisplayName.ToString(),
            *SkillNode->NodeID.ToString());
    }
}
