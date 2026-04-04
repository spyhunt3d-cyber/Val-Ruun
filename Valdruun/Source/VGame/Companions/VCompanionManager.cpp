#include "VCompanionManager.h"
#include "Companions/VCompanionDisplayData.h"
#include "VGameConstants.h"
#include "VTypes.h"

// VOverworldFollowSubsystem  -  RefreshCompanionSlots() is called whenever the
// active party changes so the trail system immediately picks up new assignments.
#include "World/VOverworldFollowSubsystem.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCompanionManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    RecruitedCompanions.Empty();
    ActiveParty.Empty();

    // Hard-coded companion class assignments (matches GDD party roster)
    CompanionClassMap.Add(VCompanionIDs::Keth,    EVClassType::Voidtracker);
    CompanionClassMap.Add(VCompanionIDs::Seriva,  EVClassType::Mirrorclad);
    CompanionClassMap.Add(VCompanionIDs::Voss,    EVClassType::Gravewarden);
    CompanionClassMap.Add(VCompanionIDs::Sylara,  EVClassType::Loomcaster);
    CompanionClassMap.Add(VCompanionIDs::Cassin,  EVClassType::Veilthread);
    CompanionClassMap.Add(VCompanionIDs::Talvara, EVClassType::BloodriteHealer);
    CompanionClassMap.Add(VCompanionIDs::Essa,    EVClassType::Stormcaller);
    CompanionClassMap.Add(VCompanionIDs::Davan,   EVClassType::Ruinedge);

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
            TEXT("UVCompanionManager::RecruitCompanion  -  CompanionID is None. Ignoring."));
        return false;
    }

    // No-op if already on the roster.
    if (IsRecruited(CompanionID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCompanionManager::RecruitCompanion  -  '%s' is already recruited."),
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
            TEXT("UVCompanionManager::AddToParty  -  CompanionID is None. Ignoring."));
        return false;
    }

    // Must be on the roster before joining the party.
    if (!IsRecruited(CompanionID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionManager::AddToParty  -  '%s' is not recruited. Recruit first."),
            *CompanionID.ToString());
        return false;
    }

    // No-op if already in the party.
    if (IsInParty(CompanionID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCompanionManager::AddToParty  -  '%s' is already in the active party."),
            *CompanionID.ToString());
        return false;
    }

    // Enforce the max 3 companion party limit (not counting the protagonist).
    if (IsPartyFull())
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVCompanionManager::AddToParty  -  Party is full (%d / %d companions). "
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

    // Notify the trail subsystem so it can map the new companion actor to the
    // correct breadcrumb slot immediately (Phase 15B).
    if (UVOverworldFollowSubsystem* Trail = GetGameInstance()
            ? GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>()
            : nullptr)
    {
        Trail->RefreshCompanionSlots();
    }

    return true;
}

void UVCompanionManager::RemoveFromParty(FName CompanionID)
{
    if (!IsInParty(CompanionID))
    {
        // Not in party  -  nothing to do. This is a silent no-op.
        return;
    }

    ActiveParty.Remove(CompanionID);

    UE_LOG(LogTemp, Log,
        TEXT("UVCompanionManager: '%s' removed from active party. "
             "They are now on the bench."),
        *CompanionID.ToString());

    OnPartyChanged.Broadcast();

    // Re-sync trail slot assignments after a companion leaves the party.
    if (UVOverworldFollowSubsystem* Trail = GetGameInstance()
            ? GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>()
            : nullptr)
    {
        Trail->RefreshCompanionSlots();
    }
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

bool UVCompanionManager::IsCompanionActive(FName CompanionID) const
{
    // A companion is "active" if and only if they are in the current active party.
    // This method exists as a semantically clearer alternative to IsInParty()
    // for external callers (e.g. VPetFollowerSubsystem selecting dialogue speakers).
    return ActiveParty.Contains(CompanionID);
}


// =============================================================================
// XP DISTRIBUTION
// =============================================================================

void UVCompanionManager::GrantXPToAll(float BaseXP)
{
    if (BaseXP <= 0.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionManager::GrantXPToAll  -  BaseXP must be > 0. Got %.1f. Ignoring."),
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

    // Benched companions receive BenchXPMultiplier (1.0) of the base amount —
    // the same as active party members. This means any companion can be swapped in
    // at any time without a level gap penalty. GDD § 5.1 (updated): bench XP = 100%.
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

    // Restore active party, but validate against the roster  -  a companion can only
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
                TEXT("UVCompanionManager::RestoreFromSaveData  -  '%s' was in active party "
                     "but is not on the roster. Skipping."),
                *CompanionID.ToString());
            continue;
        }

        if (ActiveParty.Num() >= ValdruunConstants::MaxActiveCompanions)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCompanionManager::RestoreFromSaveData  -  Saved party exceeds max (%d). "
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


// =============================================================================
// DISPLAY DATA (Phase 19  -  Party Swap Screen)
// =============================================================================

EVClassType UVCompanionManager::GetCompanionClass(FName CompanionID) const
{
    const EVClassType* Found = CompanionClassMap.Find(CompanionID);
    if (!Found)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionManager::GetCompanionClass  -  No class mapping for '%s'. "
                 "Assign all entries in BP_VCompanionManager::CompanionClassMap."),
            *CompanionID.ToString());
        return EVClassType::Ruinedge;
    }
    return *Found;
}


UVCompanionDisplayData* UVCompanionManager::GetCompanionDisplayData(FName CompanionID) const
{
    // Look up the display data asset in the editor-assigned map.
    const TObjectPtr<UVCompanionDisplayData>* Found = CompanionDisplayDataAssets.Find(CompanionID);
    if (!Found || !IsValid(*Found))
    {
        // Not an error during development when assets aren't assigned yet.
        // At shipping, all 8 entries must be present  -  log at Warning level.
        UE_LOG(LogTemp, Warning,
            TEXT("UVCompanionManager::GetCompanionDisplayData  -  No display data found for '%s'. "
                 "Assign all 8 UVCompanionDisplayData assets in BP_VCompanionManager::CompanionDisplayDataAssets."),
            *CompanionID.ToString());
        return nullptr;
    }

    return Found->Get();
}
