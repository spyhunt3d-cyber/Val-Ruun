#include "VInCombatSkillMenuWidget.h"

#include "VGameConstants.h"
#include "VHUD.h"
#include "Characters/VBaseCharacter.h"
#include "Classes/VSkillNode.h"
#include "Combat/VBreakSystem.h"
#include "UI/VValdruunGameInstance.h"
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVInCombatSkillMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();
    // Game instance is cached implicitly via GetGameInstance() calls  -  no
    // explicit caching needed here since it never changes during a session.
}


// =============================================================================
// MENU SETUP
// =============================================================================

void UVInCombatSkillMenuWidget::OpenSkillMenu(
    AVBaseCharacter* ActiveCharacter, AVBaseCharacter* CurrentTarget)
{
    if (!ActiveCharacter)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VInCombatSkillMenuWidget::OpenSkillMenu  -  null ActiveCharacter. "
                    "Skill menu will not function."));
        return;
    }

    CachedActiveCharacter = ActiveCharacter;
    CachedTarget          = CurrentTarget;   // Null is fine  -  estimates skip damage section.
    bMenuOpen             = true;

    // Clear any stale hover state from a previous menu session.
    CurrentHoveredSkill = nullptr;
    LastPreviewData     = FVSkillPreviewData{};

    OnSkillMenuOpened(ActiveCharacter, IsPreviewEnabled());
}

void UVInCombatSkillMenuWidget::CloseSkillMenu()
{
    if (!bMenuOpen)
    {
        return;
    }

    bMenuOpen           = false;
    CurrentHoveredSkill = nullptr;

    // Hide preview panel (no animation  -  instant per design rules).
    OnSkillPreviewReady(/*bVisible*/ false, FVSkillPreviewData{});
    OnSkillMenuClosed();
}

void UVInCombatSkillMenuWidget::SetCurrentTarget(AVBaseCharacter* NewTarget)
{
    CachedTarget = NewTarget;

    // If a skill is being hovered, rebuild the preview for the new target
    // immediately so damage numbers update without requiring re-hover.
    if (bMenuOpen && IsPreviewEnabled() && CurrentHoveredSkill.IsValid())
    {
        BuildPreviewForSkill(CurrentHoveredSkill.Get());
        OnSkillPreviewReady(/*bVisible*/ true, LastPreviewData);
    }
}


// =============================================================================
// HOVER / SELECTION
// =============================================================================

void UVInCombatSkillMenuWidget::NotifySkillHovered(UVSkillNode* HoveredSkillNode)
{
    if (!bMenuOpen)
    {
        return;
    }

    if (!HoveredSkillNode)
    {
        // Null = no skill highlighted  -  hide the preview.
        NotifySkillHoverCleared();
        return;
    }

    CurrentHoveredSkill = HoveredSkillNode;

    if (!IsPreviewEnabled())
    {
        // Preview disabled in settings  -  never show it.
        return;
    }

    // Build preview data immediately (no delay per design rules).
    BuildPreviewForSkill(HoveredSkillNode);
    OnSkillPreviewReady(/*bVisible*/ true, LastPreviewData);
}

void UVInCombatSkillMenuWidget::NotifySkillConfirmed(UVSkillNode* ConfirmedSkillNode)
{
    if (!bMenuOpen)
    {
        return;
    }

    CurrentHoveredSkill = nullptr;

    // Hide preview instantly on confirm  -  no animation, no delay.
    OnSkillPreviewReady(/*bVisible*/ false, FVSkillPreviewData{});
    OnSkillConfirmed(ConfirmedSkillNode);
}

void UVInCombatSkillMenuWidget::NotifySkillHoverCleared()
{
    CurrentHoveredSkill = nullptr;
    OnSkillPreviewReady(/*bVisible*/ false, FVSkillPreviewData{});
}


// =============================================================================
// PREVIEW PANEL QUERY
// =============================================================================

bool UVInCombatSkillMenuWidget::IsPreviewEnabled() const
{
    UVValdruunGameInstance* GI =
        Cast<UVValdruunGameInstance>(GetGameInstance());

    if (!GI)
    {
        return true;    // Default to enabled if game instance is unavailable.
    }

    return GI->GetCurrentSettings().bShowSkillOutcomePreview;
}


// =============================================================================
// PREVIEW BUILDING
// =============================================================================

void UVInCombatSkillMenuWidget::BuildPreviewForSkill(UVSkillNode* SkillNode)
{
    if (!SkillNode)
    {
        LastPreviewData = FVSkillPreviewData{};
        return;
    }

    // Reset to a clean state before populating.
    LastPreviewData             = FVSkillPreviewData{};
    LastPreviewData.SkillNode   = SkillNode;

    // Common fields valid for all skill types.
    // MPCost is the in-combat MP spent per use; SPCost is the skill-point unlock cost.
    LastPreviewData.MPCost              = FMath::RoundToInt(SkillNode->MPCost);
    LastPreviewData.bCostsAllMP         = SkillNode->IsAllMPSkill();
    LastPreviewData.bIsForbiddenTechnique = SkillNode->IsAllMPSkill();
    LastPreviewData.TargetScopeText = BuildTargetScopeText(SkillNode);

    // Snapshot current MP for the "Costs all MP: X" Forbidden Technique warning.
    if (CachedActiveCharacter.IsValid())
    {
        LastPreviewData.CurrentMP =
            FMath::RoundToInt(CachedActiveCharacter->BaseStats.CurrentMP);
    }

    // Route to the appropriate per-skill-type fill function.
    if (SkillNode->bIsDamageSkill)
    {
        LastPreviewData.bIsDamageSkill = true;
        FillDamagePreview(SkillNode, LastPreviewData);
    }
    else if (SkillNode->bIsHealingSkill)
    {
        LastPreviewData.bIsHealingSkill = true;
        FillHealPreview(SkillNode, LastPreviewData);
    }
    else if (SkillNode->bIsBuffSkill)
    {
        LastPreviewData.bIsBuffSkill = true;
        FillBuffPreview(SkillNode, LastPreviewData);
    }
    else if (SkillNode->bIsRepositionSkill)
    {
        LastPreviewData.bIsRepositionSkill = true;
        FillRepositionPreview(SkillNode, LastPreviewData);
    }
    // If none of the above flags are set, the preview shows only common fields
    // (cost, target scope)  -  adequate for support/utility skills.
}

void UVInCombatSkillMenuWidget::FillDamagePreview(
    UVSkillNode* SkillNode, FVSkillPreviewData& OutPreview) const
{
    // ── Damage estimate ──────────────────────────────────────────────────
    // Phase 49 (VDamageCalculator) will provide the authoritative estimate function.
    // Until then, use a simplified ATK/MAG vs DEF/RES calculation as a placeholder
    // so the panel shows meaningful numbers rather than zeros.

    float AttackerStat = 10.0f;  // Baseline fallback.
    float TargetDef    = 5.0f;   // Baseline fallback.

    if (CachedActiveCharacter.IsValid())
    {
        const FVCharacterStats Stats = CachedActiveCharacter->GetStatWithModifiers();
        // Physical skills use ATK; magic/elemental skills use MAG.
        AttackerStat = SkillNode->bIsMagicSkill ? Stats.MAG : Stats.ATK;
    }

    if (CachedTarget.IsValid())
    {
        const FVCharacterStats TargetStats = CachedTarget->GetStatWithModifiers();
        // Physical damage countered by DEF; magic countered by RES.
        TargetDef = SkillNode->bIsMagicSkill ? TargetStats.RES : TargetStats.DEF;
    }

    // Simplified formula: BaseDamage = (AttackerStat - TargetDef/2) * SkillPower
    // ±10% variance applied for the display range.
    // Phase 49 TODO: replace with VDamageCalculator::CalculateDamage().
    const float BaseDamage = FMath::Max(1.0f,
        (AttackerStat - (TargetDef * 0.5f)) * SkillNode->PowerMultiplier);

    constexpr float VarianceFactor = 0.10f;   // ±10% per GDD § 3.2
    OutPreview.EstimatedDamageMin =
        FMath::RoundToInt(BaseDamage * (1.0f - VarianceFactor));
    OutPreview.EstimatedDamageMax =
        FMath::RoundToInt(BaseDamage * (1.0f + VarianceFactor));

    // ── Damage color based on elemental interaction ───────────────────────
    // Phase 49 TODO: read actual weakness/resistance tables from VDamageCalculator.
    // Stub: no weakness or resistance assumed.
    OutPreview.bIsElementWeakness  = false;
    OutPreview.bIsElementResisted  = false;
    OutPreview.DamageEstimateColor = FLinearColor::White;

    // ── Status effect applied by this skill ───────────────────────────────
    OutPreview.AppliedStatusEffect      = SkillNode->AppliedStatusEffect;
    OutPreview.StatusEffectDurationTurns = SkillNode->StatusEffectDuration;

    // ── Null Shield interaction ───────────────────────────────────────────
    FLinearColor ShieldColor = FLinearColor::White;
    OutPreview.ShieldInteractionText =
        BuildShieldInteractionText(SkillNode->SkillElement, ShieldColor);
    OutPreview.ShieldElementColor = ShieldColor;

    // ── AoE target list (Phase 75) ─────────────────────────────────────────────
    // Determine whether this skill hits multiple targets.
    // Self, SingleAlly, AllAllies are not "AoE" for enemy-facing preview purposes.
    const bool bIsAoE = (SkillNode->TargetScope != EVTargetScope::SingleEnemy &&
                         SkillNode->TargetScope != EVTargetScope::Self        &&
                         SkillNode->TargetScope != EVTargetScope::SingleAlly  &&
                         SkillNode->TargetScope != EVTargetScope::AllAllies);

    OutPreview.bIsAoESkill = bIsAoE;

    if (bIsAoE)
    {
        OutPreview.AoETargets.Reset();

        // Populate one FVAOETargetPreview per living cached enemy.
        // Row-specific scope filtering (VanguardRow / MidRow / RearguardRow) is
        // delegated to Blueprint: populate all living enemies here, Blueprint
        // reads EVBattleRow from VBaseCharacter::BattleRow and hides those outside scope.
        for (const TWeakObjectPtr<AVBaseCharacter>& EnemyPtr : CachedEnemies)
        {
            AVBaseCharacter* Enemy = EnemyPtr.Get();
            if (!Enemy || !Enemy->IsAlive())
            {
                continue;
            }

            FVAOETargetPreview TargetPreview;
            TargetPreview.TargetCharacter = Enemy;

            // Reuse the single-target damage estimate by temporarily pointing
            // CachedTarget at this enemy. Save and restore around the recursive call.
            // This is safe: one level deep, and CachedTarget is always restored.
            // TODO: Replace bWouldBreakShield heuristic with VBreakSystem::HasElementShield().
            AVBaseCharacter* SavedTarget = CachedTarget.Get();
            CachedTarget = Enemy;

            FVSkillPreviewData TempPreview;
            FillDamagePreview(SkillNode, TempPreview);

            TargetPreview.EstimatedDamageMin = TempPreview.EstimatedDamageMin;
            TargetPreview.EstimatedDamageMax = TempPreview.EstimatedDamageMax;
            // Heuristic: if ShieldInteractionText doesn't contain "No shield",
            // assume this hit would break a layer. Fragile — see TODO above.
            TargetPreview.bWouldBreakShield =
                !TempPreview.ShieldInteractionText.IsEmpty() &&
                !TempPreview.ShieldInteractionText.ToString().Contains(TEXT("No shield"));
            TargetPreview.ElementColor = TempPreview.ShieldElementColor;

            // Restore the original target before adding the entry.
            CachedTarget = SavedTarget;

            OutPreview.AoETargets.Add(TargetPreview);
        }
    }
}

void UVInCombatSkillMenuWidget::FillHealPreview(
    UVSkillNode* SkillNode, FVSkillPreviewData& OutPreview) const
{
    // Healing estimate uses MAG stat of the healer (Bloodrite Healer, Spiritcaller).
    float HealerMag = 10.0f;
    if (CachedActiveCharacter.IsValid())
    {
        HealerMag = CachedActiveCharacter->GetStatWithModifiers().MAG;
    }

    // Simplified: HealAmount = MAG * HealMultiplier. Phase 49 will refine this.
    constexpr float VarianceFactor = 0.10f;
    const float BaseHeal = FMath::Max(1.0f, HealerMag * SkillNode->PowerMultiplier);

    OutPreview.EstimatedHealMin = FMath::RoundToInt(BaseHeal * (1.0f - VarianceFactor));
    OutPreview.EstimatedHealMax = FMath::RoundToInt(BaseHeal * (1.0f + VarianceFactor));
    OutPreview.bIsReviveSkill   = SkillNode->bIsReviveSkill;
}

void UVInCombatSkillMenuWidget::FillBuffPreview(
    UVSkillNode* SkillNode, FVSkillPreviewData& OutPreview) const
{
    // Buff skills store their stat change as descriptive text on VSkillNode.
    // Phase 49 will refine if buff magnitude becomes stat-based.
    OutPreview.BuffStatChangeText = SkillNode->BuffStatChangeDescription;
    OutPreview.BuffTargetText     = BuildTargetScopeText(SkillNode);
}

void UVInCombatSkillMenuWidget::FillRepositionPreview(
    UVSkillNode* SkillNode, FVSkillPreviewData& OutPreview) const
{
    // Read the attacker's current row and the skill's destination row.
    EVBattleRow FromRow = EVBattleRow::Vanguard;
    if (CachedActiveCharacter.IsValid())
    {
        FromRow = CachedActiveCharacter->BattleRow;
    }

    const EVBattleRow ToRow = SkillNode->RepositionTargetRow;

    OutPreview.RepositionFromRow = FromRow;
    OutPreview.RepositionToRow   = ToRow;

    // Build "Melee damage: X% → Y%" text using VGameConstants multipliers.
    const int32 FromMelee = FMath::RoundToInt(
        GetMeleeMultiplierForRow(FromRow) * 100.0f);
    const int32 ToMelee = FMath::RoundToInt(
        GetMeleeMultiplierForRow(ToRow) * 100.0f);

    OutPreview.MeleeDeltaText = FText::Format(
        NSLOCTEXT("SkillPreview", "MeleeDelta", "Melee damage: {0}% \u2192 {1}%"),
        FText::AsNumber(FromMelee),
        FText::AsNumber(ToMelee));

    // Build "Defense: Standard → +X%" text.
    const float FromDefBonus = GetDefenseBonusForRow(FromRow);
    const float ToDefBonus   = GetDefenseBonusForRow(ToRow);

    if (FMath::IsNearlyZero(FromDefBonus) && FMath::IsNearlyZero(ToDefBonus))
    {
        OutPreview.DefenseDeltaText = NSLOCTEXT(
            "SkillPreview", "DefSame", "Defense: Standard \u2192 Standard");
    }
    else
    {
        OutPreview.DefenseDeltaText = FText::Format(
            NSLOCTEXT("SkillPreview", "DefDelta", "Defense: +{0}% \u2192 +{1}%"),
            FText::AsNumber(FMath::RoundToInt(FromDefBonus * 100.0f)),
            FText::AsNumber(FMath::RoundToInt(ToDefBonus * 100.0f)));
    }
}

FText UVInCombatSkillMenuWidget::BuildTargetScopeText(UVSkillNode* SkillNode) const
{
    if (!SkillNode)
    {
        return FText::GetEmpty();
    }

    // VSkillNode stores an EVTargetScope enum. Map it to human-readable text.
    // Phase 49 will enrich this with the actual EVTargetScope values.
    switch (SkillNode->TargetScope)
    {
        case EVTargetScope::SingleEnemy:
            return NSLOCTEXT("SkillPreview", "TargetSingle", "Target: Single");
        case EVTargetScope::AllEnemies:
            return NSLOCTEXT("SkillPreview", "TargetAll", "Target: All Enemies");
        case EVTargetScope::VanguardRow:
            return NSLOCTEXT("SkillPreview", "TargetVanguard", "Target: Vanguard Row");
        case EVTargetScope::MidRow:
            return NSLOCTEXT("SkillPreview", "TargetMid", "Target: Mid Row");
        case EVTargetScope::RearguardRow:
            return NSLOCTEXT("SkillPreview", "TargetRearguard", "Target: Rearguard Row");
        case EVTargetScope::Self:
            return NSLOCTEXT("SkillPreview", "TargetSelf", "Affects: Self");
        case EVTargetScope::AllAllies:
            return NSLOCTEXT("SkillPreview", "TargetAllies", "Affects: All Allies");
        case EVTargetScope::SingleAlly:
            return NSLOCTEXT("SkillPreview", "TargetAlly", "Affects: Single Ally");
        default:
            return NSLOCTEXT("SkillPreview", "TargetUnknown", "Target: Varies");
    }
}

FText UVInCombatSkillMenuWidget::BuildShieldInteractionText(
    EVElementType SkillElement, FLinearColor& OutColor) const
{
    // Null / True Damage bypasses all shields regardless of element.
    if (SkillElement == EVElementType::Null)
    {
        OutColor = AVHUD::GetElementColor(EVElementType::Null);
        return NSLOCTEXT("SkillPreview", "ShieldBypass", "Bypasses all shields");
    }

    // If no target or target has no break system, we cannot determine shield interaction.
    if (!CachedTarget.IsValid())
    {
        OutColor = FLinearColor::White;
        return NSLOCTEXT("SkillPreview", "ShieldNoTarget", "No shield data (no target)");
    }

    UVBreakSystem* BreakSys =
        CachedTarget->FindComponentByClass<UVBreakSystem>();

    if (!BreakSys || BreakSys->ShieldLayers.Num() == 0)
    {
        OutColor = FLinearColor::White;
        return NSLOCTEXT("SkillPreview", "ShieldNone", "No shields remaining");
    }

    // Check if the skill's element matches any remaining shield layer.
    // ShieldLayers is a TArray<EVElementType>  -  use Contains() for direct lookup.
    if (BreakSys->ShieldLayers.Contains(SkillElement))
    {
        OutColor = AVHUD::GetElementColor(SkillElement);
        return FText::Format(
            NSLOCTEXT("SkillPreview", "ShieldBreak", "Breaks 1 {0} shield"),
            FText::FromString(UEnum::GetDisplayValueAsText(SkillElement).ToString()));
    }

    OutColor = FLinearColor::White;
    return NSLOCTEXT("SkillPreview", "ShieldNoMatch", "No shield interaction");
}


// =============================================================================
// STATIC HELPERS  -  ROW MULTIPLIERS
// =============================================================================

float UVInCombatSkillMenuWidget::GetMeleeMultiplierForRow(EVBattleRow Row)
{
    // All multipliers from VGameConstants  -  no magic numbers.
    switch (Row)
    {
        case EVBattleRow::Vanguard:  return ValdruunConstants::MeleeDamageVanguard;
        case EVBattleRow::Mid:       return ValdruunConstants::MeleeDamageMid;
        case EVBattleRow::Rearguard: return ValdruunConstants::MeleeDamageRearguard;
        default:                     return ValdruunConstants::MeleeDamageVanguard;
    }
}

float UVInCombatSkillMenuWidget::GetDefenseBonusForRow(EVBattleRow Row)
{
    switch (Row)
    {
        case EVBattleRow::Vanguard:  return 0.0f;   // No defense bonus in Vanguard (baseline)
        case EVBattleRow::Mid:       return ValdruunConstants::DefenseBonusMid;
        case EVBattleRow::Rearguard: return ValdruunConstants::DefenseBonusRearguard;
        default:                     return 0.0f;
    }
}

// ── Phase 75 — AoE enemy list ──────────────────────────────────────────────

void UVInCombatSkillMenuWidget::SetCombatEnemies(const TArray<AVBaseCharacter*>& Enemies)
{
    // Rebuild the cached enemy list from the passed array.
    // Only store valid, living pointers — dead enemies are excluded up front
    // so FillDamagePreview's AoE loop doesn't need to double-check IsAlive().
    CachedEnemies.Reset();
    for (AVBaseCharacter* Enemy : Enemies)
    {
        if (Enemy && Enemy->IsAlive())
        {
            CachedEnemies.Add(Enemy);
        }
    }
}
