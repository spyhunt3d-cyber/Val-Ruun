#include "VSkillEffectBuff.h"
#include "VSkillNode.h"
#include "Characters/VBaseCharacter.h"


void UVSkillEffectBuff::Execute(
    AVBaseCharacter*                Caster,
    const TArray<AVBaseCharacter*>& Targets,
    const UVSkillNode*              SkillNode,
    UWorld*                         World)
{
    // Validate required data.
    if (!IsValid(SkillNode) || Duration <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillEffectBuff: Invalid SkillNode or zero Duration. Skipping."));
        return;
    }

    // Build the buff descriptor that will be stored on each target.
    // BuffID is derived from the skill NodeID + the stat being modified
    // to prevent duplicate stacking (e.g., two Warcry buffs don't double-stack).
    const FString StatSuffix = UEnum::GetValueAsString(StatTarget);
    const FName BuffID = FName(*(SkillNode->NodeID.ToString() + TEXT("_") + StatSuffix));

    FVActiveBuff Buff;
    Buff.BuffID         = BuffID;
    Buff.StatTarget     = StatTarget;
    Buff.Multiplier     = Multiplier;
    Buff.TurnsRemaining = Duration;
    Buff.bIsDebuff      = bIsDebuff;

    // Apply the buff to each valid, living target.
    for (AVBaseCharacter* Target : Targets)
    {
        if (!IsValid(Target) || !Target->IsAlive())
        {
            // Skip dead targets — buffs on corpses serve no purpose.
            continue;
        }

        // Find an existing buff with the same ID and update it (refresh duration),
        // rather than stacking a second copy. This prevents unlimited stat inflation
        // from repeated casts of the same buff skill.
        bool bRefreshed = false;
        for (FVActiveBuff& Existing : Target->ActiveBuffs)
        {
            if (Existing.BuffID == BuffID)
            {
                // Refresh duration to the new cast's duration (take the longer one
                // if the new cast would actually reduce remaining time).
                Existing.TurnsRemaining = FMath::Max(Existing.TurnsRemaining, Duration);
                bRefreshed = true;
                break;
            }
        }

        if (!bRefreshed)
        {
            // New buff — add to the active list.
            Target->ActiveBuffs.Add(Buff);
        }

        UE_LOG(LogTemp, Log,
            TEXT("VSkillEffectBuff: %s buff '%s' (%.0f%% %s, %d turns) applied to %s"),
            bIsDebuff ? TEXT("Debuff") : TEXT("Buff"),
            *BuffID.ToString(),
            FMath::Abs(Multiplier) * 100.0f,
            *StatSuffix,
            Duration,
            *Target->DisplayName.ToString());
    }
}
