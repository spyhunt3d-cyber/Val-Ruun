#include "VBossHPBarWidget.h"

// Full header required to read BaseStats, BreakSystem, and DisplayName.
// AVBossCharacter extends AVEnemyCharacter which extends AVBaseCharacter —
// including VBossCharacter.h brings in GetCurrentHP, GetMaxHP, GetHPPercent,
// GetCurrentShieldLayerCount, and BreakSystem via the inheritance chain.
#include "AI/VBossCharacter.h"

// BreakSystem needed to read initial ShieldLayers.Num() in InitFromBoss.
#include "Combat/VBreakSystem.h"


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVBossHPBarWidget::InitFromBoss(AVBossCharacter* Boss)
{
    // Guard — VHUD Blueprint should only call this on confirmed boss encounters.
    if (!Boss)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBossHPBarWidget::InitFromBoss — called with null Boss. "
                 "Bar will display empty. Fix: only call InitFromBoss when "
                 "VBattleManager::GetBattleBossCharacter() returns a valid actor."));
        return;
    }

    // Cache a weak reference — boss actor will be destroyed when combat ends.
    OwnerBoss = Boss;

    // Cache display name for BossNameLabel.
    BossDisplayName = Boss->DisplayName;

    // Count initial shield layers.
    // BreakSystem is always non-null (created in AVBaseCharacter constructor).
    if (Boss->BreakSystem)
    {
        TotalShieldLayers = Boss->BreakSystem->ShieldLayers.Num();
    }
    else
    {
        TotalShieldLayers = 0;
    }

    // TotalPhases is set separately via SetTotalPhases() after this call —
    // Blueprint reads it from the boss DataAsset in the editor.
    // Start at phase index 0 (Phase 1).
    CurrentPhaseIndex = 0;

    // Fire all initial BIEs. Blueprint plays the intro animation from OnBossBarShown.
    // The HP/shield/phase calls below should SNAP (no animation) — played underneath
    // the intro slide-up so the initial state is already correct when visible.
    OnBossBarShown(BossDisplayName);
    OnBossHPUpdated(Boss->GetCurrentHP(), Boss->GetMaxHP(), Boss->GetHPPercent());
    OnBossShieldsChanged(TotalShieldLayers, TotalShieldLayers);
    OnBossPhaseChanged(0, TotalPhases);
}

void UVBossHPBarWidget::SetTotalPhases(int32 InTotalPhases)
{
    // Clamp to at least 1 — every boss has at least Phase 1.
    TotalPhases = FMath::Max(1, InTotalPhases);

    // Redraw phase dots now that we have the correct count.
    OnBossPhaseChanged(CurrentPhaseIndex, TotalPhases);
}


// =============================================================================
// RUNTIME UPDATE CALLS
// =============================================================================

void UVBossHPBarWidget::UpdateBossHP(float NewCurrentHP, float NewMaxHP)
{
    if (NewMaxHP <= 0.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBossHPBarWidget::UpdateBossHP — MaxHP is 0 or negative. HP update skipped."));
        return;
    }

    const float NormalizedPercent = FMath::Clamp(NewCurrentHP / NewMaxHP, 0.0f, 1.0f);

    // Notify Blueprint — recommended: lerp ~0.4 s with slight overshoot for drama.
    OnBossHPUpdated(NewCurrentHP, NewMaxHP, NormalizedPercent);
}

void UVBossHPBarWidget::NotifyPhaseTransition(int32 NewPhaseIndex)
{
    // Advance the phase index. Clamp so Blueprint never receives out-of-range values.
    CurrentPhaseIndex = FMath::Clamp(NewPhaseIndex, 0, FMath::Max(0, TotalPhases - 1));

    // Notify Blueprint — Blueprint fills the new current dot, leaves future dots hollow.
    OnBossPhaseChanged(CurrentPhaseIndex, TotalPhases);
}

void UVBossHPBarWidget::NotifyShieldLayerBroken(int32 RemainingLayers)
{
    // TotalShieldLayers was cached in InitFromBoss — does not change mid-combat.
    OnBossShieldsChanged(RemainingLayers, TotalShieldLayers);
}

void UVBossHPBarWidget::SetBossStaggered(bool bIsStaggered)
{
    bIsBossStaggered = bIsStaggered;

    // Notify Blueprint — plays the stagger pulse overlay.
    // Boss stagger is more impactful — Blueprint should also briefly shake BossNameLabel.
    OnBossStaggerStateChanged(bIsStaggered);
}
