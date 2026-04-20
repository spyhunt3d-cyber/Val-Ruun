#include "VEnemyHPBarWidget.h"

// Full header required to read BaseStats (HP) and BreakSystem (shield count).
#include "AI/VEnemyCharacter.h"

// BreakSystem is needed to read ShieldLayers.Num() for TotalShieldLayers at init.
#include "Combat/VBreakSystem.h"


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVEnemyHPBarWidget::InitFromEnemy(AVEnemyCharacter* Enemy)
{
    // Null guard — caller (AVEnemyCharacter::BeginPlay) logs the error if the
    // WidgetComponent failed to create the widget. Don't double-log here.
    if (!Enemy)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVEnemyHPBarWidget::InitFromEnemy — called with null Enemy. "
                 "HP bar will display empty. Fix: ensure HPBarWidgetClass is set on the enemy Blueprint."));
        return;
    }

    // Store a weak reference — the enemy actor may be destroyed (Die() fires)
    // before this widget is garbage collected by UMG.
    OwnerEnemy = Enemy;

    // Cache the display name so Blueprint can show it in EnemyNameLabel.
    EnemyDisplayName = Enemy->DisplayName;

    // Count shield layers so Blueprint knows how many icon slots to render.
    // BreakSystem is created in AVBaseCharacter's constructor and is never null,
    // but guard anyway in case of an incorrectly subclassed enemy.
    if (Enemy->BreakSystem)
    {
        TotalShieldLayers = Enemy->BreakSystem->ShieldLayers.Num();
    }
    else
    {
        TotalShieldLayers = 0;
    }

    // Fire initial draw calls. Blueprint should SNAP these (no lerp animation)
    // because InitFromEnemy is called before the widget is visible.
    // Full HP on first draw — enemy always spawns at full health.
    OnHPUpdated(Enemy->GetCurrentHP(), Enemy->GetMaxHP(), Enemy->GetHPPercent());
    OnShieldLayersChanged(TotalShieldLayers, TotalShieldLayers);
}


// =============================================================================
// RUNTIME UPDATE CALLS
// =============================================================================

void UVEnemyHPBarWidget::UpdateHP(float NewCurrentHP, float NewMaxHP)
{
    // Guard against degenerate data (zero MaxHP would cause division by zero).
    if (NewMaxHP <= 0.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVEnemyHPBarWidget::UpdateHP — MaxHP is 0 or negative. HP bar update skipped."));
        return;
    }

    // Compute the normalized [0, 1] percent for ProgressBar.Percent.
    // Clamp so we never show > 100% from heals or < 0% from overkill.
    const float NormalizedPercent = FMath::Clamp(NewCurrentHP / NewMaxHP, 0.0f, 1.0f);

    // Notify Blueprint — Blueprint animates the bar fill.
    OnHPUpdated(NewCurrentHP, NewMaxHP, NormalizedPercent);
}

void UVEnemyHPBarWidget::NotifyShieldLayerBroken(int32 RemainingLayers)
{
    // Fire OnShieldLayersChanged so Blueprint greys out or removes one icon.
    // TotalShieldLayers was set in InitFromEnemy — it doesn't change mid-combat.
    OnShieldLayersChanged(RemainingLayers, TotalShieldLayers);
}

void UVEnemyHPBarWidget::SetStaggered(bool bIsStaggered)
{
    // Cache for Blueprint reads (e.g. to gate a "STAGGER!" text label).
    bIsCurrentlyStaggered = bIsStaggered;

    // Notify Blueprint — Blueprint plays/stops the orange stagger pulse overlay.
    OnStaggerStateChanged(bIsStaggered);
}

void UVEnemyHPBarWidget::SetTargetHighlight(bool bIsTargeted)
{
    // Cache for Blueprint reads (e.g. to keep enemy name label visible while targeted).
    bIsCurrentlyTargeted = bIsTargeted;

    // Notify Blueprint — Blueprint shows/hides the target ring border.
    OnTargetHighlightChanged(bIsTargeted);
}
