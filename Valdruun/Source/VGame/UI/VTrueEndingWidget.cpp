#include "UI/VTrueEndingWidget.h"
#include "Story/VTrueEndingTracker.h"
#include "VGameConstants.h"
#include "Engine/GameInstance.h"


// =============================================================================
// UUSERWIDGET LIFECYCLE
// =============================================================================

void UVTrueEndingWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the tracker subsystem for condition queries
    if (UGameInstance* GI = GetGameInstance())
    {
        CachedTracker = GI->GetSubsystem<UVTrueEndingTracker>();
    }

    if (UVTrueEndingTracker* Tracker = CachedTracker.Get())
    {
        // Bind to real-time condition updates while the widget is visible
        Tracker->OnConditionsChanged.AddDynamic(
            this, &UVTrueEndingWidget::HandleConditionsChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("UVTrueEndingWidget::NativeConstruct - "
            "VTrueEndingTracker not found. Checklist will show all incomplete."));
    }

    // Populate the checklist with current state immediately on open
    RefreshChecklist();
}

void UVTrueEndingWidget::NativeDestruct()
{
    // Remove the binding before the widget is destroyed to prevent stale callbacks
    if (UVTrueEndingTracker* Tracker = CachedTracker.Get())
    {
        Tracker->OnConditionsChanged.RemoveDynamic(
            this, &UVTrueEndingWidget::HandleConditionsChanged);
    }

    Super::NativeDestruct();
}


// =============================================================================
// CHECKLIST REFRESH
// =============================================================================

void UVTrueEndingWidget::RefreshChecklist()
{
    // Default to all incomplete if the tracker is unavailable
    UVTrueEndingTracker* Tracker = CachedTracker.Get();

    // Row 1 — "A soldier's name remembered"
    //   Complete when Kael's Ember has been obtained (Path A or Path C)
    const bool bEmber    = Tracker ? Tracker->IsKaelsEmberObtained() : false;

    // Row 2 — "Bonds forged across the journey"
    //   Complete when at least 2 companions are at Bond approval tier (86+)
    //   The exact count is not shown — just complete / not complete
    const int32 BondCount = Tracker ? Tracker->GetBondCompanionCount() : 0;
    const bool bBonds     = (BondCount >= ValdruunConstants::TrueEndingBondCompanionCount);

    // Row 3 — "Truth shared without walls"
    //   Complete when the dossier was delivered to the full coalition (not a single kingdom)
    const bool bDossier  = Tracker ? Tracker->IsDossierDeliveredToCoalition() : false;

    // Row 4 — "The path made clear"
    //   Complete when Path C was chosen AND the narrative trigger has fired
    //   This is the master switch — deliberately the last and hardest to identify
    const bool bPathClear = Tracker ? Tracker->IsTrueEndingEligibleFlag() : false;

    // Push the states to the Blueprint-defined row visuals
    UpdateRowEmber(bEmber);
    UpdateRowBonds(bBonds);
    UpdateRowDossier(bDossier);
    UpdateRowPathClear(bPathClear);
}


// =============================================================================
// DELEGATE HANDLER
// =============================================================================

void UVTrueEndingWidget::HandleConditionsChanged()
{
    // A condition changed state — rebuild the checklist display.
    // RefreshChecklist() reads all four conditions fresh from the tracker.
    RefreshChecklist();
}
