#include "VSkillEffectDamage.h"
#include "VSkillNode.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VDamageCalculator.h"
#include "Combat/VCriticalHitSystem.h"
#include "Combat/VBreakSystem.h"
#include "Combat/VCombatComponent.h"
#include "Combat/VStatusEffectManager.h"
#include "VDifficultySubsystem.h"
#include "Engine/World.h"
#include "GameFramework/GameInstance.h"


void UVSkillEffectDamage::Execute(
    AVBaseCharacter*                Caster,
    const TArray<AVBaseCharacter*>& Targets,
    const UVSkillNode*              SkillNode,
    UWorld*                         World)
{
    // Guard against bad inputs — these should never happen in a live game
    // but log clearly so designers can spot misconfigured skill data assets.
    if (!IsValid(Caster) || !IsValid(SkillNode) || !IsValid(World))
    {
        UE_LOG(LogTemp, Warning, TEXT("VSkillEffectDamage: Execute called with null Caster, SkillNode, or World. Skipping."));
        return;
    }

    if (Targets.IsEmpty())
    {
        // Not an error — the target may have died mid-combo. Silent skip.
        return;
    }

    // ── Read difficulty from subsystem ──────────────────────────────────
    // Default to 1.0 (Normal) if the subsystem is unavailable.
    float DifficultyMultiplier = 1.0f;
    if (UGameInstance* GI = World->GetGameInstance())
    {
        if (UVDifficultySubsystem* DiffSubsystem = GI->GetSubsystem<UVDifficultySubsystem>())
        {
            DifficultyMultiplier = DiffSubsystem->GetDamageMultiplier();
        }
    }

    // ── Get caster effective stats ──────────────────────────────────────
    const FVCharacterStats CasterStats = Caster->GetStatWithModifiers();

    // ── Roll crit once per skill use — same result applies to all targets ─
    // Some skills have inherent crit bonuses; those would be read from
    // SkillNode in a future extension. For now, base 5% only.
    const float BonusCritChance = 0.0f;
    const bool bIsCritical = UVCriticalHitSystem::RollCrit(BonusCritChance);

    // ── Track how much damage was dealt to the first target (for self-damage) ─
    float DamageDealtToFirstTarget = 0.0f;

    for (int32 TargetIdx = 0; TargetIdx < Targets.Num(); ++TargetIdx)
    {
        AVBaseCharacter* Target = Targets[TargetIdx];
        if (!IsValid(Target) || !Target->IsAlive())
        {
            // Skip dead or invalid targets mid-AoE.
            continue;
        }

        // ── Build damage params from caster, target, and skill ──────────
        FVDamageParams Params;
        Params.AttackerStats         = CasterStats;
        Params.DefenderStats         = Target->GetStatWithModifiers();
        Params.SkillMultiplier       = SkillNode->PowerMultiplier;
        Params.AttackElement         = SkillNode->SkillElement;
        Params.DefenderElement       = EVElementType::None;  // Phase 51: read from VEnemyData
        Params.AttackerRow           = Caster->BattleRow;
        Params.bIsCritical           = bIsCritical;
        Params.bIsStaggered          = false;  // Read from VBreakSystem below
        Params.bIsPhysical           = !SkillNode->bIsMagicSkill;
        Params.DifficultyMultiplier  = DifficultyMultiplier;

        // Check if target is staggered — stagger bonus multiplier applies (×1.5).
        if (UVBreakSystem* TargetBreak = Target->BreakSystem)
        {
            Params.bIsStaggered = TargetBreak->IsStaggered();
        }

        // Collect active status effects from both sides for the damage formula.
        if (UVStatusEffectManager* CasterStatus = Caster->StatusEffectManager)
        {
            Params.ActiveAttackerEffects = CasterStatus->ActiveEffects;
        }
        if (UVStatusEffectManager* TargetStatus = Target->StatusEffectManager)
        {
            Params.ActiveDefenderEffects = TargetStatus->ActiveEffects;
        }

        // ── Calculate final damage ───────────────────────────────────────
        const FVDamageResult Result = UVDamageCalculator::CalculateDamage(Params);

        // ── Apply damage to target ──────────────────────────────────────
        Target->TakeDamage(Result.FinalDamage, SkillNode->SkillElement, Caster);

        // ── Attempt to break a shield layer on the target ───────────────
        // Null element bypasses element matching and always breaks a layer.
        if (UVBreakSystem* TargetBreak = Target->BreakSystem)
        {
            TargetBreak->TryBreakLayer(SkillNode->SkillElement);
        }

        // ── Notify caster's CombatComponent of damage dealt ─────────────
        // VCombatComponent uses this to fill the Burst Bar (+8 per hit).
        if (UVCombatComponent* CasterCombat = Caster->CombatComponent)
        {
            CasterCombat->NotifyDamageDealt(Result.FinalDamage);
        }

        // Save damage on first target for potential self-damage calculation.
        if (TargetIdx == 0)
        {
            DamageDealtToFirstTarget = Result.FinalDamage;
        }
    }

    // ── Apply self-damage for Forbidden Techniques with self-damage components ─
    // Only fires if the executor configured bApplySelfDamage = true (GDD § 5.3).
    if (bApplySelfDamage && SelfDamagePercent > 0.0f && DamageDealtToFirstTarget > 0.0f)
    {
        // Self-damage uses EVElementType::None (physical) — it is not elemental.
        const float SelfDamageAmount = DamageDealtToFirstTarget * SelfDamagePercent;
        Caster->TakeDamage(SelfDamageAmount, EVElementType::None, Caster);

        UE_LOG(LogTemp, Log,
            TEXT("VSkillEffectDamage: Forbidden self-damage %.1f applied to %s"),
            SelfDamageAmount,
            *Caster->DisplayName.ToString());
    }
}
