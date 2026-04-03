#include "UI/VFastTravelDestinationWidget.h"
#include "UI/VFastTravelWidget.h"


// =============================================================================
// SETUP
// =============================================================================

void UVFastTravelDestinationWidget::SetEntry(const FVFastTravelEntry& InEntry,
                                              UVFastTravelWidget* InParentWidget)
{
    if (!InParentWidget)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVFastTravelDestinationWidget::SetEntry  -  InParentWidget is null. "
                 "Row '%s' will not be able to notify the parent on selection."),
            *InEntry.ZoneID.ToString());
        // Still cache the entry so Blueprint can render the row even if disabled.
    }

    CachedEntry             = InEntry;
    ParentFastTravelWidget  = InParentWidget;

    // Fire the Blueprint hook so the row immediately populates its visual fields.
    // SetEntry() is called synchronously during PopulateDestinationList(), so the
    // widget is already attached to the scroll box before OnEntryReady fires.
    OnEntryReady();
}


// =============================================================================
// INTERACTION
// =============================================================================

void UVFastTravelDestinationWidget::NotifySelected()
{
    // Guard: current location rows should not be selectable.
    if (CachedEntry.bIsCurrentLocation)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVFastTravelDestinationWidget::NotifySelected  -  "
                 "Ignored — '%s' is the player's current location."),
            *CachedEntry.ZoneID.ToString());
        return;
    }

    // Guard: unavailable rows should not be selectable (the Blueprint button
    // should already be disabled, but defend against mis-wired BP calls).
    if (CachedEntry.bIsUnavailable)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVFastTravelDestinationWidget::NotifySelected  -  "
                 "Ignored — '%s' is marked unavailable. Reason: %s"),
            *CachedEntry.ZoneID.ToString(),
            *CachedEntry.UnavailableReason.ToString());
        return;
    }

    if (!ParentFastTravelWidget.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVFastTravelDestinationWidget::NotifySelected  -  "
                 "ParentFastTravelWidget is null. Cannot broadcast selection for '%s'."),
            *CachedEntry.ZoneID.ToString());
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVFastTravelDestinationWidget: Destination selected — '%s'."),
        *CachedEntry.ZoneID.ToString());

    // Delegate to the parent so it broadcasts OnDestinationSelected and opens
    // the confirmation panel. The parent owns the full travel flow from here.
    ParentFastTravelWidget->OnDestinationSelected.Broadcast(CachedEntry);
}
