#include "UI/VSkillPreviewWidget.h"

// Full includes in the .cpp — header only forward-declares these types.
#include "Classes/VSkillNode.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VSkillPreviewSystem.h"
#include "Combat/VBattleManager.h"
#include "Engine/GameInstance.h"


// =============================================================================
// UUserWidget lifecycle
// =============================================================================

void UVSkillPreviewWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache VBattleManager for turn queries.
    // GetActiveCombatant() and GetBattleState() are called on every ShowPreviewForSkill.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedBattleManager = GI->GetSubsystem<UVBattleManager>();
        if (!CachedBattleManager.IsValid())
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("VSkillPreviewWidget: VBattleManager subsystem not found during NativeConstruct."));
        }
    }
}

void UVSkillPreviewWidget::NativeDestruct()
{
    // Clear the panel cleanly if the widget is destroyed mid-combat.
    HidePreview();

    CachedBattleManager.Reset();

    Super::NativeDestruct();
}


// =============================================================================
// ShowPreviewForSkill
// =============================================================================

void UVSkillPreviewWidget::ShowPreviewForSkill(
    UVSkillNode*                    Skill,
    const TArray<AVBaseCharacter*>& Targets)
{
    // Null skill is a hide request.
    if (!Skill)
    {
        HidePreview();
        return;
    }

    // VBattleManager provides the currently acting character as the attacker.
    // The preview only runs during AwaitingInput — if the battle state is wrong,
    // skip the calculation rather than show stale data.
    if (!CachedBattleManager.IsValid())
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VSkillPreviewWidget: ShowPreviewForSkill called but CachedBattleManager is invalid."));
        return;
    }

    UVBattleManager* BattleManager = CachedBattleManager.Get();
    if (BattleManager->GetBattleState() != EVBattleState::AwaitingInput)
    {
        // Wrong state — don't show stale preview data.
        return;
    }

    AVBaseCharacter* Attacker = BattleManager->GetActiveCombatant();
    if (!Attacker)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VSkillPreviewWidget: ShowPreviewForSkill — GetActiveCombatant returned null."));
        return;
    }

    // Run the preview calculation (read-only — no game state modified).
    LastResult = UVSkillPreviewSystem::CalculateSkillPreview(this, Skill, Attacker, Targets);

    if (!LastResult.bIsValid)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VSkillPreviewWidget: CalculateSkillPreview returned an invalid result for skill '%s'."),
               *Skill->NodeName.ToString());
        return;
    }

    // Store state.
    CurrentSkill    = Skill;
    bPreviewVisible = true;

    // Store targets as weak pointers for RefreshTargets.
    CachedTargets.Reset();
    for (AVBaseCharacter* Target : Targets)
    {
        if (Target)
        {
            CachedTargets.Add(Target);
        }
    }

    // Notify Blueprint to populate labels and animate the panel in.
    OnPreviewRefreshed(LastResult);
}


// =============================================================================
// HidePreview
// =============================================================================

void UVSkillPreviewWidget::HidePreview()
{
    if (!bPreviewVisible)
    {
        return;   // Already hidden — nothing to do.
    }

    bPreviewVisible = false;
    CurrentSkill    = nullptr;
    LastResult      = FVSkillPreviewResult();   // Reset to defaults.
    CachedTargets.Reset();

    // Notify Blueprint to animate the panel out.
    OnPreviewHidden();
}


// =============================================================================
// RefreshTargets
// =============================================================================

void UVSkillPreviewWidget::RefreshTargets(const TArray<AVBaseCharacter*>& NewTargets)
{
    // No-op if no skill is being previewed.
    if (!bPreviewVisible || !CurrentSkill)
    {
        return;
    }

    // Re-run the preview with the same skill but updated targets.
    ShowPreviewForSkill(CurrentSkill, NewTargets);
}


// =============================================================================
// GetDamageRangeText
// =============================================================================

FText UVSkillPreviewWidget::GetDamageRangeText() const
{
    // Return empty text for non-damage skills — Blueprint hides the damage row.
    if (!LastResult.bIsDamageSkill)
    {
        return FText::GetEmpty();
    }

    const int32 MinDamage = FMath::FloorToInt(LastResult.ProjectedDamageMin);
    const int32 MaxDamage = FMath::FloorToInt(LastResult.ProjectedDamageMax);

    // Format: "XX – YY"
    // When min == max (no crit scenario possible), show a single value.
    if (MinDamage == MaxDamage)
    {
        return FText::AsNumber(MinDamage);
    }

    return FText::FromString(
        FString::Printf(TEXT("%d \u2013 %d"), MinDamage, MaxDamage)   // U+2013 = en-dash
    );
}


// =============================================================================
// GetElementEffectivenessText
// =============================================================================

FText UVSkillPreviewWidget::GetElementEffectivenessText() const
{
    if (!LastResult.bIsDamageSkill)
    {
        return FText::GetEmpty();
    }

    if (LastResult.bIsWeakness)
    {
        return FText::FromString(TEXT("WEAK!"));
    }

    if (LastResult.bIsResisted)
    {
        return FText::FromString(TEXT("RESIST"));
    }

    // Neutral — return empty so Blueprint can hide the effectiveness row.
    return FText::GetEmpty();
}


// =============================================================================
// GetBreakSummaryText
// =============================================================================

FText UVSkillPreviewWidget::GetBreakSummaryText() const
{
    if (LastResult.ShieldLayersWouldBreak <= 0)
    {
        // No shields would break — Blueprint hides the row.
        return FText::GetEmpty();
    }

    FString Summary = FString::Printf(
        TEXT("Breaks %d Shield%s"),
        LastResult.ShieldLayersWouldBreak,
        (LastResult.ShieldLayersWouldBreak == 1) ? TEXT("") : TEXT("s")
    );

    if (LastResult.bWouldStagger)
    {
        Summary += TEXT(" \u2014 STAGGER");   // U+2014 = em-dash
    }

    return FText::FromString(Summary);
}
