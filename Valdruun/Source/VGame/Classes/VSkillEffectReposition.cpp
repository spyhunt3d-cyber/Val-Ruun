#include "VSkillEffectReposition.h"
#include "VSkillNode.h"
#include "Characters/VBaseCharacter.h"


void UVSkillEffectReposition::Execute(
    AVBaseCharacter*                Caster,
    const TArray<AVBaseCharacter*>& Targets,
    const UVSkillNode*              SkillNode,
    UWorld*                         World)
{
    // Move each target to TargetRow. Skip targets already in that row —
    // no wasted animation triggers and no log spam.
    for (AVBaseCharacter* Target : Targets)
    {
        if (!IsValid(Target) || !Target->IsAlive())
        {
            // Dead targets cannot be repositioned.
            continue;
        }

        if (Target->BattleRow == TargetRow)
        {
            // Already in the correct row — nothing to do.
            continue;
        }

        // Apply the new row. VDamageCalculator reads BattleRow live on every
        // subsequent hit, so the change takes effect immediately.
        const EVBattleRow OldRow = Target->BattleRow;
        Target->BattleRow = TargetRow;

        UE_LOG(LogTemp, Log,
            TEXT("VSkillEffectReposition: %s moved from row %s to %s via skill %s"),
            *Target->DisplayName.ToString(),
            *UEnum::GetValueAsString(OldRow),
            *UEnum::GetValueAsString(TargetRow),
            *SkillNode->NodeID.ToString());
    }
}
