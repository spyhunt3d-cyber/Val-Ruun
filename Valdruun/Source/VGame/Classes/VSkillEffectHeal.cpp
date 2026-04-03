#include "VSkillEffectHeal.h"
#include "VSkillNode.h"
#include "Characters/VBaseCharacter.h"


void UVSkillEffectHeal::Execute(
    AVBaseCharacter*                Caster,
    const TArray<AVBaseCharacter*>& Targets,
    const UVSkillNode*              SkillNode,
    UWorld*                         World)
{
    // Guard: HealAmount must be positive. If the executor didn't set it,
    // nothing useful can happen here.
    if (HealAmount <= 0.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillEffectHeal: HealAmount is 0 for skill %s. Did the executor compute MAG * PowerMultiplier?"),
            IsValid(SkillNode) ? *SkillNode->NodeID.ToString() : TEXT("(null)"));
        return;
    }

    for (AVBaseCharacter* Target : Targets)
    {
        if (!IsValid(Target))
        {
            continue;
        }

        // For revive heals, allow targeting dead characters.
        // For normal heals, skip dead characters.
        const bool bTargetIsDead = !Target->IsAlive();
        if (bTargetIsDead && !bIsRevive)
        {
            // Normal heals cannot target dead characters.
            continue;
        }

        if (HealType == EVHealType::HP)
        {
            if (bIsRevive && bTargetIsDead)
            {
                // Revive path: reset the dead flag, restore HP.
                // Phase 51 will add a proper AVBaseCharacter::Revive() function.
                // For now, directly restore HP via Heal() after clearing the dead state.
                Target->BaseStats.CurrentHP = 0.0f;   // Ensure HP starts at 0 before heal
                Target->Heal(HealAmount);

                UE_LOG(LogTemp, Log,
                    TEXT("VSkillEffectHeal: Revived %s with %.1f HP via skill %s"),
                    *Target->DisplayName.ToString(),
                    HealAmount,
                    IsValid(SkillNode) ? *SkillNode->NodeID.ToString() : TEXT("(null)"));
            }
            else
            {
                // Normal HP heal. Heal() caps at MaxHP internally.
                Target->Heal(HealAmount);

                UE_LOG(LogTemp, Log,
                    TEXT("VSkillEffectHeal: Healed %s for %.1f HP via skill %s"),
                    *Target->DisplayName.ToString(),
                    HealAmount,
                    IsValid(SkillNode) ? *SkillNode->NodeID.ToString() : TEXT("(null)"));
            }
        }
        else  // HealType == EVHealType::MP
        {
            // Restore MP. There is no AVBaseCharacter::RestoreMP() — MP restoration
            // goes through this effect. Clamp to MaxMP.
            const float OldMP  = Target->BaseStats.CurrentMP;
            const float MaxMP  = Target->BaseStats.MaxMP;
            Target->BaseStats.CurrentMP = FMath::Clamp(OldMP + HealAmount, 0.0f, MaxMP);

            UE_LOG(LogTemp, Log,
                TEXT("VSkillEffectHeal: Restored %.1f MP to %s (%.1f -> %.1f / %.1f) via skill %s"),
                HealAmount,
                *Target->DisplayName.ToString(),
                OldMP,
                Target->BaseStats.CurrentMP,
                MaxMP,
                IsValid(SkillNode) ? *SkillNode->NodeID.ToString() : TEXT("(null)"));
        }
    }
}
