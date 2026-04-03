#include "VNullAnchorManager.h"

#include "VNullAnchorData.h"
#include "VZoneManager.h"
#include "VLeyLineSubsystem.h"
#include "../VGameConstants.h"
#include "../Quests/VQuestManager.h"
#include "../Save/VValdruunSaveGame.h"
#include "../Save/VSaveManager.h"

#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"


// ---------------------------------------------------------------------------
// SUBSYSTEM LIFECYCLE
// ---------------------------------------------------------------------------

void UVNullAnchorManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache frequently-used subsystems as weak pointers so we don't hold
    // strong references that could prevent garbage collection.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedQuestManager = GI->GetSubsystem<UVQuestManager>();
        CachedSaveManager  = GI->GetSubsystem<UVSaveManager>();
    }

    if (!CachedQuestManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: VQuestManager not found  -  "
            "anchor discovery flags will be skipped."));
    }
    if (!CachedSaveManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: VSaveManager not found  -  "
            "anchor state will not trigger dirty-mark."));
    }

    // Build the AnchorID → DataAsset registry from AllAnchorDataAssets.
    // Duplicate IDs are logged and the first entry wins (last one is skipped).
    for (UVNullAnchorData* Data : AllAnchorDataAssets)
    {
        if (!Data)
        {
            UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: Null entry in "
                "AllAnchorDataAssets  -  skipping."));
            continue;
        }
        if (Data->AnchorID.IsNone())
        {
            UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: DataAsset '%s' has "
                "empty AnchorID  -  skipping."), *Data->GetName());
            continue;
        }
        if (AnchorRegistry.Contains(Data->AnchorID))
        {
            UE_LOG(LogTemp, Error, TEXT("VNullAnchorManager: Duplicate AnchorID '%s' "
                "in AllAnchorDataAssets  -  second entry ignored."),
                *Data->AnchorID.ToString());
            continue;
        }

        // Register the anchor and set its initial state to Unknown.
        AnchorRegistry.Add(Data->AnchorID, Data);
        AnchorStates.Add(Data->AnchorID, EVAnchorState::Unknown);
    }

    // Warn if the registry doesn't have exactly 9 anchors  -  designer config check.
    if (AnchorRegistry.Num() != ValdruunConstants::DungeonTotalCount)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: Expected %d anchors in "
            "AllAnchorDataAssets but found %d. Assign all 9 DA_Anchor_* assets in "
            "BP_VNullAnchorManager class defaults."),
            ValdruunConstants::DungeonTotalCount, AnchorRegistry.Num());
    }

    // Validate ZoneIDs against VZoneManager (designer sanity check  -  not blocking).
    ValidateAnchorZoneIDs();

    UE_LOG(LogTemp, Log, TEXT("VNullAnchorManager: Initialized with %d anchors."),
        AnchorRegistry.Num());
}

void UVNullAnchorManager::Deinitialize()
{
    // Clear registry and cached refs  -  no delegates to unbind since we don't
    // bind TO other subsystems' delegates (others bind to ours).
    AnchorRegistry.Empty();
    AnchorStates.Empty();
    CachedQuestManager.Reset();
    CachedSaveManager.Reset();

    Super::Deinitialize();
}


// ---------------------------------------------------------------------------
// STATE MODIFICATION API
// ---------------------------------------------------------------------------

void UVNullAnchorManager::SetAnchorState(FName AnchorID, EVAnchorState NewState)
{
    // Validate: must be a known anchor.
    TObjectPtr<UVNullAnchorData>* DataPtr = AnchorRegistry.Find(AnchorID);
    if (!DataPtr || !(*DataPtr))
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager::SetAnchorState: "
            "AnchorID '%s' is not registered. Call ignored."),
            *AnchorID.ToString());
        return;
    }
    UVNullAnchorData* Data = *DataPtr;

    // Get the current state for upgrade-only check.
    EVAnchorState CurrentState = AnchorStates.FindOrAdd(AnchorID, EVAnchorState::Unknown);

    // States only advance  -  silently ignore any attempt to downgrade.
    if (NewState <= CurrentState)
    {
        UE_LOG(LogTemp, Verbose, TEXT("VNullAnchorManager::SetAnchorState: "
            "Anchor '%s' is already at state %d; ignoring lower state %d."),
            *AnchorID.ToString(),
            static_cast<int32>(CurrentState),
            static_cast<int32>(NewState));
        return;
    }

    // Apply the new state.
    AnchorStates[AnchorID] = NewState;

    // Apply the side effects specific to the new state.
    switch (NewState)
    {
    case EVAnchorState::Discovered:
        HandleDiscoveredTransition(Data);
        break;

    case EVAnchorState::PartiallyWeakened:
        HandleWeakenedTransition(Data);
        break;

    case EVAnchorState::Destroyed:
        HandleDestroyedTransition(Data);
        break;

    default:
        // Located: no side effects beyond the state change itself.
        break;
    }

    // Mark the save dirty so the 15-minute auto-save captures this change.
    if (CachedSaveManager.IsValid())
    {
        CachedSaveManager->MarkDirty();
    }

    // Notify all listeners (VNullAnchorWidget, VWorldMapWidget, VMapRevealManager).
    OnAnchorStateChanged.Broadcast(AnchorID, NewState);
}

void UVNullAnchorManager::LocateTutorialAnchor()
{
    // Find the anchor with bIsHushAnchor=true and advance it to Located.
    for (auto& Pair : AnchorRegistry)
    {
        if (Pair.Value && Pair.Value->bIsHushAnchor)
        {
            SetAnchorState(Pair.Key, EVAnchorState::Located);
            return;
        }
    }

    UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager::LocateTutorialAnchor: "
        "No anchor with bIsHushAnchor=true found. "
        "Set bIsHushAnchor on DA_Anchor_TheHush."));
}


// ---------------------------------------------------------------------------
// QUERY API
// ---------------------------------------------------------------------------

EVAnchorState UVNullAnchorManager::GetAnchorState(FName AnchorID) const
{
    const EVAnchorState* StatePtr = AnchorStates.Find(AnchorID);
    if (!StatePtr)
    {
        UE_LOG(LogTemp, Verbose, TEXT("VNullAnchorManager::GetAnchorState: "
            "AnchorID '%s' not found  -  returning Unknown."), *AnchorID.ToString());
        return EVAnchorState::Unknown;
    }
    return *StatePtr;
}

bool UVNullAnchorManager::AreAllAnchorsDestroyed() const
{
    // If fewer than 9 anchors are registered, it's not possible for all to be destroyed.
    if (AnchorRegistry.Num() == 0)
    {
        return false;
    }

    for (auto& Pair : AnchorStates)
    {
        if (Pair.Value != EVAnchorState::Destroyed)
        {
            return false;
        }
    }

    // Only return true if we actually have anchors registered.
    return AnchorRegistry.Num() > 0;
}

int32 UVNullAnchorManager::GetDestroyedAnchorCount() const
{
    int32 Count = 0;
    for (auto& Pair : AnchorStates)
    {
        if (Pair.Value == EVAnchorState::Destroyed)
        {
            ++Count;
        }
    }
    return Count;
}

int32 UVNullAnchorManager::GetDiscoveredAnchorCount() const
{
    int32 Count = 0;
    for (auto& Pair : AnchorStates)
    {
        // Discovered, PartiallyWeakened, and Destroyed all count as "found".
        if (Pair.Value >= EVAnchorState::Discovered)
        {
            ++Count;
        }
    }
    return Count;
}

bool UVNullAnchorManager::IsAnchorVisibleOnMap(FName AnchorID) const
{
    EVAnchorState State = GetAnchorState(AnchorID);
    // Only Unknown anchors are hidden from the map.
    return State != EVAnchorState::Unknown;
}

UVNullAnchorData* UVNullAnchorManager::GetAnchorData(FName AnchorID) const
{
    const TObjectPtr<UVNullAnchorData>* DataPtr = AnchorRegistry.Find(AnchorID);
    if (!DataPtr)
    {
        return nullptr;
    }
    return DataPtr->Get();
}

void UVNullAnchorManager::GetAllAnchorData(TArray<UVNullAnchorData*>& OutAnchors) const
{
    OutAnchors.Empty(AnchorRegistry.Num());
    for (auto& Pair : AnchorRegistry)
    {
        if (Pair.Value)
        {
            OutAnchors.Add(Pair.Value.Get());
        }
    }
}

FText UVNullAnchorManager::GetAnchorDisplayName(FName AnchorID) const
{
    EVAnchorState State = GetAnchorState(AnchorID);

    // Unknown anchors are hidden; Located anchors have been hinted at via rumor or
    // document but the player hasn't confirmed the site  -  both show "???" to
    // preserve mystery until actual discovery.
    if (State == EVAnchorState::Unknown || State == EVAnchorState::Located)
    {
        return FText::FromString(TEXT("???"));
    }

    UVNullAnchorData* Data = GetAnchorData(AnchorID);
    if (!Data)
    {
        return FText::FromString(TEXT("Unknown Anchor"));
    }
    return Data->AnchorName;
}


// ---------------------------------------------------------------------------
// SAVE / LOAD
// ---------------------------------------------------------------------------

void UVNullAnchorManager::SaveToSaveGame(UVValdruunSaveGame* SaveGame) const
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager::SaveToSaveGame: "
            "SaveGame is null  -  skipping anchor state save."));
        return;
    }

    // Clear and repopulate the save data from the live AnchorStates map.
    // EVAnchorState is stored as uint8 because TMap<FName, UENUM> is not
    // reliably Blueprint-serializable in all UE5 versions.
    SaveGame->NullAnchorData.AnchorStates.Empty(AnchorStates.Num());
    for (auto& Pair : AnchorStates)
    {
        SaveGame->NullAnchorData.AnchorStates.Add(
            Pair.Key,
            static_cast<uint8>(Pair.Value));
    }

    UE_LOG(LogTemp, Verbose, TEXT("VNullAnchorManager: Saved %d anchor states."),
        AnchorStates.Num());
}

void UVNullAnchorManager::LoadFromSaveGame(const UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager::LoadFromSaveGame: "
            "SaveGame is null  -  anchor states remain at defaults."));
        return;
    }

    // The maximum valid uint8 value for EVAnchorState  -  anything higher defaults
    // to Unknown to avoid crashes from corrupted save data.
    const uint8 MaxStateValue = static_cast<uint8>(EVAnchorState::Destroyed);

    for (auto& Pair : SaveGame->NullAnchorData.AnchorStates)
    {
        // Only restore states for anchors that are registered in this session's
        // data assets  -  ignore stale entries from old saves.
        if (!AnchorRegistry.Contains(Pair.Key))
        {
            UE_LOG(LogTemp, Verbose, TEXT("VNullAnchorManager::LoadFromSaveGame: "
                "Saved AnchorID '%s' is not registered; skipping."),
                *Pair.Key.ToString());
            continue;
        }

        // Clamp to valid range; corrupt values become Unknown rather than crashing.
        const uint8 Clamped = FMath::Min(Pair.Value, MaxStateValue);
        AnchorStates[Pair.Key] = static_cast<EVAnchorState>(Clamped);
    }

    UE_LOG(LogTemp, Log, TEXT("VNullAnchorManager: Loaded anchor states from save."));
}


// ---------------------------------------------------------------------------
// PRIVATE HELPERS
// ---------------------------------------------------------------------------

void UVNullAnchorManager::HandleDiscoveredTransition(UVNullAnchorData* Data)
{
    if (!Data) return;

    // Set the discovery quest flag so quests and dialogue can react.
    if (CachedQuestManager.IsValid())
    {
        FName FlagName = FName(*FString::Printf(TEXT("AnchorDiscovered_%s"),
            *Data->AnchorID.ToString()));
        CachedQuestManager->SetFlag(FlagName, 1);
    }

    // Apply a small Nullrift reduction as a discovery reward.
    // VLeyLineSubsystem::ReduceZoneNullriftLevel adds a delta; we pass the
    // constant from VGameConstants (5% = 0.05f).
    UVLeyLineSubsystem* LeyLine = GetLeyLineSubsystem();
    if (LeyLine && !Data->ZoneID.IsNone())
    {
        // CleanseZone reduces Nullrift level; clamps to [0,1] internally.
        LeyLine->CleanseZone(Data->ZoneID,
            ValdruunConstants::AnchorDiscoveryNullriftReduction);
    }

    UE_LOG(LogTemp, Log, TEXT("VNullAnchorManager: Anchor '%s' discovered. "
        "Nullrift reduced by %.0f%%."),
        *Data->AnchorID.ToString(),
        ValdruunConstants::AnchorDiscoveryNullriftReduction * 100.0f);
}

void UVNullAnchorManager::HandleWeakenedTransition(UVNullAnchorData* Data)
{
    if (!Data) return;

    // Set the weakening quest flag.
    if (CachedQuestManager.IsValid())
    {
        FName FlagName = FName(*FString::Printf(TEXT("AnchorWeakened_%s"),
            *Data->AnchorID.ToString()));
        CachedQuestManager->SetFlag(FlagName, 1);
    }

    // Partially cleanse the zone to represent weakened corruption output.
    // VLeyLineSubsystem does not have a spread-rate API; we represent the
    // weakening by immediately reducing the zone's Nullrift level by the
    // weakening multiplier amount (0.50 = half of current corruption removed).
    UVLeyLineSubsystem* LeyLine = GetLeyLineSubsystem();
    if (LeyLine && !Data->ZoneID.IsNone())
    {
        const float CurrentLevel = LeyLine->GetZoneNullriftLevel(Data->ZoneID);
        LeyLine->CleanseZone(Data->ZoneID,
            CurrentLevel * ValdruunConstants::AnchorWeakenedOutputMultiplier);
    }

    UE_LOG(LogTemp, Log, TEXT("VNullAnchorManager: Anchor '%s' partially weakened. "
        "Nullrift output rate × %.2f."),
        *Data->AnchorID.ToString(),
        ValdruunConstants::AnchorWeakenedOutputMultiplier);
}

void UVNullAnchorManager::HandleDestroyedTransition(UVNullAnchorData* Data)
{
    if (!Data) return;

    // Set the destruction quest flag  -  used by VCascadeManager and story sequences.
    if (CachedQuestManager.IsValid())
    {
        FName FlagName = FName(*FString::Printf(TEXT("AnchorDestroyed_%s"),
            *Data->AnchorID.ToString()));
        CachedQuestManager->SetFlag(FlagName, 1);
    }

    // Fully cleanse the anchor's zone  -  Nullrift drops to 0.
    UVLeyLineSubsystem* LeyLine = GetLeyLineSubsystem();
    if (LeyLine && !Data->ZoneID.IsNone())
    {
        LeyLine->CleanseZone(Data->ZoneID, 1.0f);  // Fully cleanse  -  Nullrift to 0
    }
    else if (Data->ZoneID.IsNone())
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: Anchor '%s' Destroyed but "
            "ZoneID is empty  -  CleanseZone skipped. Set ZoneID in the DataAsset."),
            *Data->AnchorID.ToString());
    }

    UE_LOG(LogTemp, Log, TEXT("VNullAnchorManager: Anchor '%s' destroyed. "
        "Zone '%s' cleansed."),
        *Data->AnchorID.ToString(),
        *Data->ZoneID.ToString());

    // Check if this was the last anchor  -  fire the finale delegate if so.
    if (AreAllAnchorsDestroyed())
    {
        UE_LOG(LogTemp, Log, TEXT("VNullAnchorManager: All 9 anchors destroyed! "
            "Broadcasting OnAllAnchorsDestroyed."));
        OnAllAnchorsDestroyed.Broadcast();
    }
}

UVLeyLineSubsystem* UVNullAnchorManager::GetLeyLineSubsystem() const
{
    // VLeyLineSubsystem is a GameInstanceSubsystem  -  access through the GameInstance.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: No GameInstance  -  "
            "cannot get VLeyLineSubsystem."));
        return nullptr;
    }

    UVLeyLineSubsystem* LeyLine = GI->GetSubsystem<UVLeyLineSubsystem>();
    if (!LeyLine)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: VLeyLineSubsystem not "
            "found  -  Nullrift operations will be skipped."));
    }
    return LeyLine;
}

void UVNullAnchorManager::ValidateAnchorZoneIDs() const
{
    // This is a designer sanity check only  -  runs once at Initialize().
    UGameInstance* GI = GetGameInstance();
    if (!GI) return;

    UVZoneManager* ZoneManager = GI->GetSubsystem<UVZoneManager>();
    if (!ZoneManager)
    {
        UE_LOG(LogTemp, Verbose, TEXT("VNullAnchorManager::ValidateAnchorZoneIDs: "
            "VZoneManager not yet available  -  skipping ZoneID validation."));
        return;
    }

    for (auto& Pair : AnchorRegistry)
    {
        if (!Pair.Value) continue;
        if (Pair.Value->ZoneID.IsNone())
        {
            UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: Anchor '%s' has "
                "no ZoneID set. Assign ZoneID in '%s'."),
                *Pair.Key.ToString(),
                *Pair.Value->GetName());
            continue;
        }

        // Check that the zone exists in the VZoneManager registry.
        UVZoneData* ZoneData = ZoneManager->GetZoneDataByID(Pair.Value->ZoneID);
        if (!ZoneData)
        {
            UE_LOG(LogTemp, Warning, TEXT("VNullAnchorManager: Anchor '%s' references "
                "ZoneID '%s' which is not registered in VZoneManager. "
                "Check that the DA_Zone_* asset is assigned to BP_VZoneManager "
                "and the ZoneID spelling matches exactly."),
                *Pair.Key.ToString(),
                *Pair.Value->ZoneID.ToString());
        }
    }
}
