#include "VWaystoneSubsystem.h"
#include "VGameConstants.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVWaystoneSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Start with the default charge maximum (6 charges, upgradeable to 10).
    // Set current charges to full so the player starts ready for fast travel.
    MaxCharges      = ValdruunConstants::WaystoneChargesDefault;
    CurrentCharges  = MaxCharges;
    bFastTravelLocked  = false;
    bChargesUpgraded   = false;

    // Clear the beacon registry. VSaveManager will populate it on load.
    UnlockedBeacons.Empty();

    UE_LOG(LogTemp, Log,
        TEXT("UVWaystoneSubsystem: Initialized. %d / %d Waystone charges available."),
        CurrentCharges, MaxCharges);
}


// =============================================================================
// BEACON MANAGEMENT
// =============================================================================

bool UVWaystoneSubsystem::UnlockBeacon(FName BeaconID)
{
    if (BeaconID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVWaystoneSubsystem::UnlockBeacon  -  BeaconID is None. Cannot register."));
        return false;
    }

    // TSet::Add returns a pair; check whether this was actually a new insertion.
    const bool bAlreadyKnown = UnlockedBeacons.Contains(BeaconID);
    if (bAlreadyKnown)
    {
        // Not an error  -  touching a Waystone the player already activated is fine.
        UE_LOG(LogTemp, Verbose,
            TEXT("UVWaystoneSubsystem::UnlockBeacon  -  Beacon '%s' is already unlocked."),
            *BeaconID.ToString());
        return false;
    }

    UnlockedBeacons.Add(BeaconID);

    UE_LOG(LogTemp, Log,
        TEXT("UVWaystoneSubsystem: New beacon unlocked  -  '%s'. "
             "Total beacons: %d."),
        *BeaconID.ToString(),
        UnlockedBeacons.Num());

    // Notify VWorldMapWidget to add a pin for this beacon.
    OnBeaconUnlocked.Broadcast(BeaconID);
    return true;
}

bool UVWaystoneSubsystem::IsBeaconUnlocked(FName BeaconID) const
{
    return UnlockedBeacons.Contains(BeaconID);
}

TArray<FName> UVWaystoneSubsystem::GetAllUnlockedBeacons() const
{
    // Convert the TSet to a TArray for Blueprint iteration.
    // VWorldMapWidget calls this to build the fast travel destination list.
    return UnlockedBeacons.Array();
}


// =============================================================================
// FAST TRAVEL
// =============================================================================

bool UVWaystoneSubsystem::FastTravel(FName DestinationID)
{
    // ── Validation: Check all three failure conditions ─────────────────────

    if (bFastTravelLocked)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVWaystoneSubsystem::FastTravel  -  Fast travel is locked by a quest or story event. "
                 "Cannot travel to '%s'."),
            *DestinationID.ToString());
        return false;
    }

    if (!UnlockedBeacons.Contains(DestinationID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVWaystoneSubsystem::FastTravel  -  Destination '%s' has not been unlocked. "
                 "The player must visit and activate this Waystone first."),
            *DestinationID.ToString());
        return false;
    }

    if (CurrentCharges < ValdruunConstants::WaystoneCostPerTravel)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVWaystoneSubsystem::FastTravel  -  No Waystone charges remaining (0 / %d). "
                 "Rest at an inn to restore charges."),
            MaxCharges);
        return false;
    }

    // ── Deduct the charge and notify ──────────────────────────────────────

    CurrentCharges -= ValdruunConstants::WaystoneCostPerTravel;

    UE_LOG(LogTemp, Log,
        TEXT("UVWaystoneSubsystem: Fast traveling to '%s'. Charges remaining: %d / %d."),
        *DestinationID.ToString(),
        CurrentCharges,
        MaxCharges);

    // Fire both delegates  -  OnFastTravelCompleted tells the caller to load the level;
    // OnWaystoneChargesChanged updates the HUD charge display.
    OnFastTravelCompleted.Broadcast(DestinationID);
    OnWaystoneChargesChanged.Broadcast(CurrentCharges, MaxCharges);

    return true;
}

void UVWaystoneSubsystem::SetFastTravelLocked(bool bLocked)
{
    bFastTravelLocked = bLocked;

    UE_LOG(LogTemp, Log,
        TEXT("UVWaystoneSubsystem: Fast travel %s."),
        bLocked ? TEXT("LOCKED (quest restriction active)") : TEXT("UNLOCKED"));
}

bool UVWaystoneSubsystem::IsFastTravelLocked() const
{
    return bFastTravelLocked;
}


// =============================================================================
// CHARGES
// =============================================================================

void UVWaystoneSubsystem::RestoreCharges()
{
    // Inn rest fully restores Waystone charges to the current maximum.
    const int32 PreviousCharges = CurrentCharges;
    CurrentCharges = MaxCharges;

    UE_LOG(LogTemp, Log,
        TEXT("UVWaystoneSubsystem: Charges restored to maximum (%d / %d). "
             "Previously had %d charge(s)."),
        CurrentCharges, MaxCharges, PreviousCharges);

    OnWaystoneChargesChanged.Broadcast(CurrentCharges, MaxCharges);
}

void UVWaystoneSubsystem::UpgradeMaxCharges()
{
    if (bChargesUpgraded)
    {
        // The Vethran artifact can only be obtained once  -  this is a no-op after that.
        UE_LOG(LogTemp, Verbose,
            TEXT("UVWaystoneSubsystem::UpgradeMaxCharges  -  Already upgraded to %d charges."),
            MaxCharges);
        return;
    }

    MaxCharges       = ValdruunConstants::WaystoneChargesUpgraded;
    CurrentCharges   = MaxCharges;   // Refill to the new cap on upgrade.
    bChargesUpgraded = true;

    UE_LOG(LogTemp, Log,
        TEXT("UVWaystoneSubsystem: Waystone capacity upgraded to %d charges (via Vethran artifact). "
             "Charges refilled to new maximum."),
        MaxCharges);

    OnWaystoneChargesChanged.Broadcast(CurrentCharges, MaxCharges);
}

int32 UVWaystoneSubsystem::GetCurrentCharges() const
{
    return CurrentCharges;
}

int32 UVWaystoneSubsystem::GetMaxCharges() const
{
    return MaxCharges;
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVWaystoneSubsystem::RestoreFromSaveData(const TArray<FName>& SavedBeacons,
                                              int32 SavedCharges,
                                              int32 SavedMaxCharges)
{
    // Restore beacon registry.
    UnlockedBeacons.Empty();
    for (const FName& BeaconID : SavedBeacons)
    {
        if (!BeaconID.IsNone())
        {
            UnlockedBeacons.Add(BeaconID);
        }
    }

    // Restore charge state. Clamp to avoid invalid values from corrupted saves.
    MaxCharges     = FMath::Clamp(SavedMaxCharges,
                        ValdruunConstants::WaystoneChargesDefault,
                        ValdruunConstants::WaystoneChargesUpgraded);
    CurrentCharges = FMath::Clamp(SavedCharges, 0, MaxCharges);

    // Determine whether the upgrade has been applied based on the saved max.
    bChargesUpgraded = (MaxCharges == ValdruunConstants::WaystoneChargesUpgraded);

    UE_LOG(LogTemp, Log,
        TEXT("UVWaystoneSubsystem: Restored %d beacon(s), %d / %d charges from save."),
        UnlockedBeacons.Num(), CurrentCharges, MaxCharges);
}
