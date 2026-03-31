#include "VCompanionManager.h"
#include "VGameConstants.h"
#include "VTypes.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCompanionManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    RecruitedCompanions.Empty();
    ActiveParty.Empty();

    UE_LOG(LogTemp, Log,
        TEXT("UVCompanionManager: Initialized. Roster empty. "
             "VSaveManager will restore saved companions on load."));
}


// =============================================================================
// RECRUITMENT
// =============================================================================

bool UVCompanionManager::RecruitCompanion(FName CompanionID)
{
    if (CompanionID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCompanionManager::RecruitCompanion — CompanionID is None. Ignoring."));
        return false;
    }

    // No-op if already on the roster.
    if (IsRecruited(CompanionID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCompanionManager::RecruitCompanion — '%s' is already recruited."),
            *CompanionID.ToString());
        return false;
    }

    RecruitedCompanions.Add(CompanionID);

    UE_LOG(LogTemp, Log,
        TEXT("UVCompanionManager: '%s' recruited. Roster now has %d companion(s)."),
        *CompanionID.ToString(), RecruitedCompanions.Num());

    OnCompanionRecruited.Broadcast(CompanionID);
    return true;
}

bool UVCompanionManager::IsRecruited(FName CompanionID) const
{
    return RecruitedCompanions.Contains(CompanionID);
}

TArray<FName> UVCompanionManager::GetAllRecruitedCompanions() const
{
    return RecruitedCompanions.Array();
}


// =============================================================================
// PARTY MANAGEMENT
// =============================================================================

bool UVCompanionManager::AddToParty(FName CompanionID)
{
    if (CompanionID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCompanionManager::AddToParty — CompanionID is None. Ignoring."));
        return false;
    }

    // Must be on the roster before joining the party.
    if (!IsRecruited(CompanionID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionManager::AddToParty — '%s' is not recruited. Recruit first."),
            *CompanionID.ToString());
        return false;
    }

    // No-op if already in the party.
    if (IsInParty(CompanionID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCompanionManager::AddToParty — '%s' is already in the active party."),
            *CompanionID.ToString());
        return false;
    }

    // Enforce the max 2 companion party limit (not counting the protagonist).
    if (IsPartyFull())
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVCompanionManager::AddToParty — Party is full (%d / %d companions). "
                 "Remove a companion before adding '%s'."),
            ActiveParty.Num(),
            ValdruunConstants::MaxActiveCompanions,
            *CompanionID.ToString());
        return false;
    }

    ActiveParty.Add(CompanionID);

    UE_LOG(LogTemp, Log,
        TEXT("UVCompanionManager: '%s' added to active party (%d / %d companion slots filled)."),
        *CompanionID.ToString(),
        ActiveParty.Num(),
        ValdruunConstants::MaxActiveCompanions);

    OnPartyChanged.Broadcast();
    return true;
}

void UVCompanionManager::RemoveFromParty(FName CompanionID)
{
    if (!IsInParty(CompanionID))
    {
        // Not in party — nothing to do. This is a silent no-op.
        return;
    }

    ActiveParty.Remove(CompanionID);

    UE_LOG(LogTemp, Log,
        TEXT("UVCompanionManager: '%s' removed from active party. "
             "They are now on the bench."),
        *CompanionID.ToString());

    OnPartyChanged.Broadcast();
}

bool UVCompanionManager::IsInParty(FName CompanionID) const
{
    return ActiveParty.Contains(CompanionID);
}

bool UVCompanionManager::IsOnBench(FName CompanionID) const
{
    // A companion is on the bench if they are recruited but NOT in the active party.
    return IsRecruited(CompanionID) && !IsInParty(CompanionID);
}

TArray<FName> UVCompanionManager::GetActiveParty() const
{
    return ActiveParty;
}

TArray<FName> UVCompanionManager::GetBenchedCompanions() const
{
    TArray<FName> Benched;

    for (const FName& CompanionID : RecruitedCompanions)
    {
        if (!IsInParty(CompanionID))
        {
            Benched.Add(CompanionID);
        }
    }

    return Benched;
}

bool UVCompanionManager::IsPartyFull() const
{
    return ActiveParty.Num() >= ValdruunConstants::MaxActiveCompanions;
}

int32 UVCompanionManager::GetActivePartyCount() const
{
    return ActiveParty.Num();
}


// =============================================================================
// XP DISTRIBUTION
// =============================================================================

void UVCompanionManager::GrantXPToAll(float BaseXP)
{
    if (BaseXP <= 0.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionManager::GrantXPToAll — BaseXP must be > 0. Got %.1f. Ignoring."),
            BaseXP);
        return;
    }

    // Active companions receive the full XP amount.
    for (const FName& CompanionID : ActiveParty)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCompanionManager: Granting %.1f XP (full) to active companion '%s'."),
            BaseXP, *CompanionID.ToString());

        OnCompanionXPGranted.Broadcast(CompanionID, BaseXP);
    }

    // Benched companions receive BenchXPMultiplier (0.5) of the base amount.
    // This keeps benched companions viable without giving them equal progression
    // to active party members. GDD § 5.1: "Benched companions: 50% XP."
    const float BenchXP = BaseXP * ValdruunConstants::BenchXPMultiplier;

    for (const FName& CompanionID : RecruitedCompanions)
    {
        if (!IsInParty(CompanionID))
        {
            UE_LOG(LogTemp, Verbose,
                TEXT("UVCompanionManager: Granting %.1f XP (bench rate) to benched companion '%s'."),
                BenchXP, *CompanionID.ToString());

            OnCompanionXPGranted.Broadcast(CompanionID, BenchXP);
        }
    }
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVCompanionManager::RestoreFromSaveData(const TArray<FName>& SavedRecruited,
                                             const TArray<FName>& SavedActiveParty)
{
    RecruitedCompanions.Empty();
    ActiveParty.Empty();

    // Restore the full roster first.
    for (const FName& CompanionID : SavedRecruited)
    {
        if (!CompanionID.IsNone())
        {
            RecruitedCompanions.Add(CompanionID);
        }
    }

    // Restore active party, but validate against the roster — a companion can only
    // be in the party if they are on the roster. Clamp to max party size.
    for (const FName& CompanionID : SavedActiveParty)
    {
        if (CompanionID.IsNone())
        {
            continue;
        }

        if (!IsRecruited(CompanionID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCompanionManager::RestoreFromSaveData — '%s' was in active party "
                     "but is not on the roster. Skipping."),
                *CompanionID.ToString());
            continue;
        }

        if (ActiveParty.Num() >= ValdruunConstants::MaxActiveCompanions)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCompanionManager::RestoreFromSaveData — Saved party exceeds max (%d). "
                     "Stopping at %d. Save file may be corrupt."),
                ValdruunConstants::MaxActiveCompanions,
                ActiveParty.Num());
            break;
        }

        ActiveParty.Add(CompanionID);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVCompanionManager: Restored %d recruited companion(s), "
             "%d in active party."),
        RecruitedCompanions.Num(), ActiveParty.Num());
}
