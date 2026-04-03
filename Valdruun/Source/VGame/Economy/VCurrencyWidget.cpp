#include "VCurrencyWidget.h"

// Currency manager  -  source of gold and marks data and change delegates.
#include "Economy/VCurrencyManager.h"

// Guild post  -  used to check Unveiled Rank for ShouldShowUnveiledMarks().
#include "Quests/VGuildPost.h"

// UE5 helpers.
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCurrencyWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache VCurrencyManager  -  all currency data flows through here.
    UGameInstance* GI = GetGameInstance();
    CachedCurrencyMgr = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr;

    if (!CachedCurrencyMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyWidget::NativeConstruct  -  VCurrencyManager not found. "
                 "Currency display will show zero and will not update."));
        return;
    }

    // Bind to currency change delegates so the widget stays current without polling.
    CachedCurrencyMgr->OnGoldChanged.AddDynamic(
        this, &UVCurrencyWidget::HandleGoldChanged);

    CachedCurrencyMgr->OnUnveiledMarksChanged.AddDynamic(
        this, &UVCurrencyWidget::HandleUnveiledMarksChanged);

    // Fire initial display refresh immediately  -  widget shows current values
    // at open rather than waiting for the first transaction.
    const int32 CurrentGold  = CachedCurrencyMgr->GetGold();
    const int32 CurrentMarks = CachedCurrencyMgr->GetUnveiledMarks();

    // Delta 0 signals this is an initial refresh, not an actual transaction.
    // Blueprint can use this to skip the pulse animation on construction.
    OnGoldDisplayUpdated(CurrentGold, 0);
    OnUnveiledMarksDisplayUpdated(CurrentMarks, 0);
}

void UVCurrencyWidget::NativeDestruct()
{
    // Unbind delegates before destruction  -  prevents stale callbacks if the
    // widget is removed while a currency transaction is in progress.
    if (CachedCurrencyMgr)
    {
        CachedCurrencyMgr->OnGoldChanged.RemoveDynamic(
            this, &UVCurrencyWidget::HandleGoldChanged);

        CachedCurrencyMgr->OnUnveiledMarksChanged.RemoveDynamic(
            this, &UVCurrencyWidget::HandleUnveiledMarksChanged);
    }

    Super::NativeDestruct();
}


// =============================================================================
// VISIBILITY CONTROL
// =============================================================================

void UVCurrencyWidget::SetCurrencyVisible(bool bVisible)
{
    // No-op if the state hasn't changed  -  prevents redundant animation triggers.
    if (bVisible == bIsVisible)
    {
        return;
    }

    bIsVisible = bVisible;

    // Collapsed = takes no layout space, Hidden = takes space but invisible.
    // Collapsed is correct here  -  during combat the HUD doesn't need the gap.
    SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

    // Notify Blueprint so it can play slide-in / slide-out animations.
    OnCurrencyVisibilityChanged(bVisible);
}


// =============================================================================
// DISPLAY QUERIES
// =============================================================================

FText UVCurrencyWidget::GetGoldDisplayText() const
{
    if (!CachedCurrencyMgr)
    {
        return FText::AsNumber(0);
    }

    // FText::AsNumber respects the current culture's grouping settings
    // (commas for English, periods for most European locales), giving
    // "1,240" automatically without manual formatting.
    return FText::AsNumber(CachedCurrencyMgr->GetGold());
}

FText UVCurrencyWidget::GetUnveiledMarksDisplayText() const
{
    if (!CachedCurrencyMgr)
    {
        return FText::AsNumber(0);
    }

    return FText::AsNumber(CachedCurrencyMgr->GetUnveiledMarks());
}

bool UVCurrencyWidget::ShouldShowUnveiledMarks() const
{
    // Always show if the player already has marks  -  they know what it is.
    if (CachedCurrencyMgr && CachedCurrencyMgr->GetUnveiledMarks() > 0)
    {
        return true;
    }

    // Show if the player has reached Iron rank (Rank ≥ 1) in the guild.
    // Iron members have done at least one commission and understand Marks.
    UGameInstance* GI = GetGameInstance();
    UVGuildPost* GuildPost = GI ? GI->GetSubsystem<UVGuildPost>() : nullptr;
    if (GuildPost && GuildPost->GetUnveiledRank() >= 1)
    {
        return true;
    }

    // Player is an Outsider with zero marks  -  hide the section so they
    // aren't confused by an unfamiliar currency they haven't encountered.
    return false;
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVCurrencyWidget::HandleGoldChanged(int32 NewAmount, int32 Delta)
{
    // Relay to Blueprint  -  Delta sign tells it whether to pulse gold (positive)
    // or flash red (negative, i.e. a purchase was made).
    OnGoldDisplayUpdated(NewAmount, Delta);
}

void UVCurrencyWidget::HandleUnveiledMarksChanged(int32 NewAmount, int32 Delta)
{
    // Relay to Blueprint for the teal shimmer animation.
    OnUnveiledMarksDisplayUpdated(NewAmount, Delta);
}
