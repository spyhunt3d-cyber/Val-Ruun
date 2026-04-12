#include "Companions/VCompanionRecommendationWidget.h"
#include "Companions/VTacticalAdvisorSystem.h"

// ─────────────────────────────────────────────────────────────────────────────
// ShowRecommendationsForZone
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionRecommendationWidget::ShowRecommendationsForZone(FName ZoneID)
{
    if (ZoneID == NAME_None)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCompanionRecommendationWidget::ShowRecommendationsForZone — ZoneID is None."));
        return;
    }

    ActiveZoneID    = ZoneID;
    bIsPanelShowing = true;

    // Fetch advisory data.
    UVTacticalAdvisorSystem* Advisor = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVTacticalAdvisorSystem>()
        : nullptr;

    if (!Advisor)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCompanionRecommendationWidget::ShowRecommendationsForZone — VTacticalAdvisorSystem not found."));
        // Fire with empty data — Blueprint shows "Party looks good!" fallback.
        OnRecommendationsReady(TArray<FVCompanionRecommendation>(), EVPartyMatchState::WellSuited, FText::GetEmpty());
        return;
    }

    TArray<FVCompanionRecommendation> Recs  = Advisor->GetRecommendedCompanions(ZoneID);
    EVPartyMatchState                 State = Advisor->GetPartyMatchState(ZoneID);
    FText                             Label = Advisor->GetPartyMatchText(ZoneID);

    OnRecommendationsReady(Recs, State, Label);
}

// ─────────────────────────────────────────────────────────────────────────────
// NotifyDismissed
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionRecommendationWidget::NotifyDismissed()
{
    // Guard — prevent double-fire if the player clicks dismiss rapidly.
    if (!bIsPanelShowing)
    {
        return;
    }

    bIsPanelShowing = false;
    ActiveZoneID    = NAME_None;

    OnDismissed();
}
