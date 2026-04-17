#include "Combat/VSkillPreviewSystem.h"

// Full includes in the .cpp — header only forward-declares these types.
#include "Classes/VSkillNode.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VBreakSystem.h"
#include "Combat/VDamageCalculator.h"
#include "World/VDifficultySubsystem.h"
#include "AI/VEnemyCharacter.h"
#include "AI/VEnemyData.h"
#include "Engine/World.h"


// =============================================================================
// CalculateSkillPreview
// =============================================================================

FVSkillPreviewResult UVSkillPreviewSystem::CalculateSkillPreview(
    const UObject*                  WorldContext,
    const UVSkillNode*              Skill,
    const AVBaseCharacter*          Attacker,
    const TArray<AVBaseCharacter*>& Targets)
{
    // Start with a default-constructed (invalid) result.
    FVSkillPreviewResult Result;

    // ── Input validation ────────────────────────────────────────────────────

    if (!Skill)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VSkillPreviewSystem: CalculateSkillPreview called with null Skill."));
        return Result;
    }

    if (!Attacker)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VSkillPreviewSystem: CalculateSkillPreview called with null Attacker."));
        return Result;
    }

    if (!WorldContext)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VSkillPreviewSystem: CalculateSkillPreview called with null WorldContext."));
        return Result;
    }

    // ── Passthrough classification fields ────────────────────────────────────
    // These are copied directly from the skill data asset with no computation.

    Result.bIsDamageSkill            = Skill->bIsDamageSkill;
    Result.bIsHealingSkill           = Skill->bIsHealingSkill;
    Result.bIsReviveSkill            = Skill->bIsReviveSkill;
    Result.bIsBuffSkill              = Skill->bIsBuffSkill;
    Result.bIsRepositionSkill        = Skill->bIsRepositionSkill;
    Result.RepositionTargetRow       = Skill->RepositionTargetRow;
    Result.AppliedStatusEffect       = Skill->AppliedStatusEffect;
    Result.StatusEffectDuration      = Skill->StatusEffectDuration;
    Result.BuffStatChangeDescription = Skill->BuffStatChangeDescription;
    Result.TargetScope               = Skill->TargetScope;

    // ── Identify the primary target ──────────────────────────────────────────
    // AoE skills show representative results for the first target in the array.
    // Self / ally skills (BuffSkill, HealSkill) may have an empty Targets array.

    const AVBaseCharacter* PrimaryTarget = (Targets.Num() > 0) ? Targets[0] : nullptr;

    // ── Damage preview ───────────────────────────────────────────────────────

    if (Skill->bIsDamageSkill && PrimaryTarget)
    {
        // Resolve the defender's primary element affinity.
        // Element affinity is stored on UVEnemyData (not on AVBaseCharacter directly).
        // Party members and unknown actors use EVElementType::None (non-elemental).
        EVElementType DefenderElement = EVElementType::None;
        const AVEnemyCharacter* EnemyTarget = Cast<AVEnemyCharacter>(PrimaryTarget);
        if (EnemyTarget)
        {
            const UVEnemyData* EnemyData = EnemyTarget->GetEnemyData();
            if (EnemyData)
            {
                DefenderElement = EnemyData->PrimaryElement;
            }
        }

        // Populate the shared damage params.
        // Notes:
        //   • AttackerStats / DefenderStats use BaseStats (not GetStatWithModifiers),
        //     because the preview shows an approximate "clean state" projection.
        //   • DifficultyMultiplier = 1.0 for player-dealt damage per VDamageCalculator docs.
        //   • bIsStaggered = false — we show a baseline range; the widget can add
        //     a separate "stagger bonus" line if bWouldStagger is true.
        FVDamageParams Params;
        Params.AttackerStats       = Attacker->BaseStats;
        Params.DefenderStats       = PrimaryTarget->BaseStats;
        Params.SkillMultiplier     = Skill->PowerMultiplier;
        Params.AttackElement       = Skill->SkillElement;
        Params.DefenderElement     = DefenderElement;
        Params.AttackerRow         = Attacker->BattleRow;
        Params.bIsPhysical         = !Skill->bIsMagicSkill;  // magic flag = not physical
        Params.bIsStaggered        = false;
        Params.DifficultyMultiplier = 1.0f;

        // Resonance / True Damage: Null element magic skills bypass all defense.
        // This mirrors the bIsTrueDamage logic documented in VDamageCalculator.h.
        Params.bIsTrueDamage = (Skill->SkillElement == EVElementType::Null && Skill->bIsMagicSkill);
        Result.bIsTrueDamage = Params.bIsTrueDamage;

        // ── Normal hit (bIsCritical = false) → minimum projected damage ────────
        Params.bIsCritical = false;
        const FVDamageResult NormalResult = UVDamageCalculator::CalculateDamage(Params);
        Result.ProjectedDamageMin = NormalResult.FinalDamage;

        // Read element effectiveness from the normal-hit breakdown.
        // Both the normal and crit hits have the same ElementMultiplier, so we only
        // need to compute this once.
        Result.ElementMultiplier = NormalResult.ElementMultiplier;
        Result.bIsWeakness       = NormalResult.bWasWeakness;
        Result.bIsResisted       = NormalResult.bWasResisted;

        // ── Critical hit (bIsCritical = true) → maximum projected damage ───────
        Params.bIsCritical = true;
        const FVDamageResult CritResult = UVDamageCalculator::CalculateDamage(Params);
        Result.ProjectedDamageMax = CritResult.FinalDamage;

        // ── Shield break simulation (read-only — no state mutation) ────────────
        // BreakSystem is a TObjectPtr UPROPERTY on AVBaseCharacter, always valid
        // after BeginPlay. The shield array may simply be empty for no-shield enemies.
        const UVBreakSystem* BreakComp = PrimaryTarget->BreakSystem.Get();
        Result.ShieldLayersWouldBreak = SimulateBreaks(BreakComp, Skill->SkillElement);

        // Stagger prediction: would depleting ShieldLayersWouldBreak layers empty
        // the stack and trigger Stagger on the primary target?
        if (BreakComp && Result.ShieldLayersWouldBreak > 0 && !BreakComp->IsStaggered())
        {
            const int32 LayersAfterBreak =
                BreakComp->GetLayerCount() - Result.ShieldLayersWouldBreak;
            Result.bWouldStagger = (LayersAfterBreak <= 0);
        }
    }

    // ── Heal preview ─────────────────────────────────────────────────────────

    if (Skill->bIsHealingSkill)
    {
        // Heal estimate: healer MAG × PowerMultiplier.
        // This matches the formula used in VSkillEffectHeal, giving a close approximation.
        // Difficulty does not reduce player-initiated healing, so no multiplier needed here.
        Result.ProjectedHealAmount = Attacker->BaseStats.MAG * Skill->PowerMultiplier;
    }

    Result.bIsValid = true;
    return Result;
}


// =============================================================================
// SimulateBreaks
// =============================================================================

int32 UVSkillPreviewSystem::SimulateBreaks(
    const UVBreakSystem* BreakComp,
    EVElementType        SkillElement)
{
    // No component means this character has no shield system attached.
    if (!BreakComp)
    {
        return 0;
    }

    // HasShields() returns false when ShieldLayers is empty.
    // This is the normal state for party members — they have no Null Shields.
    if (!BreakComp->HasShields())
    {
        return 0;
    }

    // IsStaggered() means shields are already depleted — no additional breaks possible
    // until new shields are applied (e.g., boss phase transition resets them).
    if (BreakComp->IsStaggered())
    {
        return 0;
    }

    // ShieldLayers[0] is the outermost layer — the only one a single skill can break.
    const TArray<EVElementType>& Layers = BreakComp->ShieldLayers;
    if (Layers.Num() == 0)
    {
        return 0;
    }

    const EVElementType OutermostLayer = Layers[0];

    // Null element bypasses all element matching and always breaks (per GDD and TryBreakLayer).
    // Any other element must match the outermost layer's required element exactly.
    const bool bWouldBreak = (SkillElement == EVElementType::Null)
                          || (SkillElement == OutermostLayer);

    return bWouldBreak ? 1 : 0;
}
