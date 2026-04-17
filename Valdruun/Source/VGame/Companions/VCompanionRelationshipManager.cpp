// VCompanionRelationshipManager.cpp
// Implementation of the companion-to-companion relationship value system.
//
// Stores directional values (Subject->Object) in a TMap keyed by
// "SubjectID|ObjectID" FString composite keys. Fires OnRelationshipTierChanged
// via VGameEventDispatcher when a delta crosses a tier threshold.
//
// Phase 78 - Companion Relationships & Party Reactions

#include "Companions/VCompanionRelationshipManager.h"
#include "Companions/VRelationshipData.h"        // UVRelationshipData DataAsset
#include "Companions/VCompanionManager.h"        // IsCompanionActive()
#include "Companions/VApprovalSystem.h"          // IsAtLeastTier()
#include "Quests/VQuestManager.h"                // GetFlag()
#include "Core/VGameEventDispatcher.h"           // BroadcastRelationshipTierChanged()
#include "VGameConstants.h"                      // Relationship threshold constants
#include "Engine/GameInstance.h"

// ── USubsystem lifecycle ──────────────────────────────────────────────────────

void UVCompanionRelationshipManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Clear state in case this subsystem is being re-initialized after a reset.
    RelationshipValues.Empty();
    FiredEventIDs.Empty();
    RegisteredEvents.Empty();

    UE_LOG(LogTemp, Log, TEXT("VCompanionRelationshipManager: initialized."));
}

void UVCompanionRelationshipManager::Deinitialize()
{
    RegisteredEvents.Empty();
    RelationshipValues.Empty();
    FiredEventIDs.Empty();

    Super::Deinitialize();
}

// ── Registration ──────────────────────────────────────────────────────────────

void UVCompanionRelationshipManager::RegisterAllRelationshipEvents(const TArray<UVRelationshipData*>& InRelationshipEvents)
{
    RegisteredEvents.Empty();

    int32 ValidCount = 0;
    for (UVRelationshipData* Event : InRelationshipEvents)
    {
        if (!Event)
        {
            UE_LOG(LogTemp, Warning, TEXT("VCompanionRelationshipManager::RegisterAllRelationshipEvents — null asset in array; skipping."));
            continue;
        }

        // Reject wildcard-on-both-sides with no trigger — would match everything.
        if (Event->TriggerEvent == EVPartyReactionTrigger::None)
        {
            UE_LOG(LogTemp, Warning, TEXT("VCompanionRelationshipManager: skipping asset '%s' — TriggerEvent is None."),
                *Event->GetFName().ToString());
            continue;
        }

        RegisteredEvents.FindOrAdd(Event->TriggerEvent).Add(Event);
        ++ValidCount;
    }

    UE_LOG(LogTemp, Log, TEXT("VCompanionRelationshipManager: registered %d relationship events."), ValidCount);
}

// ── Value Access ──────────────────────────────────────────────────────────────

int32 UVCompanionRelationshipManager::GetRelationshipValue(FName SubjectCompanionID, FName ObjectCompanionID) const
{
    // Default relationship value is 0 (Distant) — pairs with no stored entry are Distant.
    const int32* Found = RelationshipValues.Find(MakeKey(SubjectCompanionID, ObjectCompanionID));
    return Found ? *Found : 0;
}

EVRelationshipTier UVCompanionRelationshipManager::GetRelationshipTier(FName SubjectCompanionID, FName ObjectCompanionID) const
{
    return ValueToTier(GetRelationshipValue(SubjectCompanionID, ObjectCompanionID));
}

bool UVCompanionRelationshipManager::IsAtLeastTier(FName SubjectCompanionID, FName ObjectCompanionID, EVRelationshipTier MinTier) const
{
    const EVRelationshipTier Current = GetRelationshipTier(SubjectCompanionID, ObjectCompanionID);
    // Compare as uint8 — enum values are declared in ascending tier order.
    return static_cast<uint8>(Current) >= static_cast<uint8>(MinTier);
}

// ── Value Modification ────────────────────────────────────────────────────────

void UVCompanionRelationshipManager::ModifyRelationship(FName SubjectCompanionID, FName ObjectCompanionID, int32 Delta, bool bBidirectional)
{
    if (SubjectCompanionID == NAME_None || ObjectCompanionID == NAME_None)
    {
        UE_LOG(LogTemp, Warning, TEXT("VCompanionRelationshipManager::ModifyRelationship — NAME_None companion ID; use ProcessRelationshipEvent for wildcard events."));
        return;
    }

    ApplyDelta(SubjectCompanionID, ObjectCompanionID, Delta);

    if (bBidirectional)
    {
        ApplyDelta(ObjectCompanionID, SubjectCompanionID, Delta);
    }
}

void UVCompanionRelationshipManager::ProcessRelationshipEvent(EVPartyReactionTrigger Trigger, FName ContextID, FName SubjectID, FName ObjectID)
{
    // Find all registered events for this trigger type.
    const TArray<TObjectPtr<UVRelationshipData>>* EventsForTrigger = RegisteredEvents.Find(Trigger);
    if (!EventsForTrigger || EventsForTrigger->IsEmpty())
    {
        // No events registered for this trigger — not an error.
        return;
    }

    // Get required systems for eligibility checks.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return;
    }

    UVCompanionManager*  CompanionMgr  = GI->GetSubsystem<UVCompanionManager>();
    UVApprovalSystem*    ApprovalSys   = GI->GetSubsystem<UVApprovalSystem>();
    UVQuestManager*      QuestMgr      = GI->GetSubsystem<UVQuestManager>();

    for (const TObjectPtr<UVRelationshipData>& Event : *EventsForTrigger)
    {
        if (!Event)
        {
            continue;
        }

        // ── Gate 1: Context filter ─────────────────────────────────────────────
        if (Event->ContextFilter != NAME_None && Event->ContextFilter != ContextID)
        {
            continue;
        }

        // ── Gate 2: Subject filter ─────────────────────────────────────────────
        // If the event specifies a subject, it must match the provided SubjectID.
        // NAME_None on the event = wildcard (applies to any subject).
        if (Event->SubjectCompanionID != NAME_None && Event->SubjectCompanionID != SubjectID)
        {
            continue;
        }

        // ── Gate 3: Object filter ──────────────────────────────────────────────
        if (Event->ObjectCompanionID != NAME_None && Event->ObjectCompanionID != ObjectID)
        {
            continue;
        }

        // ── Gate 4: bFireOncePerPlaythrough ────────────────────────────────────
        if (Event->bFireOncePerPlaythrough && Event->EventID != NAME_None)
        {
            if (FiredEventIDs.Contains(Event->EventID))
            {
                continue;
            }
        }

        // ── Gate 5: Approval tier ──────────────────────────────────────────────
        // Both companions must be at the required tier with the protagonist.
        // Skip check if approval system is not found (graceful degradation).
        if (ApprovalSys && Event->MinApprovalTier != EVApprovalTier::Guarded)
        {
            const FName ResolvedSubject = (Event->SubjectCompanionID != NAME_None) ? Event->SubjectCompanionID : SubjectID;
            const FName ResolvedObject  = (Event->ObjectCompanionID  != NAME_None) ? Event->ObjectCompanionID  : ObjectID;

            if (!ApprovalSys->IsAtLeastTier(ResolvedSubject, Event->MinApprovalTier) ||
                !ApprovalSys->IsAtLeastTier(ResolvedObject,  Event->MinApprovalTier))
            {
                continue;
            }
        }

        // ── Gate 6: Quest flag ─────────────────────────────────────────────────
        if (QuestMgr && Event->RequiredQuestFlag != NAME_None)
        {
            if (QuestMgr->GetFlag(Event->RequiredQuestFlag) == 0)
            {
                continue;
            }
        }

        // ── All gates passed — resolve actual companion IDs and apply delta ─────
        const FName ResolvedSubject = (Event->SubjectCompanionID != NAME_None) ? Event->SubjectCompanionID : SubjectID;
        const FName ResolvedObject  = (Event->ObjectCompanionID  != NAME_None) ? Event->ObjectCompanionID  : ObjectID;

        if (ResolvedSubject == NAME_None || ResolvedObject == NAME_None)
        {
            // Both wildcard AND no runtime IDs provided — nothing to apply.
            continue;
        }

        ApplyDelta(ResolvedSubject, ResolvedObject, Event->RelationshipValueDelta);

        if (Event->bBidirectional)
        {
            ApplyDelta(ResolvedObject, ResolvedSubject, Event->RelationshipValueDelta);
        }

        // Mark once-per-playthrough events as fired.
        if (Event->bFireOncePerPlaythrough && Event->EventID != NAME_None)
        {
            FiredEventIDs.Add(Event->EventID, 1);
        }
    }
}

bool UVCompanionRelationshipManager::HasEventFired(FName EventID) const
{
    if (EventID == NAME_None)
    {
        return false;
    }
    return FiredEventIDs.Contains(EventID);
}

// ── Save / Load ───────────────────────────────────────────────────────────────

void UVCompanionRelationshipManager::SaveToSaveData(TMap<FString, int32>& OutRelationshipValues,
                                                     TMap<FString, int32>& OutEventFlags) const
{
    // Write all non-zero relationship values.
    // Zero values are the default (Distant) and do not need to be persisted.
    OutRelationshipValues.Empty();
    for (const auto& Pair : RelationshipValues)
    {
        if (Pair.Value != 0)
        {
            OutRelationshipValues.Add(Pair.Key, Pair.Value);
        }
    }

    // Write fired event flags (key = EventID FName as string, value = 1).
    OutEventFlags.Empty();
    for (const auto& Pair : FiredEventIDs)
    {
        OutEventFlags.Add(Pair.Key.ToString(), Pair.Value);
    }
}

void UVCompanionRelationshipManager::RestoreFromSaveData(const TMap<FString, int32>& InRelationshipValues,
                                                          const TMap<FString, int32>& InEventFlags)
{
    // Restore relationship values exactly as saved.
    // No tier-change broadcasts on restore — the values are already the correct tier.
    RelationshipValues.Empty();
    for (const auto& Pair : InRelationshipValues)
    {
        if (Pair.Value != 0)
        {
            RelationshipValues.Add(Pair.Key, ClampValue(Pair.Value));
        }
    }

    // Restore fired event flags (convert FString keys back to FName).
    FiredEventIDs.Empty();
    for (const auto& Pair : InEventFlags)
    {
        FiredEventIDs.Add(FName(*Pair.Key), Pair.Value);
    }

    UE_LOG(LogTemp, Log, TEXT("VCompanionRelationshipManager: restored %d relationship values, %d fired events."),
        RelationshipValues.Num(), FiredEventIDs.Num());
}

void UVCompanionRelationshipManager::ResetAllRelationships()
{
    RelationshipValues.Empty();
    FiredEventIDs.Empty();

    UE_LOG(LogTemp, Log, TEXT("VCompanionRelationshipManager: all relationships reset (NG+)."));
}

// ── Private Helpers ───────────────────────────────────────────────────────────

FString UVCompanionRelationshipManager::MakeKey(FName SubjectID, FName ObjectID)
{
    // Pipe delimiter is not a valid character in FName strings, so no collision risk.
    return SubjectID.ToString() + TEXT("|") + ObjectID.ToString();
}

EVRelationshipTier UVCompanionRelationshipManager::ValueToTier(int32 Value)
{
    using namespace ValdruunConstants;

    // Negative values represent tension — always Distant regardless of magnitude.
    if (Value < 0)                                  return EVRelationshipTier::Distant;
    if (Value >= RelationshipValueBondedThreshold)  return EVRelationshipTier::Bonded;
    if (Value >= RelationshipValueCloseThreshold)   return EVRelationshipTier::Close;
    if (Value >= RelationshipValueCordialThreshold) return EVRelationshipTier::Cordial;
    return EVRelationshipTier::Distant;
}

int32 UVCompanionRelationshipManager::ClampValue(int32 Value)
{
    using namespace ValdruunConstants;
    return FMath::Clamp(Value, RelationshipValueMin, RelationshipValueMax);
}

void UVCompanionRelationshipManager::ApplyDelta(FName SubjectID, FName ObjectID, int32 Delta)
{
    if (Delta == 0)
    {
        // Zero delta: no change, no tier check needed.
        return;
    }

    const FString Key = MakeKey(SubjectID, ObjectID);

    // Get current value (default 0 for pairs with no stored entry).
    const int32 OldValue = RelationshipValues.FindRef(Key);
    const EVRelationshipTier OldTier = ValueToTier(OldValue);

    // Apply delta and clamp.
    const int32 NewValue = ClampValue(OldValue + Delta);

    // Store the new value. If it reaches 0 (back to Distant default), remove the entry
    // to keep the map clean — but only if it was already at the default, not if it
    // dipped to 0 from a negative value (which is a meaningful state).
    if (NewValue == 0 && !RelationshipValues.Contains(Key))
    {
        // No entry existed and result is still 0 — nothing to do.
        return;
    }

    RelationshipValues.FindOrAdd(Key) = NewValue;

    // Check for tier change and broadcast if so.
    const EVRelationshipTier NewTier = ValueToTier(NewValue);
    if (NewTier != OldTier)
    {
        // Broadcast via the direct BlueprintAssignable delegate first — this is
        // the primary path for Blueprint campfire managers binding on this subsystem.
        OnRelationshipTierChanged.Broadcast(SubjectID, ObjectID, NewTier);

        // Also broadcast via VGameEventDispatcher for C++ systems and legacy bindings.
        UGameInstance* GI = GetGameInstance();
        if (GI)
        {
            UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
            if (Dispatcher)
            {
                Dispatcher->BroadcastRelationshipTierChanged(SubjectID, ObjectID, NewTier);
            }
        }

        UE_LOG(LogTemp, Log,
            TEXT("VCompanionRelationshipManager: %s -> %s tier changed: %d (old) -> %d (new), value %d -> %d."),
            *SubjectID.ToString(), *ObjectID.ToString(),
            static_cast<uint8>(OldTier), static_cast<uint8>(NewTier),
            OldValue, NewValue);
    }
}
