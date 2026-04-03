#include "World/VOverworldPathWidget.h"

#include "World/VWaystoneSubsystem.h"
#include "VGameConstants.h"


// =============================================================================
// WIDGET LIFECYCLE
// =============================================================================

void UVOverworldPathWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache VWaystoneSubsystem so charge queries don't look it up on every call.
    if (UGameInstance* GI = GetGameInstance())
    {
        CachedWaystoneSub = GI->GetSubsystem<UVWaystoneSubsystem>();
    }
}

void UVOverworldPathWidget::NativeDestruct()
{
    // Clear cached references on widget teardown.
    CachedPathData    = nullptr;
    CachedWaystoneSub = nullptr;

    Super::NativeDestruct();
}


// =============================================================================
// OPEN / CLOSE
// =============================================================================

void UVOverworldPathWidget::Open(UVOverworldPathData* InPathData)
{
    // Standard open: Waystone charges apply to fast travel.
    InitializeWithPath(InPathData, /* bFromInn = */ false);
}

void UVOverworldPathWidget::OpenFromInn(UVOverworldPathData* InPathData)
{
    // Inn open: fast travel is free (charge panel hidden in Blueprint).
    InitializeWithPath(InPathData, /* bFromInn = */ true);
}


// =============================================================================
// PLAYER CHOICES
// =============================================================================

void UVOverworldPathWidget::OnChooseWalk()
{
    // Safety guard: widget must have valid path data.
    if (!CachedPathData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VOverworldPathWidget: OnChooseWalk called with no cached path data."));
        return;
    }

    // Broadcast so the walk sequencer (VOverworldEncounterZone) can start.
    OnWalkChoiceConfirmed.Broadcast(CachedPathData);
}

void UVOverworldPathWidget::OnChooseFastTravel()
{
    // Guard: fast travel must be available (charges > 0, not quest-locked, etc.).
    if (!bFastTravelAvailable)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VOverworldPathWidget: OnChooseFastTravel called but fast travel "
                 "is not currently available."));
        return;
    }

    if (!CachedPathData || CachedPathData->ToZone == NAME_None)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VOverworldPathWidget: OnChooseFastTravel called with no valid "
                 "destination zone ID."));
        return;
    }

    const FName DestZone = CachedPathData->ToZone;

    // Deduct the Waystone charge (unless this is an inn free-travel session).
    if (!bInnFreeTravel)
    {
        if (CachedWaystoneSub)
        {
            // VWaystoneSubsystem::FastTravel() deducts the charge and fires its own
            // delegate. We call it here for the charge side-effect only; our own
            // delegate below notifies the zone transition listener.
            const bool bTravelOk = CachedWaystoneSub->FastTravel(DestZone);

            if (!bTravelOk)
            {
                // Charges may have been consumed since the widget opened (race condition
                // if another system drained charges). Log and bail out.
                UE_LOG(LogTemp, Warning,
                    TEXT("VOverworldPathWidget: VWaystoneSubsystem::FastTravel('%s') "
                         "rejected. Charges may have changed since the widget opened."),
                    *DestZone.ToString());
                return;
            }
        }
    }

    // Broadcast so the zone transition coordinator can call
    // VZoneManager::TransitionToZone(DestZone).
    OnFastTravelChoiceConfirmed.Broadcast(DestZone);
}


// =============================================================================
// QUERIES
// =============================================================================

int32 UVOverworldPathWidget::GetEncounterCountHint() const
{
    if (!CachedPathData)
    {
        return 0;
    }

    // Clamp to the GDD-defined 3–5 range for display purposes only.
    // The actual encounter count is clamped to the same bounds in
    // VOverworldEncounterZone::BuildEncounterSequence().
    return FMath::Clamp(CachedPathData->EncounterCount, 3, 5);
}

bool UVOverworldPathWidget::HasOptionalEventHint() const
{
    if (!CachedPathData)
    {
        return false;
    }

    // Show the hint if any event in the table has a non-zero trigger chance.
    for (const FVPathEvent& Event : CachedPathData->OptionalEventTable)
    {
        if (Event.TriggerChance > 0.0f)
        {
            return true;
        }
    }
    return false;
}

int32 UVOverworldPathWidget::GetCurrentCharges() const
{
    if (!CachedWaystoneSub)
    {
        return 0;
    }
    return CachedWaystoneSub->GetCurrentCharges();
}

int32 UVOverworldPathWidget::GetMaxCharges() const
{
    if (!CachedWaystoneSub)
    {
        return 0;
    }
    return CachedWaystoneSub->GetMaxCharges();
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVOverworldPathWidget::InitializeWithPath(UVOverworldPathData* InPathData, bool bFromInn)
{
    if (!InPathData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VOverworldPathWidget: InitializeWithPath called with null PathData."));
        return;
    }

    // Cache the path and travel mode.
    CachedPathData = InPathData;
    bInnFreeTravel = bFromInn;

    // Evaluate and cache fast travel availability for this session.
    RefreshFastTravelAvailability(bFromInn);

    // Notify Blueprint to populate all display fields from the cached data.
    OnPathDataReady();

    // Push charge state to Blueprint for the charge icon row.
    OnChargeDisplayReady(GetCurrentCharges(), GetMaxCharges());
}

void UVOverworldPathWidget::RefreshFastTravelAvailability(bool bFromInn)
{
    if (bFromInn)
    {
        // Inn free travel bypasses all charge requirements — always available.
        // A hard quest lock does NOT apply to inn travel (the player is resting,
        // not using the Waystone network).
        bFastTravelAvailable = true;
        return;
    }

    // Standard fast travel: must have charges AND not be quest-locked.
    if (!CachedWaystoneSub)
    {
        bFastTravelAvailable = false;
        return;
    }

    const bool bHasCharges  = CachedWaystoneSub->GetCurrentCharges() > 0;
    const bool bQuestLocked = CachedWaystoneSub->IsFastTravelLocked();

    bFastTravelAvailable = bHasCharges && !bQuestLocked;
}
