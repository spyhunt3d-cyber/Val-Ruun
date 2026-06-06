// VQuestWaypointSubsystem.cpp
//
// See VQuestWaypointSubsystem.h for full design notes.
//
// Phase 107 — Quest Waypoint System

#include "VQuestWaypointSubsystem.h"

// World traversal — needed for TActorIterator
#include "EngineUtils.h"

// The actor type we manage
#include "VQuestWaypointActor.h"

// Quest data — we need ObjectiveLocations from UVQuestData
#include "Quests/VQuestManager.h"
#include "Quests/VQuestData.h"


// ─────────────────────────────────────────────────────────────────────────────
// SUBSYSTEM LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestWaypointSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to VQuestManager's tracked-objective-changed event.
    // VQuestManager must be initialized first since we depend on it.
    UVQuestManager* QuestMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVQuestManager>()
        : nullptr;

    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VQuestWaypointSubsystem] VQuestManager not available — "
            "waypoint tracking will not respond to quest changes automatically."));
        return;
    }

    // VQuestManager broadcasts OnTrackedQuestChanged(FName QuestID) whenever the
    // player switches which quest is tracked. We also need to re-check when an
    // objective advances — VQuestManager re-broadcasts OnTrackedQuestChanged on
    // objective completion if the quest is still tracked.
    QuestMgr->OnTrackedQuestChanged.AddDynamic(
        this, &UVQuestWaypointSubsystem::HandleTrackedQuestChanged);

    UE_LOG(LogTemp, Log, TEXT("[VQuestWaypointSubsystem] Initialized and bound to VQuestManager."));
}

void UVQuestWaypointSubsystem::Deinitialize()
{
    // Deactivate any in-progress waypoint so it doesn't leave its sphere enabled
    // if the subsystem is torn down during level unload.
    if (AVQuestWaypointActor* OldActor = ActiveWaypointActor.Get())
    {
        OldActor->OnProximityReached.RemoveDynamic(
            this, &UVQuestWaypointSubsystem::HandleWaypointProximityReached);
        OldActor->DeactivateWaypoint();
    }

    ActiveWaypointActor.Reset();
    ActiveWaypointID = NAME_None;
    ActiveWaypointZoneID = NAME_None;
    ActiveZoneHintName = FText::GetEmpty();

    Super::Deinitialize();
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERY
// ─────────────────────────────────────────────────────────────────────────────

FVector UVQuestWaypointSubsystem::GetActiveWaypointWorldLocation() const
{
    // Return the actor's world location if valid.
    if (AVQuestWaypointActor* Actor = ActiveWaypointActor.Get())
    {
        return Actor->GetActorLocation();
    }
    return FVector::ZeroVector;
}

bool UVQuestWaypointSubsystem::HasActiveWaypoint() const
{
    // Active = we have a valid ID and a valid actor reference.
    return ActiveWaypointID != NAME_None && ActiveWaypointActor.IsValid();
}


// ─────────────────────────────────────────────────────────────────────────────
// MANUAL CONTROL
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestWaypointSubsystem::SetActiveWaypointByID(
    FName   WaypointActorID,
    FName   ZoneID,
    FText   ZoneHint)
{
    // This is the same as an objective-change transition — just driven from
    // Blueprint rather than VQuestManager. Used for scripted sequences that
    // need to manually point the compass at something.
    TransitionToWaypoint(WaypointActorID, ZoneID, ZoneHint);
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL — TRANSITION
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestWaypointSubsystem::TransitionToWaypoint(
    FName   NewWaypointID,
    FName   ZoneID,
    FText   ZoneHint)
{
    // 1. Deactivate the current waypoint actor so it stops firing overlaps.
    if (AVQuestWaypointActor* OldActor = ActiveWaypointActor.Get())
    {
        OldActor->OnProximityReached.RemoveDynamic(
            this, &UVQuestWaypointSubsystem::HandleWaypointProximityReached);
        OldActor->DeactivateWaypoint();
    }
    ActiveWaypointActor.Reset();

    // 2. Update cached state.
    ActiveWaypointID     = NewWaypointID;
    ActiveWaypointZoneID = ZoneID;
    ActiveZoneHintName   = ZoneHint;

    // 3. If the new ID is NAME_None the objective has no waypoint — hide arrow.
    if (NewWaypointID == NAME_None)
    {
        UE_LOG(LogTemp, Log, TEXT("[VQuestWaypointSubsystem] No waypoint for this objective "
            "(WaypointActorID is NAME_None) — compass arrow hidden."));

        // Broadcast so the compass widget hides itself.
        OnActiveWaypointChanged.Broadcast(NAME_None, NAME_None);
        return;
    }

    // 4. Find the level-placed actor by WaypointID.
    AVQuestWaypointActor* NewActor = FindWaypointActorByID(NewWaypointID);
    if (!NewActor)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VQuestWaypointSubsystem] No AVQuestWaypointActor found "
            "with WaypointID '%s'. Check that a waypoint actor is placed in the level "
            "and its WaypointID property matches exactly."), *NewWaypointID.ToString());

        // Broadcast a name change even without an actor — zone hint can still show.
        OnActiveWaypointChanged.Broadcast(NewWaypointID, ZoneID);
        return;
    }

    // 5. Activate the new actor and bind proximity callback.
    ActiveWaypointActor = NewActor;
    NewActor->OnProximityReached.AddDynamic(
        this, &UVQuestWaypointSubsystem::HandleWaypointProximityReached);
    NewActor->ActivateWaypoint();

    // 6. Broadcast the change — compass widget repositions its arrow.
    OnActiveWaypointChanged.Broadcast(NewWaypointID, ZoneID);

    UE_LOG(LogTemp, Log, TEXT("[VQuestWaypointSubsystem] Transitioned to waypoint '%s' "
        "(zone '%s') at location %s"),
        *NewWaypointID.ToString(),
        *ZoneID.ToString(),
        *NewActor->GetActorLocation().ToString());
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL — ACTOR LOOKUP
// ─────────────────────────────────────────────────────────────────────────────

AVQuestWaypointActor* UVQuestWaypointSubsystem::FindWaypointActorByID(FName WaypointID) const
{
    // Iterates all AVQuestWaypointActors that have the "QuestWaypoint" actor tag.
    // The tag is convention — level designers must add it to every waypoint actor
    // placed in the world. Using the tag narrows the TActorIterator scope quickly.
    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (!World)
    {
        UE_LOG(LogTemp, Error, TEXT("[VQuestWaypointSubsystem] No world available for actor lookup."));
        return nullptr;
    }

    for (TActorIterator<AVQuestWaypointActor> It(World); It; ++It)
    {
        AVQuestWaypointActor* Candidate = *It;
        if (Candidate && Candidate->ActorHasTag(TEXT("QuestWaypoint"))
            && Candidate->WaypointID == WaypointID)
        {
            return Candidate;
        }
    }

    return nullptr;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL — DELEGATE HANDLERS
// ─────────────────────────────────────────────────────────────────────────────

void UVQuestWaypointSubsystem::HandleWaypointProximityReached(FName WaypointID)
{
    // The protagonist entered the active waypoint's proximity sphere.
    // Re-broadcast upward so Blueprint compass can play its pulse animation
    // and the quest log can tick "arrived at destination."
    UE_LOG(LogTemp, Log, TEXT("[VQuestWaypointSubsystem] Protagonist reached waypoint '%s'."),
        *WaypointID.ToString());

    OnWaypointProximityReached.Broadcast(WaypointID);
}

void UVQuestWaypointSubsystem::HandleTrackedQuestChanged(FName QuestID)
{
    // Called by VQuestManager when the tracked quest changes OR an objective
    // advances (VQuestManager re-broadcasts after CompleteObjective so this
    // subsystem sees the new active objective index automatically).

    UVQuestManager* QuestMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVQuestManager>()
        : nullptr;

    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VQuestWaypointSubsystem] QuestManager unavailable "
            "in HandleTrackedQuestChanged."));
        return;
    }

    // NAME_None QuestID means the player untracked their quest — hide arrow.
    if (QuestID == NAME_None)
    {
        TransitionToWaypoint(NAME_None, NAME_None, FText::GetEmpty());
        return;
    }

    // Fetch the quest's DataAsset.
    UVQuestData* QuestData = QuestMgr->GetQuestData(QuestID);
    if (!QuestData)
    {
        UE_LOG(LogTemp, Warning, TEXT("[VQuestWaypointSubsystem] No QuestData found for "
            "quest '%s'. Hiding compass arrow."), *QuestID.ToString());
        TransitionToWaypoint(NAME_None, NAME_None, FText::GetEmpty());
        return;
    }

    // Get the current active objective index (the first incomplete one).
    const int32 ObjectiveIndex = QuestMgr->GetActiveObjectiveIndex(QuestID);

    // Check whether this objective has a waypoint entry.
    // ObjectiveLocations is parallel with ObjectiveIDs — entry [i] = objective [i].
    if (!QuestData->ObjectiveLocations.IsValidIndex(ObjectiveIndex)
        || QuestData->ObjectiveLocations[ObjectiveIndex].WaypointActorID == NAME_None)
    {
        // No waypoint for this objective (explore, wait, etc.) — hide arrow.
        UE_LOG(LogTemp, Verbose, TEXT("[VQuestWaypointSubsystem] Objective %d of quest '%s' "
            "has no waypoint. Compass arrow hidden."), ObjectiveIndex, *QuestID.ToString());
        TransitionToWaypoint(NAME_None, NAME_None, FText::GetEmpty());
        return;
    }

    // Extract the waypoint parameters from the ObjectiveLocations entry.
    const FVQuestObjectiveLocation& Location = QuestData->ObjectiveLocations[ObjectiveIndex];
    TransitionToWaypoint(
        Location.WaypointActorID,
        Location.WaypointZoneID,
        Location.ZoneHintName);
}
