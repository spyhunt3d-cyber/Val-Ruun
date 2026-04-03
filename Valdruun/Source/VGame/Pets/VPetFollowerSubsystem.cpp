#include "VPetFollowerSubsystem.h"

// Pet data asset  -  species, actor class, unlock flags.
#include "VPetData.h"

// Pet world actor  -  spawned for each active pet.
#include "VPetCompanionActor.h"

// VOverworldFollowSubsystem  -  RefreshPetSlots() called after any spawn/despawn.
#include "World/VOverworldFollowSubsystem.h"

// VCompanionManager  -  IsCompanionActive() used by FireUnlockDialogue.
#include "Companions/VCompanionManager.h"

// VTypes  -  VCompanionIDs namespace for priority order of companions.
#include "VTypes.h"

// UE5 helpers.
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogPetFollower, Log, All);


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVPetFollowerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Ensure all state containers start clean.
    PetDataRegistry.Empty();
    UnlockedPetIDs.Empty();
    ActivePetIDs.Empty();
    SpawnedPetActors.Empty();
    UnlockDialogueFiredPets.Empty();

    UE_LOG(LogPetFollower, Log,
        TEXT("UVPetFollowerSubsystem: Initialized. Awaiting RegisterPetData() calls."));
}

void UVPetFollowerSubsystem::Deinitialize()
{
    // Clear the timer in case it's still pending (e.g. on forced quit).
    UWorld* World = GetWorld();
    if (World)
    {
        World->GetTimerManager().ClearTimer(UnlockDialogueTimerHandle);
    }

    // Despawn any live actors (they'd be cleaned up by level GC, but be explicit).
    DespawnAllPets();

    PetDataRegistry.Empty();
    UnlockedPetIDs.Empty();
    ActivePetIDs.Empty();

    Super::Deinitialize();
}


// =============================================================================
// DATA REGISTRY
// =============================================================================

void UVPetFollowerSubsystem::RegisterPetData(UVPetData* PetData)
{
    if (!PetData)
    {
        UE_LOG(LogPetFollower, Error,
            TEXT("UVPetFollowerSubsystem::RegisterPetData  -  null PetData passed. "
                 "Ensure DA_Pet_Kenai and DA_Pet_Diesel are assigned."));
        return;
    }

    if (PetData->PetID == NAME_None)
    {
        UE_LOG(LogPetFollower, Error,
            TEXT("UVPetFollowerSubsystem::RegisterPetData  -  PetData has no PetID set. "
                 "Each UVPetData asset must have a unique non-None PetID."));
        return;
    }

    // Guard against duplicate registrations.
    if (PetDataRegistry.Contains(PetData->PetID))
    {
        UE_LOG(LogPetFollower, Warning,
            TEXT("UVPetFollowerSubsystem::RegisterPetData  -  '%s' already registered. "
                 "Skipping duplicate."),
            *PetData->PetID.ToString());
        return;
    }

    PetDataRegistry.Add(PetData->PetID, PetData);

    UE_LOG(LogPetFollower, Log,
        TEXT("UVPetFollowerSubsystem: Registered pet data for '%s'."),
        *PetData->PetID.ToString());
}


// =============================================================================
// UNLOCK STATE
// =============================================================================

void UVPetFollowerSubsystem::UnlockPet(FName PetID)
{
    // Guard: pet must be registered before it can be unlocked.
    if (!PetDataRegistry.Contains(PetID))
    {
        UE_LOG(LogPetFollower, Error,
            TEXT("UVPetFollowerSubsystem::UnlockPet  -  '%s' is not in the registry. "
                 "Call RegisterPetData() first."),
            *PetID.ToString());
        return;
    }

    // Idempotent  -  do nothing if already unlocked.
    if (UnlockedPetIDs.Contains(PetID))
    {
        UE_LOG(LogPetFollower, Log,
            TEXT("UVPetFollowerSubsystem::UnlockPet  -  '%s' is already unlocked. "
                 "No action taken."),
            *PetID.ToString());
        return;
    }

    // Mark the pet as unlocked.
    UnlockedPetIDs.Add(PetID);

    // Notify UI immediately.
    OnPetUnlocked.Broadcast(PetID);

    UE_LOG(LogPetFollower, Log,
        TEXT("UVPetFollowerSubsystem: Pet '%s' unlocked. Broadcasting OnPetUnlocked."),
        *PetID.ToString());

    // Schedule the companion reaction dialogue for 0.8s later.
    // This fires after the pet has entered Following state and is visibly walking  - 
    // making the companion's comment feel responsive to what the player just saw.
    if (!UnlockDialogueFiredPets.Contains(PetID))
    {
        PendingDialoguePetID = PetID;

        UWorld* World = GetWorld();
        if (World)
        {
            // Clear any existing timer so only the most recent unlock triggers dialogue
            // (shouldn't happen in practice, but guard against rapid calls in testing).
            World->GetTimerManager().ClearTimer(UnlockDialogueTimerHandle);
            World->GetTimerManager().SetTimer(
                UnlockDialogueTimerHandle,
                this,
                &UVPetFollowerSubsystem::FireUnlockDialogue,
                0.8f,   // delay in seconds
                false   // not looping
            );
        }
    }
}

bool UVPetFollowerSubsystem::IsUnlocked(FName PetID) const
{
    return UnlockedPetIDs.Contains(PetID);
}


// =============================================================================
// ACTIVE STATE
// =============================================================================

void UVPetFollowerSubsystem::SetActivePet(FName PetID, bool bActive)
{
    if (bActive)
    {
        // Pet must be unlocked before it can be made active.
        if (!UnlockedPetIDs.Contains(PetID))
        {
            UE_LOG(LogPetFollower, Error,
                TEXT("UVPetFollowerSubsystem::SetActivePet  -  Cannot activate '%s': "
                     "pet is not unlocked yet."),
                *PetID.ToString());
            return;
        }

        // Don't add duplicates.
        if (ActivePetIDs.Contains(PetID))
        {
            return;
        }

        // Max 2 pets active at once (2 trail slots: PetSlot0 and PetSlot1).
        if (ActivePetIDs.Num() >= 2)
        {
            UE_LOG(LogPetFollower, Warning,
                TEXT("UVPetFollowerSubsystem::SetActivePet  -  Cannot activate '%s': "
                     "two pets are already active. Deactivate one first."),
                *PetID.ToString());
            return;
        }

        ActivePetIDs.Add(PetID);

        UE_LOG(LogPetFollower, Log,
            TEXT("UVPetFollowerSubsystem: Pet '%s' set active (slot %d)."),
            *PetID.ToString(), ActivePetIDs.Num() - 1);
    }
    else
    {
        // Remove from the active list.
        if (!ActivePetIDs.Contains(PetID))
        {
            return;
        }

        ActivePetIDs.Remove(PetID);

        // If a world actor is currently live for this pet, destroy it.
        if (SpawnedPetActors.Contains(PetID))
        {
            TWeakObjectPtr<AVPetCompanionActor> ActorPtr = SpawnedPetActors[PetID];
            SpawnedPetActors.Remove(PetID);

            if (ActorPtr.IsValid())
            {
                ActorPtr->Destroy();
            }

            // Notify the trail subsystem that the pet slot assignment has changed.
            UVOverworldFollowSubsystem* Trail = GetGameInstance()
                ? GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>()
                : nullptr;

            if (Trail)
            {
                Trail->RefreshPetSlots();
            }
        }

        UE_LOG(LogPetFollower, Log,
            TEXT("UVPetFollowerSubsystem: Pet '%s' deactivated."),
            *PetID.ToString());
    }
}

bool UVPetFollowerSubsystem::IsActivePet(FName PetID) const
{
    return ActivePetIDs.Contains(PetID);
}

TArray<FName> UVPetFollowerSubsystem::GetActivePetIDs() const
{
    return ActivePetIDs;
}

TArray<UVPetData*> UVPetFollowerSubsystem::GetUnlockedPetData() const
{
    TArray<UVPetData*> Result;
    for (const FName& ID : UnlockedPetIDs)
    {
        auto* DataPtr = PetDataRegistry.Find(ID);
        if (DataPtr && *DataPtr)
        {
            Result.Add(*DataPtr);
        }
    }
    return Result;
}


// =============================================================================
// WORLD ACTOR MANAGEMENT
// =============================================================================

void UVPetFollowerSubsystem::SpawnActivePets()
{
    if (ActivePetIDs.Num() == 0)
    {
        // No active pets  -  nothing to spawn.
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogPetFollower, Warning,
            TEXT("UVPetFollowerSubsystem::SpawnActivePets  -  World is null. "
                 "Cannot spawn pet actors."));
        return;
    }

    // Spawn one actor per active pet, assigning trail slots in order.
    // ActivePetIDs[0] → PetSlot0, ActivePetIDs[1] → PetSlot1.
    const EVTrailSlot TrailSlots[] = { EVTrailSlot::PetSlot0, EVTrailSlot::PetSlot1 };

    for (int32 i = 0; i < ActivePetIDs.Num() && i < 2; ++i)
    {
        const FName& PetID = ActivePetIDs[i];

        // Skip if there's already a valid live actor for this pet.
        if (SpawnedPetActors.Contains(PetID) && SpawnedPetActors[PetID].IsValid())
        {
            UE_LOG(LogPetFollower, Warning,
                TEXT("UVPetFollowerSubsystem::SpawnActivePets  -  Actor for '%s' already "
                     "exists. Skipping spawn. Call DespawnAllPets() before respawning."),
                *PetID.ToString());
            continue;
        }

        UVPetData* Data = FindPetData(PetID);
        if (!Data)
        {
            continue;
        }

        AVPetCompanionActor* NewActor = SpawnOnePetActor(Data, TrailSlots[i]);
        if (NewActor)
        {
            SpawnedPetActors.Add(PetID, NewActor);
        }
    }

    // Notify the trail subsystem to assign the new pet actors to their slots.
    UVOverworldFollowSubsystem* Trail = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>()
        : nullptr;

    if (Trail)
    {
        Trail->RefreshPetSlots();
    }

    UE_LOG(LogPetFollower, Log,
        TEXT("UVPetFollowerSubsystem: SpawnActivePets complete  -  %d pet(s) in world."),
        SpawnedPetActors.Num());
}

void UVPetFollowerSubsystem::DespawnAllPets()
{
    if (SpawnedPetActors.Num() == 0)
    {
        return;
    }

    // Destroy every live pet actor.
    for (auto& Pair : SpawnedPetActors)
    {
        if (Pair.Value.IsValid())
        {
            Pair.Value->Destroy();
        }
    }

    SpawnedPetActors.Empty();

    // Tell the trail subsystem that no pet actors are in the world anymore.
    UVOverworldFollowSubsystem* Trail = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVOverworldFollowSubsystem>()
        : nullptr;

    if (Trail)
    {
        Trail->RefreshPetSlots();
    }

    UE_LOG(LogPetFollower, Log,
        TEXT("UVPetFollowerSubsystem: All pet actors despawned."));
}


// =============================================================================
// SAVE / LOAD
// =============================================================================

void UVPetFollowerSubsystem::GetSaveData(TArray<FName>& OutUnlockedIDs,
                                          TArray<FName>& OutActiveIDs) const
{
    OutUnlockedIDs = UnlockedPetIDs.Array();
    OutActiveIDs   = ActivePetIDs;
}

void UVPetFollowerSubsystem::ApplySaveData(const TArray<FName>& InUnlockedIDs,
                                            const TArray<FName>& InActiveIDs)
{
    // Reset current state before applying (don't merge with existing state).
    UnlockedPetIDs.Empty();
    ActivePetIDs.Empty();

    // Restore unlocked pets  -  silently, without broadcasting OnPetUnlocked or
    // starting dialogue timers. This is a state restore, not a fresh unlock.
    for (const FName& ID : InUnlockedIDs)
    {
        if (PetDataRegistry.Contains(ID))
        {
            UnlockedPetIDs.Add(ID);
            // Pre-populate the fired set so UnlockPet() won't trigger dialogue
            // if somehow called again with a pet that's already been through load.
            UnlockDialogueFiredPets.Add(ID);
        }
        else
        {
            UE_LOG(LogPetFollower, Warning,
                TEXT("UVPetFollowerSubsystem::ApplySaveData  -  Saved unlocked pet '%s' "
                     "is not registered. Was the data asset removed? Skipping."),
                *ID.ToString());
        }
    }

    // Restore active pet order.
    for (const FName& ID : InActiveIDs)
    {
        if (UnlockedPetIDs.Contains(ID) && ActivePetIDs.Num() < 2)
        {
            ActivePetIDs.Add(ID);
        }
        else if (!UnlockedPetIDs.Contains(ID))
        {
            UE_LOG(LogPetFollower, Warning,
                TEXT("UVPetFollowerSubsystem::ApplySaveData  -  Saved active pet '%s' "
                     "is not in the unlocked set. Skipping."),
                *ID.ToString());
        }
    }

    UE_LOG(LogPetFollower, Log,
        TEXT("UVPetFollowerSubsystem: Save data applied. "
             "Unlocked: %d, Active: %d."),
        UnlockedPetIDs.Num(), ActivePetIDs.Num());
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVPetFollowerSubsystem::FireUnlockDialogue()
{
    if (PendingDialoguePetID == NAME_None)
    {
        return;
    }

    // Mark this pet's dialogue as already triggered so it won't fire again.
    UnlockDialogueFiredPets.Add(PendingDialoguePetID);

    // Select the highest-priority active companion to deliver the reaction line.
    // Priority order from the GDD: Keth, Davan, Voss, Seriva, Essa, Cassin, Sylara, Talvara.
    // A companion is eligible only if they are currently in the active party
    // (VCompanionManager::IsCompanionActive).
    FName SelectedCompanion = NAME_None;

    UVCompanionManager* CompMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVCompanionManager>()
        : nullptr;

    if (CompMgr)
    {
        // Companion priority order  -  first active companion in this list gets the line.
        static const FName PriorityOrder[] =
        {
            VCompanionIDs::Keth,
            VCompanionIDs::Davan,
            VCompanionIDs::Voss,
            VCompanionIDs::Seriva,
            VCompanionIDs::Essa,
            VCompanionIDs::Cassin,
            VCompanionIDs::Sylara,
            VCompanionIDs::Talvara
        };

        for (const FName& CompID : PriorityOrder)
        {
            if (CompMgr->IsCompanionActive(CompID))
            {
                SelectedCompanion = CompID;
                break;
            }
        }
    }

    // Broadcast so that VGameFlowManager or a level Blueprint can launch
    // the appropriate VDialogueData asset for this pet + companion combination.
    OnPetUnlockDialogueReady.Broadcast(PendingDialoguePetID, SelectedCompanion);

    UE_LOG(LogPetFollower, Log,
        TEXT("UVPetFollowerSubsystem: FireUnlockDialogue  -  Pet '%s', Companion '%s'."),
        *PendingDialoguePetID.ToString(),
        *SelectedCompanion.ToString());

    PendingDialoguePetID = NAME_None;
}

UVPetData* UVPetFollowerSubsystem::FindPetData(FName PetID) const
{
    auto* Found = PetDataRegistry.Find(PetID);
    if (!Found || !*Found)
    {
        UE_LOG(LogPetFollower, Error,
            TEXT("UVPetFollowerSubsystem::FindPetData  -  Pet '%s' not in registry. "
                 "Was RegisterPetData() called for this pet?"),
            *PetID.ToString());
        return nullptr;
    }
    return *Found;
}

AVPetCompanionActor* UVPetFollowerSubsystem::SpawnOnePetActor(UVPetData* PetData,
                                                               EVTrailSlot Slot)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    // Determine the spawn class: use Blueprint subclass from PetData, fall back
    // to base class for editor testing if no Blueprint is assigned.
    TSubclassOf<AVPetCompanionActor> SpawnClass = PetData->PetActorClass
        ? PetData->PetActorClass
        : TSubclassOf<AVPetCompanionActor>(AVPetCompanionActor::StaticClass());

    // Spawn near the protagonist. If the protagonist is not available
    // (loading edge case), spawn at the world origin.
    FVector SpawnLocation = FVector::ZeroVector;

    APlayerController* PC = World->GetFirstPlayerController();
    if (PC && PC->GetPawn())
    {
        // Offset slightly behind the protagonist so the pet doesn't overlap.
        SpawnLocation = PC->GetPawn()->GetActorLocation()
                      + PC->GetPawn()->GetActorForwardVector() * -150.0f;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    AVPetCompanionActor* NewActor = World->SpawnActor<AVPetCompanionActor>(
        SpawnClass,
        SpawnLocation,
        FRotator::ZeroRotator,
        SpawnParams
    );

    if (!NewActor)
    {
        UE_LOG(LogPetFollower, Error,
            TEXT("UVPetFollowerSubsystem::SpawnOnePetActor  -  Failed to spawn actor "
                 "for pet '%s'. Check that PetActorClass is set in the data asset."),
            *PetData->PetID.ToString());
        return nullptr;
    }

    // Wire up data and trail slot. Must be called before the first Tick.
    NewActor->InitializeFromData(PetData, Slot);

    UE_LOG(LogPetFollower, Log,
        TEXT("UVPetFollowerSubsystem: Spawned '%s' at %s (slot %d)."),
        *PetData->PetID.ToString(),
        *SpawnLocation.ToString(),
        static_cast<int32>(Slot));

    return NewActor;
}
