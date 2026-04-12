#include "VWorldMapWidget.h"
#include "World/VWaystoneSubsystem.h"
#include "Companions/VTacticalAdvisorSystem.h"   // Phase 72 — zone intelligence
#include "Kismet/GameplayStatics.h"


// =============================================================================
// UUserWidget OVERRIDES
// =============================================================================

void UVWorldMapWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Get the Waystone subsystem from the GameInstance.
    // The GameInstance lives for the entire session, so this subsystem is always valid.
    UGameInstance* GameInstance = GetGameInstance();
    if (!GameInstance)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVWorldMapWidget::NativeConstruct  -  Could not get GameInstance. "
                 "World map will not function."));
        return;
    }

    UVWaystoneSubsystem* Subsystem = GameInstance->GetSubsystem<UVWaystoneSubsystem>();
    if (!Subsystem)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVWorldMapWidget::NativeConstruct  -  Could not get UVWaystoneSubsystem. "
                 "World map will not function."));
        return;
    }

    WaystoneSubsystem = Subsystem;

    // Bind all delegates so the map stays current during its lifetime.
    Subsystem->OnBeaconUnlocked.AddDynamic(this, &UVWorldMapWidget::HandleBeaconUnlocked);
    Subsystem->OnFastTravelCompleted.AddDynamic(this, &UVWorldMapWidget::HandleFastTravelCompleted);
    Subsystem->OnWaystoneChargesChanged.AddDynamic(this, &UVWorldMapWidget::HandleChargesChanged);

    // Sync cached charge values for the initial charge display.
    CachedCurrentCharges = Subsystem->GetCurrentCharges();
    CachedMaxCharges     = Subsystem->GetMaxCharges();

    // Phase 72 — cache the tactical advisor subsystem.
    TacticalAdvisor = GameInstance->GetSubsystem<UVTacticalAdvisorSystem>();
    if (!TacticalAdvisor.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("UVWorldMapWidget::NativeConstruct — VTacticalAdvisorSystem not found. Zone intelligence features disabled."));
    }

    // Build the initial beacon pin layout.
    PopulateBeaconPins();

    // Show or hide the locked overlay based on current fast travel state.
    OnFastTravelLockChanged(Subsystem->IsFastTravelLocked());

    // Sync the charge display for the initial open.
    UpdateChargeDisplay();

    UE_LOG(LogTemp, Log,
        TEXT("UVWorldMapWidget: Opened. %d / %d charges. Travel locked: %s."),
        CachedCurrentCharges,
        CachedMaxCharges,
        Subsystem->IsFastTravelLocked() ? TEXT("yes") : TEXT("no"));
}

void UVWorldMapWidget::NativeDestruct()
{
    // Unbind all delegates when the map closes.
    // Failing to do this would leave dead callbacks pointing at a destroyed widget.
    if (WaystoneSubsystem.IsValid())
    {
        UVWaystoneSubsystem* Subsystem = WaystoneSubsystem.Get();
        Subsystem->OnBeaconUnlocked.RemoveDynamic(this, &UVWorldMapWidget::HandleBeaconUnlocked);
        Subsystem->OnFastTravelCompleted.RemoveDynamic(this, &UVWorldMapWidget::HandleFastTravelCompleted);
        Subsystem->OnWaystoneChargesChanged.RemoveDynamic(this, &UVWorldMapWidget::HandleChargesChanged);
    }

    Super::NativeDestruct();
}


// =============================================================================
// FAST TRAVEL
// =============================================================================

bool UVWorldMapWidget::RequestFastTravel(FName BeaconID)
{
    if (!WaystoneSubsystem.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVWorldMapWidget::RequestFastTravel  -  WaystoneSubsystem is null."));
        return false;
    }

    if (BeaconID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVWorldMapWidget::RequestFastTravel  -  BeaconID is None."));
        return false;
    }

    // Delegate the charge check, lock check, and deduction to the subsystem.
    // On success, the subsystem broadcasts OnFastTravelCompleted which we handle
    // in HandleFastTravelCompleted() → OnFastTravelConfirmed() Blueprint event.
    const bool bSuccess = WaystoneSubsystem->FastTravel(BeaconID);

    if (!bSuccess)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVWorldMapWidget: Fast travel to '%s' was rejected. "
                 "Charges: %d/%d. Locked: %s."),
            *BeaconID.ToString(),
            CachedCurrentCharges,
            CachedMaxCharges,
            WaystoneSubsystem->IsFastTravelLocked() ? TEXT("yes") : TEXT("no"));
    }

    return bSuccess;
}


// =============================================================================
// PRIVATE DELEGATE HANDLERS
// =============================================================================

void UVWorldMapWidget::HandleBeaconUnlocked(FName BeaconID)
{
    // A new Waystone was activated in the world. Add just this one pin rather than
    // rebuilding all pins  -  avoids visual disruption while the map is open.
    UE_LOG(LogTemp, Log,
        TEXT("UVWorldMapWidget: New beacon unlocked: '%s'."), *BeaconID.ToString());

    OnNewBeaconAdded(BeaconID);
}

void UVWorldMapWidget::HandleFastTravelCompleted(FName DestinationID)
{
    // The subsystem confirmed the travel and deducted the charge.
    // Notify Blueprint so it can close the map and load the destination level.
    UE_LOG(LogTemp, Log,
        TEXT("UVWorldMapWidget: Fast travel confirmed to '%s'."),
        *DestinationID.ToString());

    OnFastTravelConfirmed(DestinationID);
}

void UVWorldMapWidget::HandleChargesChanged(int32 NewCharges, int32 MaxCharges)
{
    // Update cached values so Blueprint's UpdateChargeDisplay() can read them.
    CachedCurrentCharges = NewCharges;
    CachedMaxCharges     = MaxCharges;

    UpdateChargeDisplay();
}


// =============================================================================
// ZONE INTELLIGENCE — Phase 72
// =============================================================================

void UVWorldMapWidget::NotifyZoneHovered(FName ZoneID)
{
    if (ZoneID.IsNone())
    {
        return;
    }

    // Blueprint starts the hover delay timer and shows the tooltip after
    // ZoneTooltipHoverDelaySeconds (0.4s). C++ just signals the event.
    OnZoneHovered(ZoneID);
}

void UVWorldMapWidget::NotifyZoneSelected(FName ZoneID)
{
    if (ZoneID.IsNone())
    {
        return;
    }

    // Signal Blueprint to open the VZoneBiomeInfoPanel for this zone.
    OnZoneSelected(ZoneID);
}

void UVWorldMapWidget::NotifyZoneDeselected()
{
    // Signal Blueprint to clear the tooltip and close the biome panel.
    OnZoneDeselected();
}

void UVWorldMapWidget::ToggleElementOverlay(bool bEnable)
{
    if (bElementOverlayActive == bEnable)
    {
        return;   // No change — avoid a spurious color refresh.
    }

    bElementOverlayActive = bEnable;

    // Signal Blueprint to re-tint all zone pin widgets.
    OnElementOverlayToggled(bEnable);
}

FLinearColor UVWorldMapWidget::GetZoneElementColor(FName ZoneID) const
{
    if (!TacticalAdvisor.IsValid() || ZoneID.IsNone())
    {
        return FLinearColor::White;
    }

    return TacticalAdvisor->GetZoneElementColor(ZoneID);
}
