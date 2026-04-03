#include "World/VOverworldEncounterZone.h"

#include "World/VZoneManager.h"
#include "World/VTimeSubsystem.h"
#include "World/VLeyLineSubsystem.h"
#include "Companions/VCompanionManager.h"
#include "Spawning/VEncounterManager.h"
#include "VGameFlowManager.h"
#include "VGameConstants.h"


// =============================================================================
// CONSTANTS
// =============================================================================

namespace VOverworldEncounterZoneConstants
{
    /** Minimum encounters per crossing — GDD §3.5: paths have 3–5 encounters. */
    static constexpr int32 MinEncountersPerCrossing = 3;

    /** Maximum encounters per crossing — GDD §3.5. */
    static constexpr int32 MaxEncountersPerCrossing = 5;

    /**
     * Nullrift stage threshold above which a NullriftWarning event is injected
     * at the start of a crossing. Stage2 = corruption level 0.50–0.74.
     */
    static const EVNullriftStage NullriftWarningThreshold = EVNullriftStage::Stage2;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVOverworldEncounterZone::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return;
    }

    // Cache all subsystem references so mid-walk lookups are O(1).
    CachedTimeSub      = GI->GetSubsystem<UVTimeSubsystem>();
    CachedLeyLineSub   = GI->GetSubsystem<UVLeyLineSubsystem>();
    CachedCompanionMgr = GI->GetSubsystem<UVCompanionManager>();
    CachedZoneMgr      = GI->GetSubsystem<UVZoneManager>();
    CachedFlowMgr      = GI->GetSubsystem<UVGameFlowManager>();
    CachedEncounterMgr = GI->GetSubsystem<UVEncounterManager>();

    // Bind to VEncounterManager so we advance walk state when each battle ends.
    if (CachedEncounterMgr)
    {
        CachedEncounterMgr->OnEncounterComplete.AddDynamic(
            this, &UVOverworldEncounterZone::HandleEncounterComplete);
    }
}

void UVOverworldEncounterZone::Deinitialize()
{
    // Unbind delegate before the subsystem is torn down.
    if (CachedEncounterMgr)
    {
        CachedEncounterMgr->OnEncounterComplete.RemoveDynamic(
            this, &UVOverworldEncounterZone::HandleEncounterComplete);
    }

    // Clear walk state so a new session starts clean.
    AbortPathWalk();

    Super::Deinitialize();
}


// =============================================================================
// WALK CONTROL
// =============================================================================

void UVOverworldEncounterZone::BeginPathWalk(UVOverworldPathData* InPathData)
{
    // Guard: a walk is already running — the player cannot start two crossings.
    if (bWalkInProgress)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VOverworldEncounterZone: BeginPathWalk called while a walk is "
                 "already in progress. Ignoring."));
        return;
    }

    // Validate the path asset.
    if (!InPathData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VOverworldEncounterZone: BeginPathWalk called with null PathData."));
        return;
    }

    if (InPathData->PathID == NAME_None)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VOverworldEncounterZone: PathData '%s' has no PathID set."),
            *InPathData->GetName());
        return;
    }

    // Validate chapter gate.
    if (GetCurrentChapter() < InPathData->RequiredChapter)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VOverworldEncounterZone: Path '%s' requires Chapter %d "
                 "(current: %d). Walk blocked."),
            *InPathData->PathID.ToString(),
            InPathData->RequiredChapter,
            GetCurrentChapter());
        return;
    }

    // Validate encounter table is not empty.
    if (InPathData->EncounterTable.IsEmpty())
    {
        UE_LOG(LogTemp, Error,
            TEXT("VOverworldEncounterZone: Path '%s' has an empty EncounterTable. "
                 "Cannot begin walk."),
            *InPathData->PathID.ToString());
        return;
    }

    // Begin the walk.
    CachedPathData         = InPathData;
    CurrentEncounterIndex  = 0;
    FiredEventTypes.Empty();
    bWalkInProgress        = true;

    // Build the ordered encounter sequence for this crossing.
    BuildEncounterSequence();

    // Night warning: if it is currently night, notify Blueprint before the
    // first encounter fires. The actual ambush bonus is applied by VEncounterManager
    // — this delegate is the player-facing notification only.
    if (CachedTimeSub && CachedTimeSub->IsNight())
    {
        OnNightAmbushWarning.Broadcast();
    }

    // Nullrift warning: if the departure zone is Stage 2 or higher, inject a
    // warning event so Blueprint can show the corruption overlay before combat.
    if (CachedZoneMgr && CachedLeyLineSub)
    {
        const FName DepartureZone = CachedZoneMgr->GetCurrentZoneID();
        const EVNullriftStage Stage = CachedLeyLineSub->GetZoneNullriftStage(DepartureZone);

        if (Stage >= VOverworldEncounterZoneConstants::NullriftWarningThreshold)
        {
            FVPathEvent WarnEvent;
            WarnEvent.EventID            = FName(TEXT("AutoEvent_NullriftWarning"));
            WarnEvent.EventType          = EVPathEventType::NullriftWarning;
            WarnEvent.TriggerChance      = 1.0f;  // always fires at this stage
            WarnEvent.RequiredCompanionID = NAME_None;

            // Mark as fired so it won't repeat between encounters.
            FiredEventTypes.Add(EVPathEventType::NullriftWarning);
            OnPathEventFired.Broadcast(WarnEvent);
        }
    }

    // Fire the first encounter.
    AdvanceToNextEncounter();
}

void UVOverworldEncounterZone::HandleEncounterComplete(FName EncounterID, bool bPlayerWon)
{
    // Only process if we are managing an active walk.
    if (!bWalkInProgress)
    {
        return;
    }

    // If the player lost, the walk ends — Blueprint handles game-over.
    if (!bPlayerWon)
    {
        UE_LOG(LogTemp, Log,
            TEXT("VOverworldEncounterZone: Encounter '%s' lost. Abandoning walk on path '%s'."),
            *EncounterID.ToString(),
            CachedPathData ? *CachedPathData->PathID.ToString() : TEXT("Unknown"));
        AbortPathWalk();
        return;
    }

    // Roll optional events that may fire before the next encounter.
    RollOptionalEvents();

    // Advance to the next encounter or complete the walk.
    AdvanceToNextEncounter();
}

void UVOverworldEncounterZone::AbortPathWalk()
{
    bWalkInProgress       = false;
    CachedPathData        = nullptr;
    CurrentEncounterIndex = 0;
    SelectedEncounters.Empty();
    FiredEventTypes.Empty();
}


// =============================================================================
// QUERY
// =============================================================================

FName UVOverworldEncounterZone::GetDestinationZoneID() const
{
    // Return the path's destination zone, or NAME_None if no walk is active.
    if (CachedPathData)
    {
        return CachedPathData->ToZone;
    }
    return NAME_None;
}

bool UVOverworldEncounterZone::IsNightWalk() const
{
    // A walk is a "night walk" if it is currently night and a crossing is running.
    return bWalkInProgress && CachedTimeSub && CachedTimeSub->IsNight();
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVOverworldEncounterZone::AdvanceToNextEncounter()
{
    // All encounters done — complete the walk.
    if (CurrentEncounterIndex >= SelectedEncounters.Num())
    {
        CompleteWalk();
        return;
    }

    UVEncounterData* NextEncounter = SelectedEncounters[CurrentEncounterIndex];

    // Skip null entries that survived BuildEncounterSequence validation (safety net).
    if (!NextEncounter)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VOverworldEncounterZone: Null encounter at index %d on path '%s'. Skipping."),
            CurrentEncounterIndex,
            CachedPathData ? *CachedPathData->PathID.ToString() : TEXT("Unknown"));
        ++CurrentEncounterIndex;
        AdvanceToNextEncounter();
        return;
    }

    // One-based index for display ("Encounter 2 of 4").
    const int32 DisplayIndex = CurrentEncounterIndex + 1;
    const int32 TotalCount   = SelectedEncounters.Num();

    ++CurrentEncounterIndex;

    // Broadcast — Blueprint coordinator calls VEncounterManager::InitiateEncounter().
    OnPathEncounterReady.Broadcast(NextEncounter, DisplayIndex, TotalCount);
}

void UVOverworldEncounterZone::RollOptionalEvents()
{
    if (!CachedPathData || CachedPathData->OptionalEventTable.IsEmpty())
    {
        return;
    }

    for (const FVPathEvent& Event : CachedPathData->OptionalEventTable)
    {
        // Skip events with no ID or zero trigger chance.
        if (Event.EventID == NAME_None || Event.TriggerChance <= 0.0f)
        {
            continue;
        }

        // Dedup: only one of each event type fires per crossing.
        if (FiredEventTypes.Contains(Event.EventType))
        {
            continue;
        }

        // Companion requirement: skip if the required companion is not active.
        if (Event.RequiredCompanionID != NAME_None)
        {
            if (!CachedCompanionMgr ||
                !CachedCompanionMgr->IsCompanionActive(Event.RequiredCompanionID))
            {
                continue;
            }
        }

        // Trigger chance roll.
        if (FMath::FRand() < Event.TriggerChance)
        {
            FiredEventTypes.Add(Event.EventType);
            OnPathEventFired.Broadcast(Event);
        }
    }
}

void UVOverworldEncounterZone::CompleteWalk()
{
    // Cache the destination before clearing state.
    const FName Destination = CachedPathData ? CachedPathData->ToZone : NAME_None;

    // Clear walk state BEFORE broadcasting so any re-entrant calls find a clean state.
    bWalkInProgress       = false;
    CachedPathData        = nullptr;
    CurrentEncounterIndex = 0;
    SelectedEncounters.Empty();
    FiredEventTypes.Empty();

    if (Destination == NAME_None)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VOverworldEncounterZone: Walk completed but destination ZoneID is None. "
                 "Blueprint will not be able to transition zones."));
    }

    // Notify Blueprint — it calls VZoneManager::TransitionToZone(Destination).
    OnPathWalkComplete.Broadcast(Destination);
}

void UVOverworldEncounterZone::BuildEncounterSequence()
{
    if (!CachedPathData)
    {
        return;
    }

    // Clamp encounter count to GDD-defined bounds.
    const int32 ClampedCount = FMath::Clamp(
        CachedPathData->EncounterCount,
        VOverworldEncounterZoneConstants::MinEncountersPerCrossing,
        VOverworldEncounterZoneConstants::MaxEncountersPerCrossing);

    // Collect all valid (non-null) entries from the encounter table.
    TArray<UVEncounterData*> ValidEntries;
    ValidEntries.Reserve(CachedPathData->EncounterTable.Num());

    for (const TObjectPtr<UVEncounterData>& Entry : CachedPathData->EncounterTable)
    {
        if (Entry)
        {
            ValidEntries.Add(Entry);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VOverworldEncounterZone: Null entry in EncounterTable for path '%s'. "
                     "Skipping."),
                *CachedPathData->PathID.ToString());
        }
    }

    // Warn if the table is smaller than the requested count.
    if (ValidEntries.Num() < ClampedCount)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VOverworldEncounterZone: Path '%s' has %d valid encounter(s) "
                 "but requested %d. Using all available."),
            *CachedPathData->PathID.ToString(),
            ValidEntries.Num(),
            ClampedCount);
    }

    // Shuffle the valid entries so each crossing has variety.
    for (int32 i = ValidEntries.Num() - 1; i > 0; --i)
    {
        const int32 j = FMath::RandRange(0, i);
        ValidEntries.Swap(i, j);
    }

    // Take the first ClampedCount entries (or all of them if fewer are available).
    const int32 TakeCount = FMath::Min(ClampedCount, ValidEntries.Num());
    SelectedEncounters.Empty(TakeCount);

    for (int32 i = 0; i < TakeCount; ++i)
    {
        SelectedEncounters.Add(ValidEntries[i]);
    }
}

int32 UVOverworldEncounterZone::GetCurrentChapter() const
{
    // Returns 0 on failure so RequiredChapter = 0 paths always pass.
    if (!CachedFlowMgr)
    {
        return 0;
    }
    return CachedFlowMgr->GetCurrentChapter();
}
