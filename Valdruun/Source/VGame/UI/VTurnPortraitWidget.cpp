#include "VTurnPortraitWidget.h"

#include "VGameConstants.h"
#include "Characters/VBaseCharacter.h"
#include "AI/VEnemyCharacter.h"
#include "AI/VEnemyData.h"
#include "Combat/VStatusEffectManager.h"
#include "Combat/VBurstSystem.h"


// =============================================================================
// SETUP
// =============================================================================

void UVTurnPortraitWidget::InitializeForCharacter(AVBaseCharacter* Character)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VTurnPortraitWidget::InitializeForCharacter  -  null character passed. "
                    "Portrait will be empty."));
        return;
    }

    // Cache the weak pointer  -  the character can die and become invalid mid-combat.
    CachedCharacter = Character;

    // Determine if this is an enemy so Blueprint can show tier labels and gold borders.
    AVEnemyCharacter* AsEnemy = Cast<AVEnemyCharacter>(Character);
    bIsEnemy = (AsEnemy != nullptr);

    // Read name and portrait based on character type.
    CachedDisplayName = Character->DisplayName;

    if (bIsEnemy && AsEnemy->EnemyDataAsset)
    {
        // Enemy portrait from the data asset (set in editor by designers).
        CachedPortrait = AsEnemy->EnemyDataAsset->PortraitTexture;

        // Build the short tier label: "F", "E", "D", …, "EX".
        const EVEnemyTier Tier = AsEnemy->EnemyDataAsset->Tier;
        CachedTierLabel = GetTierDisplayLabel(Tier);

        // Archon-tier enemies (S, SS, EX) get a gold portrait border per art direction § 4.
        bIsArchonTier = (Tier >= EVEnemyTier::S);
    }
    else
    {
        // Party member  -  portrait is set by Blueprint (reads VCompanionDisplayData or
        // protagonist shadow art based on AVProtagonist::bIsShadow).
        CachedPortrait = nullptr;
        bIsArchonTier  = false;
    }

    // No intent icon until VTurnOrderWidget calls SetIntentIcon().
    CurrentIntentType = EVActionIntentType::Unknown;
    bShowIntent       = false;
    bIsCurrentTurn    = false;

    // Fire the Blueprint event to build the initial visual layout.
    OnPortraitDataReady();
}


// =============================================================================
// LIVE DATA REFRESH
// =============================================================================

void UVTurnPortraitWidget::RefreshLiveData()
{
    if (!CachedCharacter.IsValid())
    {
        // Character was removed from the queue (died)  -  the widget should be
        // hidden or removed by VTurnOrderWidget; nothing to refresh.
        return;
    }

    // HP, status effects, and Burst bar all change during combat.
    // Blueprint reads GetHPPercent(), GetVisibleStatusEffects(), IsBurstReady()
    // after this event fires to update bars, icons, and badges.
    OnPortraitDataReady();
}

void UVTurnPortraitWidget::SetCurrentTurn(bool bCurrent)
{
    // No-op guard prevents redundant animation calls.
    if (bIsCurrentTurn == bCurrent)
    {
        return;
    }

    bIsCurrentTurn = bCurrent;
    OnCurrentTurnChanged(bCurrent);
}


// =============================================================================
// INTENT ICON
// =============================================================================

void UVTurnPortraitWidget::SetIntentIcon(EVActionIntentType IntentType)
{
    // VTurnOrderWidget has already applied all difficulty gating before calling
    // this function. If the difficulty doesn't allow an intent, Unknown is passed.
    const bool bWillShow = (IntentType != EVActionIntentType::Unknown);

    // No-op if nothing changed  -  avoids redundant Blueprint animation triggers.
    if (CurrentIntentType == IntentType && bShowIntent == bWillShow)
    {
        return;
    }

    CurrentIntentType = IntentType;
    bShowIntent       = bWillShow;

    OnIntentIconChanged(bShowIntent, CurrentIntentType);
}

FText UVTurnPortraitWidget::GetIntentTooltipText() const
{
    if (!bShowIntent)
    {
        return FText::GetEmpty();
    }

    return GetIntentDescription(CurrentIntentType);
}


// =============================================================================
// QUERIES
// =============================================================================

float UVTurnPortraitWidget::GetHPPercent() const
{
    if (!CachedCharacter.IsValid())
    {
        return 0.0f;
    }

    // Compute directly from BaseStats — GetHPPercent() only exists on AVEnemyCharacter.
    const float Max = CachedCharacter->BaseStats.MaxHP;
    if (Max <= 0.0f) { return 0.0f; }
    return FMath::Clamp(CachedCharacter->BaseStats.CurrentHP / Max, 0.0f, 1.0f);
}

bool UVTurnPortraitWidget::IsHPDanger() const
{
    // 20% danger threshold matches VHUD documentation and art direction § 4 (#C83A1A).
    constexpr float DangerThreshold = 0.20f;
    return GetHPPercent() <= DangerThreshold;
}

TArray<EVStatusEffect> UVTurnPortraitWidget::GetVisibleStatusEffects() const
{
    TArray<EVStatusEffect> Result;

    if (!CachedCharacter.IsValid())
    {
        return Result;
    }

    UVStatusEffectManager* StatusMgr =
        CachedCharacter->FindComponentByClass<UVStatusEffectManager>();
    if (!StatusMgr)
    {
        return Result;
    }

    // Collect the type of each active effect, capped at the display limit.
    for (const FVStatusEffectInstance& Effect : StatusMgr->ActiveEffects)
    {
        if (Effect.Type == EVStatusEffect::None)
        {
            continue;
        }

        Result.Add(Effect.Type);

        if (Result.Num() >= ValdruunConstants::TurnPortraitMaxStatusIcons)
        {
            break;
        }
    }

    return Result;
}

int32 UVTurnPortraitWidget::GetOverflowStatusCount() const
{
    if (!CachedCharacter.IsValid())
    {
        return 0;
    }

    UVStatusEffectManager* StatusMgr =
        CachedCharacter->FindComponentByClass<UVStatusEffectManager>();
    if (!StatusMgr)
    {
        return 0;
    }

    // Count valid effects beyond the visible cap.
    int32 TotalValid = 0;
    for (const FVStatusEffectInstance& Effect : StatusMgr->ActiveEffects)
    {
        if (Effect.Type != EVStatusEffect::None)
        {
            ++TotalValid;
        }
    }

    return FMath::Max(0, TotalValid - ValdruunConstants::TurnPortraitMaxStatusIcons);
}

bool UVTurnPortraitWidget::IsBurstReady() const
{
    if (!CachedCharacter.IsValid())
    {
        return false;
    }

    UVBurstSystem* BurstSys =
        CachedCharacter->FindComponentByClass<UVBurstSystem>();

    // Burst bar at 100% (BurstBarMax = 100.0)  -  badge appears to warn/celebrate.
    return BurstSys && FMath::IsNearlyEqual(BurstSys->GetBurstBarPercent(), 1.0f);
}


// =============================================================================
// PRIVATE  -  TIER LABEL + INTENT DESCRIPTION
// =============================================================================

FText UVTurnPortraitWidget::GetTierDisplayLabel(EVEnemyTier Tier)
{
    // Short letter badge shown next to enemy name in the turn queue.
    switch (Tier)
    {
        case EVEnemyTier::F:  return FText::FromString(TEXT("F"));
        case EVEnemyTier::E:  return FText::FromString(TEXT("E"));
        case EVEnemyTier::D:  return FText::FromString(TEXT("D"));
        case EVEnemyTier::C:  return FText::FromString(TEXT("C"));
        case EVEnemyTier::B:  return FText::FromString(TEXT("B"));
        case EVEnemyTier::A:  return FText::FromString(TEXT("A"));
        case EVEnemyTier::S:  return FText::FromString(TEXT("S"));
        case EVEnemyTier::SS: return FText::FromString(TEXT("SS"));
        case EVEnemyTier::EX: return FText::FromString(TEXT("EX"));
        default:
            return FText::GetEmpty();
    }
}

FText UVTurnPortraitWidget::GetIntentDescription(EVActionIntentType IntentType)
{
    // Plain-text hover tooltips. Intentionally vague  -  the icon conveys the type,
    // the tooltip adds flavor context without being a tactical cheat sheet.
    switch (IntentType)
    {
        case EVActionIntentType::PhysicalAttack:
            return NSLOCTEXT("Intent", "Physical",  "Preparing a physical strike next turn.");
        case EVActionIntentType::MagicAttack:
            return NSLOCTEXT("Intent", "Magic",     "Charging a spell  -  consider interrupting.");
        case EVActionIntentType::AoEAttack:
            return NSLOCTEXT("Intent", "AoE",       "Winding up an area attack. Reposition or guard.");
        case EVActionIntentType::Buff:
            return NSLOCTEXT("Intent", "Buff",      "Bolstering itself or allies next turn.");
        case EVActionIntentType::Guard:
            return NSLOCTEXT("Intent", "Guard",     "Taking a defensive stance  -  reduced incoming damage.");
        case EVActionIntentType::HighDamage:
            return NSLOCTEXT("Intent", "Heavy",     "Preparing a heavy strike next turn. Brace or guard.");
        case EVActionIntentType::NullAttack:
            return NSLOCTEXT("Intent", "Null",      "Channeling a Null pulse  -  bypasses elemental resistance.");
        case EVActionIntentType::Summon:
            return NSLOCTEXT("Intent", "Summon",    "Calling in reinforcements next turn.");
        case EVActionIntentType::PhaseTransition:
            return NSLOCTEXT("Intent", "Phase",     "Phase transition imminent. Heal and reposition now.");
        default:
            return FText::GetEmpty();
    }
}
