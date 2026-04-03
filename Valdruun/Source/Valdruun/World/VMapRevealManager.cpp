#include "VMapRevealManager.h"
#include "VMapRegionData.h"
#include "VZoneManager.h"
#include "VZoneData.h"
#include "World/VWaystoneSubsystem.h"
#include "Quests/VQuestManager.h"
#include "Economy/VCurrencyManager.h"
#include "Save/VSaveManager.h"
#include "VGameConstants.h"

using namespace ValdruunConstants;


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVMapRevealManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // ── Build the region registry from the editor-assigned data assets ────
    // Every DA_MapRegion_* asset goes into RegionRegistry keyed by RegionID.
    for (const TObjectPtr<UVMapRegionData>& RegionAsset : AllMapRegionDataAssets)
    {
        if (!RegionAsset)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VMapRevealManager::Initialize  -  null entry in AllMapRegionDataAssets. "
                     "Check BP_VMapRevealManager class defaults."));
            continue;
        }

        if (RegionAsset->RegionID.IsNone())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VMapRevealManager::Initialize  -  region asset '%s' has RegionID = NAME_None. "
                     "Set a unique RegionID in the DataAsset or it will be skipped."),
                *RegionAsset->GetName());
            continue;
        }

        if (RegionRegistry.Contains(RegionAsset->RegionID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VMapRevealManager::Initialize  -  duplicate RegionID '%s' found in "
                     "AllMapRegionDataAssets. Only the first entry will be used."),
                *RegionAsset->RegionID.ToString());
            continue;
        }

        RegionRegistry.Add(RegionAsset->RegionID, RegionAsset);
    }

    UE_LOG(LogTemp, Log,
        TEXT("VMapRevealManager::Initialize  -  registered %d map regions."),
        RegionRegistry.Num());

    // ── Cache subsystem references ────────────────────────────────────────
    UGameInstance* GI = GetGameInstance();

    CachedWaystoneSubsystem = GI->GetSubsystem<UVWaystoneSubsystem>();
    if (!CachedWaystoneSubsystem.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::Initialize  -  VWaystoneSubsystem not found. "
                 "Beacon-triggered reveals will not fire automatically."));
    }

    CachedZoneManager = GI->GetSubsystem<UVZoneManager>();
    if (!CachedZoneManager.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::Initialize  -  VZoneManager not found. "
                 "Zone-visit partial reveals will not fire automatically."));
    }

    CachedQuestManager = GI->GetSubsystem<UVQuestManager>();
    if (!CachedQuestManager.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::Initialize  -  VQuestManager not found. "
                 "Explorer's Record and Seraphveil access checks may fail."));
    }

    CachedCurrencyManager = GI->GetSubsystem<UVCurrencyManager>();
    if (!CachedCurrencyManager.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::Initialize  -  VCurrencyManager not found. "
                 "Cartographer purchases will be blocked."));
    }

    CachedSaveManager = GI->GetSubsystem<UVSaveManager>();
    if (!CachedSaveManager.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::Initialize  -  VSaveManager not found. "
                 "Map reveal changes will not mark save dirty."));
    }

    // ── Bind to beacon unlock events (beacon → full reveal) ───────────────
    if (CachedWaystoneSubsystem.IsValid())
    {
        CachedWaystoneSubsystem->OnBeaconUnlocked.AddDynamic(
            this, &UVMapRevealManager::HandleBeaconUnlocked);
    }

    // ── Bind to zone transition events (zone visit → partial reveal) ──────
    if (CachedZoneManager.IsValid())
    {
        CachedZoneManager->OnZoneTransitioned.AddDynamic(
            this, &UVMapRevealManager::HandleZoneTransitioned);
    }
}

void UVMapRevealManager::Deinitialize()
{
    // Unbind all delegates to prevent callbacks into a dying subsystem.
    if (CachedWaystoneSubsystem.IsValid())
    {
        CachedWaystoneSubsystem->OnBeaconUnlocked.RemoveDynamic(
            this, &UVMapRevealManager::HandleBeaconUnlocked);
    }

    if (CachedZoneManager.IsValid())
    {
        CachedZoneManager->OnZoneTransitioned.RemoveDynamic(
            this, &UVMapRevealManager::HandleZoneTransitioned);
    }

    RegionRegistry.Empty();
    RegionRevealStates.Empty();
    PurchasedRegions.Empty();

    Super::Deinitialize();
}


// =============================================================================
// REVEAL STATE  -  PRIMARY API
// =============================================================================

EVMapRevealState UVMapRevealManager::GetRegionRevealState(FName RegionID) const
{
    // Regions not in the state map are implicitly Unrevealed.
    const EVMapRevealState* Found = RegionRevealStates.Find(RegionID);
    return Found ? *Found : EVMapRevealState::Unrevealed;
}

bool UVMapRevealManager::RevealRegion(FName RegionID, EVMapRevealState NewState)
{
    // ── Validate the region exists ────────────────────────────────────────
    const TObjectPtr<UVMapRegionData>* RegionPtr = RegionRegistry.Find(RegionID);
    if (!RegionPtr || !(*RegionPtr))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::RevealRegion  -  RegionID '%s' not found in registry. "
                 "Add the DA_MapRegion_* asset to AllMapRegionDataAssets in BP_VMapRevealManager."),
            *RegionID.ToString());
        return false;
    }

    const UVMapRegionData* RegionData = RegionPtr->Get();

    // ── Check Seraphveil lock before any state change ─────────────────────
    if (RegionData->bIsSeraphveilControlled && !IsSeraphveilAccessGranted(RegionData))
    {
        // Region is locked. Log at Verbose level  -  this is a normal condition
        // when beacons fire before the story unlocks Seraphveil access.
        UE_LOG(LogTemp, Verbose,
            TEXT("VMapRevealManager::RevealRegion  -  region '%s' is Seraphveil-controlled "
                 "and access has not been granted yet. Reveal blocked."),
            *RegionID.ToString());
        return false;
    }

    // ── Only upgrade  -  never downgrade a region's state ───────────────────
    const EVMapRevealState CurrentState = GetRegionRevealState(RegionID);
    if (NewState <= CurrentState)
    {
        // Already at this state or better  -  nothing to do.
        return false;
    }

    // ── Apply the state upgrade ───────────────────────────────────────────
    RegionRevealStates.Add(RegionID, NewState);

    // Mark the save as dirty so the next auto-save captures this reveal.
    if (CachedSaveManager.IsValid())
    {
        CachedSaveManager->MarkDirty();
    }

    // Notify map widget to update fog overlay and show/hide pins.
    OnRegionRevealChanged.Broadcast(RegionID, NewState);

    UE_LOG(LogTemp, Log,
        TEXT("VMapRevealManager::RevealRegion  -  '%s' upgraded to %s."),
        *RegionID.ToString(),
        NewState == EVMapRevealState::FullyRevealed ? TEXT("FullyRevealed") : TEXT("PartiallyRevealed"));

    return true;
}

void UVMapRevealManager::CheckSeraphveilAccess(FName RegionID)
{
    // Re-evaluate a Seraphveil-locked region after a story flag was written.
    // If access has been granted, partially reveal the region.
    const TObjectPtr<UVMapRegionData>* RegionPtr = RegionRegistry.Find(RegionID);
    if (!RegionPtr || !(*RegionPtr))
    {
        return;
    }

    const UVMapRegionData* RegionData = RegionPtr->Get();
    if (!RegionData->bIsSeraphveilControlled)
    {
        // Not Seraphveil-controlled  -  nothing to check here.
        return;
    }

    if (IsSeraphveilAccessGranted(RegionData))
    {
        // Access was just granted. Partially reveal at minimum; let other
        // systems (beacons, records) upgrade to FullyRevealed as normal.
        RevealRegion(RegionID, EVMapRevealState::PartiallyRevealed);
    }
}


// =============================================================================
// CARTOGRAPHER PURCHASE
// =============================================================================

bool UVMapRevealManager::PurchaseMapSection(FName RegionID)
{
    // ── Validate region ───────────────────────────────────────────────────
    const TObjectPtr<UVMapRegionData>* RegionPtr = RegionRegistry.Find(RegionID);
    if (!RegionPtr || !(*RegionPtr))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::PurchaseMapSection  -  RegionID '%s' not found."),
            *RegionID.ToString());
        return false;
    }

    const UVMapRegionData* RegionData = RegionPtr->Get();

    // ── Already fully revealed  -  no reason to pay ─────────────────────────
    if (GetRegionRevealState(RegionID) == EVMapRevealState::FullyRevealed)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::PurchaseMapSection  -  region '%s' is already FullyRevealed. "
                 "Cartographer UI should hide already-revealed sections."),
            *RegionID.ToString());
        return false;
    }

    // ── Seraphveil check ──────────────────────────────────────────────────
    if (RegionData->bIsSeraphveilControlled && !IsSeraphveilAccessGranted(RegionData))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::PurchaseMapSection  -  region '%s' is Seraphveil-locked. "
                 "Cannot purchase until story grants access."),
            *RegionID.ToString());
        return false;
    }

    // ── Check player has a registered inventory (CurrencyManager ready) ───
    if (!CachedCurrencyManager.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("VMapRevealManager::PurchaseMapSection  -  VCurrencyManager is not available. "
                 "Cannot process Cartographer purchase for region '%s'."),
            *RegionID.ToString());
        return false;
    }

    // ── Affordability check ───────────────────────────────────────────────
    const int32 Cost = RegionData->CartographerCost;
    if (Cost > 0 && !CachedCurrencyManager->CanAfford(Cost))
    {
        UE_LOG(LogTemp, Log,
            TEXT("VMapRevealManager::PurchaseMapSection  -  player cannot afford %d gold "
                 "for region '%s'."),
            Cost, *RegionID.ToString());
        return false;
    }

    // ── Spend gold ────────────────────────────────────────────────────────
    if (Cost > 0)
    {
        const bool bSpent = CachedCurrencyManager->SpendGold(Cost);
        if (!bSpent)
        {
            // SpendGold already logged a warning if it failed.
            return false;
        }
    }

    // ── Apply full reveal and record purchase ─────────────────────────────
    PurchasedRegions.Add(RegionID);
    RevealRegion(RegionID, EVMapRevealState::FullyRevealed);
    OnMapSectionPurchased.Broadcast(RegionID, Cost);

    UE_LOG(LogTemp, Log,
        TEXT("VMapRevealManager::PurchaseMapSection  -  purchased map section '%s' for %d gold."),
        *RegionID.ToString(), Cost);

    return true;
}

bool UVMapRevealManager::HasPurchasedMapSection(FName RegionID) const
{
    return PurchasedRegions.Contains(RegionID);
}

int32 UVMapRevealManager::GetCartographerCost(FName RegionID) const
{
    const TObjectPtr<UVMapRegionData>* RegionPtr = RegionRegistry.Find(RegionID);
    return (RegionPtr && (*RegionPtr)) ? (*RegionPtr)->CartographerCost : 0;
}


// =============================================================================
// EXPLORER'S RECORDS
// =============================================================================

void UVMapRevealManager::CheckAllExplorerRecords()
{
    // Requires VQuestManager to read flag state.
    if (!CachedQuestManager.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VMapRevealManager::CheckAllExplorerRecords  -  VQuestManager not available. "
                 "Explorer's Record flag checks skipped."));
        return;
    }

    // Iterate all registered regions and check quest flags.
    for (const TPair<FName, TObjectPtr<UVMapRegionData>>& Pair : RegionRegistry)
    {
        const UVMapRegionData* RegionData = Pair.Value.Get();
        if (!RegionData)
        {
            continue;
        }

        // Skip regions with no associated Explorer's Record flag.
        if (RegionData->RevealedByQuestFlag.IsNone())
        {
            continue;
        }

        // If the flag is set, fully reveal the region.
        if (CachedQuestManager->GetFlag(RegionData->RevealedByQuestFlag) != 0)
        {
            RevealRegion(Pair.Key, EVMapRevealState::FullyRevealed);
        }
    }
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVMapRevealManager::IsRegionFullyRevealed(FName RegionID) const
{
    return GetRegionRevealState(RegionID) == EVMapRevealState::FullyRevealed;
}

bool UVMapRevealManager::IsRegionAnyRevealed(FName RegionID) const
{
    return GetRegionRevealState(RegionID) != EVMapRevealState::Unrevealed;
}

bool UVMapRevealManager::IsRegionSeraphveilLocked(FName RegionID) const
{
    const TObjectPtr<UVMapRegionData>* RegionPtr = RegionRegistry.Find(RegionID);
    if (!RegionPtr || !(*RegionPtr))
    {
        return false;
    }

    const UVMapRegionData* RegionData = RegionPtr->Get();
    return RegionData->bIsSeraphveilControlled && !IsSeraphveilAccessGranted(RegionData);
}

TArray<FName> UVMapRevealManager::GetAllRevealedRegionIDs() const
{
    TArray<FName> Result;
    for (const TPair<FName, EVMapRevealState>& Pair : RegionRevealStates)
    {
        if (Pair.Value != EVMapRevealState::Unrevealed)
        {
            Result.Add(Pair.Key);
        }
    }
    return Result;
}

UVMapRegionData* UVMapRevealManager::GetRegionData(FName RegionID) const
{
    const TObjectPtr<UVMapRegionData>* RegionPtr = RegionRegistry.Find(RegionID);
    return (RegionPtr && (*RegionPtr)) ? RegionPtr->Get() : nullptr;
}

int32 UVMapRevealManager::GetFullyRevealedCount() const
{
    int32 Count = 0;
    for (const TPair<FName, EVMapRevealState>& Pair : RegionRevealStates)
    {
        if (Pair.Value == EVMapRevealState::FullyRevealed)
        {
            ++Count;
        }
    }
    return Count;
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVMapRevealManager::GetRevealDataForSave(TMap<FName, uint8>& OutStates,
                                               TArray<FName>& OutPurchased) const
{
    // Serialize EVMapRevealState as uint8  -  Blueprint-serializable and forward-compatible.
    OutStates.Empty();
    for (const TPair<FName, EVMapRevealState>& Pair : RegionRevealStates)
    {
        OutStates.Add(Pair.Key, static_cast<uint8>(Pair.Value));
    }

    // Copy purchased region IDs.
    OutPurchased = PurchasedRegions.Array();
}

void UVMapRevealManager::RestoreFromSaveData(const TMap<FName, uint8>& SavedStates,
                                              const TArray<FName>& SavedPurchased)
{
    // Clear current runtime state before restoring.
    RegionRevealStates.Empty();
    PurchasedRegions.Empty();

    // Restore reveal states  -  cast uint8 back to EVMapRevealState.
    // Clamp to valid enum range to guard against corrupted save data.
    for (const TPair<FName, uint8>& Pair : SavedStates)
    {
        const uint8 MaxStateValue = static_cast<uint8>(EVMapRevealState::FullyRevealed);
        const uint8 ClampedValue  = FMath::Clamp(Pair.Value, uint8(0), MaxStateValue);
        RegionRevealStates.Add(Pair.Key, static_cast<EVMapRevealState>(ClampedValue));
    }

    // Restore purchased set.
    for (const FName& PurchasedID : SavedPurchased)
    {
        PurchasedRegions.Add(PurchasedID);
    }

    // Re-check Explorer's Records in case flags were set before this session.
    // This handles the edge case where a player saves mid-quest, quits, then reloads.
    CheckAllExplorerRecords();

    UE_LOG(LogTemp, Log,
        TEXT("VMapRevealManager::RestoreFromSaveData  -  restored %d region states, "
             "%d purchased sections."),
        RegionRevealStates.Num(), PurchasedRegions.Num());
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVMapRevealManager::HandleBeaconUnlocked(FName BeaconID)
{
    // A Ley Beacon was activated  -  find the region whose RevealedByBeaconID matches
    // and upgrade it to FullyRevealed.
    for (const TPair<FName, TObjectPtr<UVMapRegionData>>& Pair : RegionRegistry)
    {
        const UVMapRegionData* RegionData = Pair.Value.Get();
        if (RegionData && RegionData->RevealedByBeaconID == BeaconID)
        {
            RevealRegion(Pair.Key, EVMapRevealState::FullyRevealed);
            // Each beacon maps to exactly one region  -  stop after the first match.
            return;
        }
    }

    // Verbose log: some beacons (dungeon checkpoints) may not map to a region.
    UE_LOG(LogTemp, Verbose,
        TEXT("VMapRevealManager::HandleBeaconUnlocked  -  no region maps to BeaconID '%s'. "
             "This is normal for dungeon beacons that only unlock fast travel, not map sections."),
        *BeaconID.ToString());
}

void UVMapRevealManager::HandleZoneTransitioned(FName PreviousZoneID,
                                                 FName NewZoneID,
                                                 UVZoneData* NewZoneData)
{
    // A zone transition occurred  -  find all regions that list NewZoneID in their
    // RevealedByZoneVisit array and partially reveal them.
    for (const TPair<FName, TObjectPtr<UVMapRegionData>>& Pair : RegionRegistry)
    {
        const UVMapRegionData* RegionData = Pair.Value.Get();
        if (RegionData && RegionData->RevealedByZoneVisit.Contains(NewZoneID))
        {
            RevealRegion(Pair.Key, EVMapRevealState::PartiallyRevealed);
            // Do NOT return  -  multiple regions can map to the same zone.
        }
    }
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

bool UVMapRevealManager::IsSeraphveilAccessGranted(const UVMapRegionData* RegionData) const
{
    // A Seraphveil-controlled region is unlocked when the story flag
    // "SeraphveilAccess_<RegionID>" is set to any non-zero value in VQuestManager.
    if (!CachedQuestManager.IsValid())
    {
        // Fail-closed  -  if we can't read flags, keep the region locked.
        return false;
    }

    // Build the flag name: "SeraphveilAccess_Firstaria", etc.
    const FName AccessFlag = FName(*FString::Printf(TEXT("SeraphveilAccess_%s"),
                                                     *RegionData->RegionID.ToString()));
    return CachedQuestManager->GetFlag(AccessFlag) != 0;
}
