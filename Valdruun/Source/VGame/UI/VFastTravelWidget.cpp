#include "UI/VFastTravelWidget.h"
#include "World/VWaystoneSubsystem.h"
#include "World/VZoneManager.h"
#include "World/VZoneData.h"
#include "World/VMapRevealManager.h"
#include "Quests/VQuestManager.h"
#include "Companions/VTacticalAdvisorSystem.h"   // Phase 72 — threat + party match per entry
#include "Companions/VCompanionManager.h"         // Phase 72 — GetActiveParty for GetPartyMatchState
#include "Companions/VZoneThreatData.h"           // Full UVZoneThreatData definition
#include "Engine/Texture2D.h"


// =============================================================================
// UUserWidget OVERRIDES
// =============================================================================

void UVFastTravelWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache all subsystems once on construct so BuildDestinationList() and
    // ConfirmTravel() don't repeatedly call GetSubsystem each frame.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVFastTravelWidget::NativeConstruct  -  GameInstance is null. "
                 "Fast travel screen will not function."));
        return;
    }

    CachedWaystoneSubsystem = GI->GetSubsystem<UVWaystoneSubsystem>();
    CachedZoneManager       = GI->GetSubsystem<UVZoneManager>();
    CachedQuestManager      = GI->GetSubsystem<UVQuestManager>();
    CachedMapRevealManager  = GI->GetSubsystem<UVMapRevealManager>();
    CachedAdvisor           = GI->GetSubsystem<UVTacticalAdvisorSystem>();   // Phase 72

    if (!CachedWaystoneSubsystem.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVFastTravelWidget::NativeConstruct  -  UVWaystoneSubsystem not found. "
                 "Fast travel screen will not function."));
        return;
    }

    // Bind to charge changes so the charge display updates automatically while
    // the screen is open (e.g. a companion ability uses a charge mid-session).
    CachedWaystoneSubsystem->OnWaystoneChargesChanged.AddDynamic(
        this, &UVFastTravelWidget::HandleChargesChanged);
}

void UVFastTravelWidget::NativeDestruct()
{
    // Remove the charge delegate before the widget is garbage collected.
    if (CachedWaystoneSubsystem.IsValid())
    {
        CachedWaystoneSubsystem->OnWaystoneChargesChanged.RemoveDynamic(
            this, &UVFastTravelWidget::HandleChargesChanged);
    }

    Super::NativeDestruct();
}


// =============================================================================
// OPEN / CLOSE
// =============================================================================

void UVFastTravelWidget::Open()
{
    // Standard world map open — charges apply normally.
    bInnFreeTravel = false;

    if (!CachedWaystoneSubsystem.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVFastTravelWidget::Open  -  WaystoneSubsystem is null."));
        return;
    }

    // Sync charge cache to current values in case they changed since NativeConstruct.
    CachedCurrentCharges = CachedWaystoneSubsystem->GetCurrentCharges();
    CachedMaxCharges     = CachedWaystoneSubsystem->GetMaxCharges();

    BuildDestinationList();

    // Fire Blueprint hooks to draw the list and charge bar.
    PopulateDestinationList();
    UpdateChargeDisplay();

    UE_LOG(LogTemp, Log,
        TEXT("UVFastTravelWidget: Opened (standard). %d destinations, %d/%d charges."),
        CachedDestinations.Num(), CachedCurrentCharges, CachedMaxCharges);
}

void UVFastTravelWidget::OpenFromInn()
{
    // Inn open — free travel, no charge consumed.
    bInnFreeTravel = true;

    if (!CachedWaystoneSubsystem.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVFastTravelWidget::OpenFromInn  -  WaystoneSubsystem is null."));
        return;
    }

    // Still sync charge cache even for inn travel — Blueprint may want to display
    // the charge count as an informational tooltip.
    CachedCurrentCharges = CachedWaystoneSubsystem->GetCurrentCharges();
    CachedMaxCharges     = CachedWaystoneSubsystem->GetMaxCharges();

    // Inn travel ignores charge availability — rebuild list without that block.
    BuildDestinationList();

    PopulateDestinationList();
    // No UpdateChargeDisplay() — Blueprint hides the charge panel for inn travel.

    UE_LOG(LogTemp, Log,
        TEXT("UVFastTravelWidget: Opened (inn free travel). %d destinations available."),
        CachedDestinations.Num());
}


// =============================================================================
// CONFIRMATION
// =============================================================================

bool UVFastTravelWidget::ConfirmTravel(FName ZoneID)
{
    if (ZoneID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVFastTravelWidget::ConfirmTravel  -  ZoneID is None. Aborting."));
        return false;
    }

    if (!CachedWaystoneSubsystem.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVFastTravelWidget::ConfirmTravel  -  WaystoneSubsystem is null."));
        return false;
    }

    // ── Inn free travel ───────────────────────────────────────────────────
    // No charge is consumed. The subsystem's lock check still applies —
    // inns cannot bypass a quest-enforced travel lock.
    if (bInnFreeTravel)
    {
        if (CachedWaystoneSubsystem->IsFastTravelLocked())
        {
            UE_LOG(LogTemp, Log,
                TEXT("UVFastTravelWidget::ConfirmTravel  -  Fast travel locked by quest. "
                     "Inn free travel is also blocked during quest restrictions."));
            return false;
        }

        if (!CachedWaystoneSubsystem->IsBeaconUnlocked(ZoneID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVFastTravelWidget::ConfirmTravel  -  Beacon '%s' is not unlocked. "
                     "Cannot travel even from inn."), *ZoneID.ToString());
            return false;
        }

        UE_LOG(LogTemp, Log,
            TEXT("UVFastTravelWidget: Inn free travel confirmed to '%s'. No charge consumed."),
            *ZoneID.ToString());

        // Broadcast so the caller (inn Blueprint or PlayerController) loads the level.
        OnFastTravelConfirmed.Broadcast(ZoneID);
        return true;
    }

    // ── Standard travel — delegate charge deduction to VWaystoneSubsystem ─
    // FastTravel() performs all three checks:
    //   1. Beacon is unlocked
    //   2. CurrentCharges >= WaystoneCostPerTravel (1)
    //   3. bFastTravelLocked == false
    const bool bSuccess = CachedWaystoneSubsystem->FastTravel(ZoneID);

    if (!bSuccess)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVFastTravelWidget::ConfirmTravel  -  VWaystoneSubsystem rejected travel to '%s'. "
                 "Charges: %d. Locked: %s."),
            *ZoneID.ToString(),
            CachedCurrentCharges,
            CachedWaystoneSubsystem->IsFastTravelLocked() ? TEXT("yes") : TEXT("no"));
        return false;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVFastTravelWidget: Standard fast travel confirmed to '%s'. Charges remaining: %d."),
        *ZoneID.ToString(), CachedCurrentCharges - 1);

    // VWaystoneSubsystem already deducted the charge and fired OnWaystoneChargesChanged,
    // which HandleChargesChanged() caught to update CachedCurrentCharges. Broadcast
    // the confirmation so the world map or PlayerController Blueprint loads the level.
    OnFastTravelConfirmed.Broadcast(ZoneID);
    return true;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVFastTravelWidget::BuildDestinationList()
{
    CachedDestinations.Empty();

    if (!CachedWaystoneSubsystem.IsValid() || !CachedZoneManager.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVFastTravelWidget::BuildDestinationList  -  Required subsystems are null."));
        return;
    }

    const TArray<FName> UnlockedBeacons = CachedWaystoneSubsystem->GetAllUnlockedBeacons();
    const FName CurrentZoneID           = CachedZoneManager->GetCurrentZoneID();

    // Determine the global quest lock state once so we don't re-check per entry.
    const bool bQuestLocked = IsQuestLockActive();

    // Whether charges are exhausted — only relevant for standard (non-inn) travel.
    const bool bNoCharges = !bInnFreeTravel && (CachedCurrentCharges <= 0);

    for (const FName& BeaconID : UnlockedBeacons)
    {
        FVFastTravelEntry Entry;
        Entry.ZoneID = BeaconID;

        // Look up the zone's display data. BeaconID matches ZoneID in all zone assets.
        UVZoneData* ZoneData = CachedZoneManager->GetZoneDataByID(BeaconID);
        if (ZoneData)
        {
            Entry.ZoneName    = ZoneData->ZoneName;
            Entry.ZoneTypeIcon = ZoneData->ZoneTypeIcon;

            // Convert the EVKingdom enum to a display name via the kingdom display data.
            // KingdomDisplayData is an optional reference on UVZoneData (Patch K).
            if (ZoneData->KingdomDisplayData)
            {
                Entry.KingdomName = ZoneData->KingdomDisplayData->KingdomName;
            }
        }
        else
        {
            // Zone data not loaded — show the raw ID as a fallback so the row is visible.
            Entry.ZoneName = FText::FromName(BeaconID);
            UE_LOG(LogTemp, Warning,
                TEXT("UVFastTravelWidget::BuildDestinationList  -  No UVZoneData found for '%s'. "
                     "Using ID as display name."), *BeaconID.ToString());
        }

        // ── Current location indicator ────────────────────────────────────
        Entry.bIsCurrentLocation = (BeaconID == CurrentZoneID);

        // ── Availability checks (apply in priority order) ─────────────────

        if (Entry.bIsCurrentLocation)
        {
            // Current location is always shown but is not selectable for travel.
            // Not marked bIsUnavailable — Blueprint uses bIsCurrentLocation separately
            // to show the "You are here" badge without a locked reason tooltip.
        }
        else if (bQuestLocked)
        {
            // Quest restriction blocks all travel, regardless of charges.
            Entry.bIsUnavailable   = true;
            Entry.UnavailableReason = FText::FromString(
                TEXT("Unavailable during current objective"));
        }
        else if (ZoneData && IsZoneSeraphveilBlocked(ZoneData))
        {
            // Seraphveil-controlled territory is inaccessible until story access is granted.
            Entry.bIsUnavailable   = true;
            Entry.UnavailableReason = FText::FromString(TEXT("Blocked — Seraphveil territory"));
        }
        else if (bNoCharges)
        {
            // All destinations are locked when charges hit zero (standard travel only).
            Entry.bIsUnavailable   = true;
            Entry.UnavailableReason = FText::FromString(
                TEXT("No Waystone charges remaining"));
        }

        // ── Phase 72: Zone intelligence fields ────────────────────────────
        // Populate threat level, dominant element, and party match state from
        // VTacticalAdvisorSystem. These are purely informational — they don't
        // affect availability or whether the row can be selected.
        if (CachedAdvisor.IsValid())
        {
            const UVZoneThreatData* ThreatData = CachedAdvisor->GetZoneThreatData(BeaconID);
            if (ThreatData)
            {
                Entry.ThreatLevel = ThreatData->ThreatLevel;
                // Use the first dominant enemy element as the "dominant element"
                // for the row accent color. Fallback to None if empty.
                if (ThreatData->DominantEnemyElements.Num() > 0)
                {
                    Entry.DominantElement = ThreatData->DominantEnemyElements[0];
                }
            }
            // GetPartyMatchState needs the active companion IDs from VCompanionManager.
            TArray<FName> ActiveParty;
            if (UGameInstance* GI = GetGameInstance())
            {
                if (UVCompanionManager* CompMgr = GI->GetSubsystem<UVCompanionManager>())
                {
                    ActiveParty = CompMgr->GetActiveParty();
                }
            }
            Entry.PartyMatchState = CachedAdvisor->GetPartyMatchState(BeaconID, ActiveParty);
        }

        CachedDestinations.Add(Entry);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVFastTravelWidget::BuildDestinationList  -  Built %d entries. "
             "Quest locked: %s. No charges: %s. Inn free: %s."),
        CachedDestinations.Num(),
        bQuestLocked ? TEXT("yes") : TEXT("no"),
        bNoCharges   ? TEXT("yes") : TEXT("no"),
        bInnFreeTravel ? TEXT("yes") : TEXT("no"));
}

bool UVFastTravelWidget::IsZoneSeraphveilBlocked(const UVZoneData* ZoneData) const
{
    if (!ZoneData)
    {
        return false;
    }

    // VMapRevealManager tracks Seraphveil lock state per region.
    // IsRegionSeraphveilLocked returns true when the region is controlled by Seraphveil
    // AND the story access flag "SeraphveilAccess_<RegionID>" has not been set.
    if (!CachedMapRevealManager.IsValid())
    {
        return false;
    }

    // ZoneData holds its kingdom; Seraphveil zones are identified by their kingdom
    // enum value. Use the ZoneID as the region identifier in the map reveal manager
    // since zone IDs and region IDs share the same naming scheme.
    return CachedMapRevealManager->IsRegionSeraphveilLocked(ZoneData->ZoneID);
}

bool UVFastTravelWidget::IsQuestLockActive() const
{
    if (!CachedWaystoneSubsystem.IsValid())
    {
        return false;
    }

    // VWaystoneSubsystem::SetFastTravelLocked() is called by quest events that
    // require the player to stay in an area (e.g. "Defend the Gate" objectives).
    return CachedWaystoneSubsystem->IsFastTravelLocked();
}


// =============================================================================
// PRIVATE DELEGATE HANDLERS
// =============================================================================

void UVFastTravelWidget::HandleChargesChanged(int32 NewCharges, int32 MaxCharges)
{
    CachedCurrentCharges = NewCharges;
    CachedMaxCharges     = MaxCharges;

    // Rebuild destination availability so "No charges remaining" rows update instantly.
    BuildDestinationList();
    PopulateDestinationList();
    UpdateChargeDisplay();
}
