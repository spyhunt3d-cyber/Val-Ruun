#include "VNPCScheduleExceptionSystem.h"

#include "Engine/GameInstance.h"


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVNPCScheduleExceptionSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // No delegate bindings required — this subsystem is a passive registry.
    // VNPCScheduleExecutor queries it directly; VPostBossWorldState calls
    // ApplyExceptionSet to populate it.

    UE_LOG(LogTemp, Log,
           TEXT("[VNPCScheduleExceptionSystem] Initialized. Ready to accept exception sets."));
}

void UVNPCScheduleExceptionSystem::Deinitialize()
{
    // Clear all active exceptions on subsystem shutdown.
    // Exception state is transient — not persisted across sessions.
    ActiveExceptions.Empty();

    UE_LOG(LogTemp, Log,
           TEXT("[VNPCScheduleExceptionSystem] Deinitialized. All exception sets cleared."));

    Super::Deinitialize();
}


// =============================================================================
// MUTATION
// =============================================================================

void UVNPCScheduleExceptionSystem::ApplyExceptionSet(
    FName ExceptionSetID,
    FName ZoneID,
    const TArray<FVScheduleException>& Exceptions)
{
    // Guard: reject empty exception set ID.
    if (ExceptionSetID == NAME_None)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[VNPCScheduleExceptionSystem] ApplyExceptionSet: "
                    "ExceptionSetID is NAME_None. Ignoring call."));
        return;
    }

    // Overwrite any existing set with the same ID (idempotent re-application).
    const bool bAlreadyExisted = ActiveExceptions.Contains(ExceptionSetID);
    ActiveExceptions.Add(ExceptionSetID, Exceptions);

    UE_LOG(LogTemp, Log,
           TEXT("[VNPCScheduleExceptionSystem] ApplyExceptionSet: "
                "Applied exception set '%s' to zone '%s' with %d entries. "
                "(Overwrote existing: %s)"),
           *ExceptionSetID.ToString(),
           *ZoneID.ToString(),
           Exceptions.Num(),
           bAlreadyExisted ? TEXT("yes") : TEXT("no"));

    // Notify VNPCScheduleExecutor and Blueprint so NPCs can be re-dispatched
    // immediately rather than waiting for the next timezone change.
    OnExceptionApplied.Broadcast(ExceptionSetID, ZoneID);
}

void UVNPCScheduleExceptionSystem::ClearExceptionSet(FName ExceptionSetID)
{
    if (!ActiveExceptions.Contains(ExceptionSetID))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("[VNPCScheduleExceptionSystem] ClearExceptionSet: "
                    "Exception set '%s' is not currently active. Nothing to clear."),
               *ExceptionSetID.ToString());
        return;
    }

    ActiveExceptions.Remove(ExceptionSetID);

    UE_LOG(LogTemp, Log,
           TEXT("[VNPCScheduleExceptionSystem] ClearExceptionSet: "
                "Removed exception set '%s'. Affected NPCs will return to "
                "normal schedule on next timezone refresh."),
           *ExceptionSetID.ToString());

    OnExceptionCleared.Broadcast(ExceptionSetID);
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVNPCScheduleExceptionSystem::IsExceptionSetActive(FName ExceptionSetID) const
{
    return ActiveExceptions.Contains(ExceptionSetID);
}

TArray<FVScheduleException> UVNPCScheduleExceptionSystem::GetExceptionsForNPC(FName NPCID) const
{
    TArray<FVScheduleException> Result;

    if (NPCID == NAME_None)
    {
        return Result;
    }

    // Iterate all active exception sets and collect entries matching this NPC ID.
    for (const TPair<FName, TArray<FVScheduleException>>& SetPair : ActiveExceptions)
    {
        for (const FVScheduleException& Exception : SetPair.Value)
        {
            if (Exception.NPCID == NPCID)
            {
                Result.Add(Exception);
            }
        }
    }

    return Result;
}

bool UVNPCScheduleExceptionSystem::IsNPCHidden(FName NPCID) const
{
    // Iterate exceptions for this NPC and return true on the first HideNPC match.
    // This is the hot path called by VNPCScheduleExecutor per NPC per dispatch.
    const TArray<FVScheduleException> Exceptions = GetExceptionsForNPC(NPCID);

    for (const FVScheduleException& Exception : Exceptions)
    {
        if (Exception.ExceptionType == EVScheduleExceptionType::HideNPC)
        {
            return true;
        }
    }

    return false;
}
