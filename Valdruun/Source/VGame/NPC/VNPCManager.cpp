#include "VNPCManager.h"

// NPC actor  -  what we register and iterate.
#include "NPC/VNPCCharacter.h"
#include "NPC/VNPCData.h"

// Game flow  -  chapter transition binding.
#include "VGameFlowManager.h"

// UE5 subsystem helper.
#include "Engine/GameInstance.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVNPCManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to VGameFlowManager::OnChapterTransition so we can update NPC
    // availability automatically when the story chapter advances.
    UGameInstance* GI = GetGameInstance();
    UVGameFlowManager* FlowMgr = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr;
    if (FlowMgr)
    {
        FlowMgr->OnChapterTransition.AddDynamic(
            this, &UVNPCManager::HandleChapterTransition);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVNPCManager::Initialize  -  VGameFlowManager not found. "
                 "Chapter-gated NPCs will not automatically update availability. "
                 "Call UpdateNPCChapterAvailability() manually from Blueprint if needed."));
    }
}

void UVNPCManager::Deinitialize()
{
    // Unbind before destruction.
    UGameInstance* GI = GetGameInstance();
    UVGameFlowManager* FlowMgr = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr;
    if (FlowMgr)
    {
        FlowMgr->OnChapterTransition.RemoveDynamic(
            this, &UVNPCManager::HandleChapterTransition);
    }

    RegisteredNPCs.Empty();

    Super::Deinitialize();
}


// =============================================================================
// REGISTRATION
// =============================================================================

void UVNPCManager::RegisterNPC(AVNPCCharacter* NPC)
{
    if (!NPC)
    {
        return;
    }

    const FName NPCID = NPC->GetNPCID();
    if (NPCID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVNPCManager::RegisterNPC  -  NPC '%s' has no NPCID. "
                 "Ensure InitializeFromData() completed successfully before calling RegisterNPC."),
            *NPC->GetName());
        return;
    }

    // Duplicate guard  -  log Verbose if already registered (can happen with level streaming).
    if (RegisteredNPCs.Contains(NPCID))
    {
        const TWeakObjectPtr<AVNPCCharacter>& Existing = RegisteredNPCs[NPCID];
        if (Existing.IsValid() && Existing.Get() == NPC)
        {
            UE_LOG(LogTemp, Verbose,
                TEXT("UVNPCManager::RegisterNPC  -  NPC '%s' already registered. Ignoring."),
                *NPCID.ToString());
            return;
        }
        // Different actor with same ID (level was re-streamed)  -  replace the entry.
    }

    RegisteredNPCs.Add(NPCID, TWeakObjectPtr<AVNPCCharacter>(NPC));

    UE_LOG(LogTemp, Verbose,
        TEXT("UVNPCManager::RegisterNPC  -  registered '%s'. Total: %d."),
        *NPCID.ToString(), RegisteredNPCs.Num());
}

void UVNPCManager::UnregisterNPC(AVNPCCharacter* NPC)
{
    if (!NPC)
    {
        return;
    }

    const FName NPCID = NPC->GetNPCID();
    if (NPCID.IsNone())
    {
        return;
    }

    const int32 Removed = RegisteredNPCs.Remove(NPCID);
    if (Removed > 0)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVNPCManager::UnregisterNPC  -  unregistered '%s'. Remaining: %d."),
            *NPCID.ToString(), RegisteredNPCs.Num());
    }
}


// =============================================================================
// QUERIES
// =============================================================================

TArray<AVNPCCharacter*> UVNPCManager::GetNPCsInCity(FName CityID) const
{
    PruneStaleNPCs();

    TArray<AVNPCCharacter*> Result;

    for (const TPair<FName, TWeakObjectPtr<AVNPCCharacter>>& Pair : RegisteredNPCs)
    {
        AVNPCCharacter* NPC = Pair.Value.Get();
        if (NPC && NPC->GetHomeCity() == CityID)
        {
            Result.Add(NPC);
        }
    }

    return Result;
}

AVNPCCharacter* UVNPCManager::GetNPCByID(FName NPCID) const
{
    const TWeakObjectPtr<AVNPCCharacter>* Found = RegisteredNPCs.Find(NPCID);
    if (!Found)
    {
        return nullptr;
    }

    AVNPCCharacter* NPC = Found->Get();
    if (!NPC)
    {
        // The actor was garbage-collected  -  remove the stale entry.
        // Cast away const only for this map maintenance operation.
        const_cast<UVNPCManager*>(this)->RegisteredNPCs.Remove(NPCID);
        return nullptr;
    }

    return NPC;
}

bool UVNPCManager::IsNPCAvailableNow(const AVNPCCharacter* NPC) const
{
    return NPC ? NPC->IsAvailableInCurrentChapter() : false;
}

int32 UVNPCManager::GetRegisteredNPCCount() const
{
    PruneStaleNPCs();
    return RegisteredNPCs.Num();
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVNPCManager::PruneStaleNPCs() const
{
    // Remove entries whose AVNPCCharacter has been garbage-collected.
    // Called before every registry iteration.
    // Cast away const  -  map maintenance is logically const for callers.
    TArray<FName> StaleKeys;
    for (const TPair<FName, TWeakObjectPtr<AVNPCCharacter>>& Pair : RegisteredNPCs)
    {
        if (!Pair.Value.IsValid())
        {
            StaleKeys.Add(Pair.Key);
        }
    }

    UVNPCManager* MutableThis = const_cast<UVNPCManager*>(this);
    for (const FName& Key : StaleKeys)
    {
        MutableThis->RegisteredNPCs.Remove(Key);
    }
}

void UVNPCManager::UpdateNPCChapterAvailability(int32 NewChapter)
{
    PruneStaleNPCs();

    for (const TPair<FName, TWeakObjectPtr<AVNPCCharacter>>& Pair : RegisteredNPCs)
    {
        AVNPCCharacter* NPC = Pair.Value.Get();
        if (!NPC)
        {
            continue;
        }

        const bool bAvailable = NPC->IsAvailableInCurrentChapter();

        // Show or hide the NPC based on chapter availability.
        // NPCs that were already hidden due to Night schedule are left alone  - 
        // their visibility will be set correctly on the next timezone change.
        if (NPC->NPCDataAsset)
        {
            const bool bCurrentlyHidden = NPC->IsHidden();
            const bool bShouldBeHidden = !bAvailable;

            if (bCurrentlyHidden != bShouldBeHidden && bAvailable)
            {
                // NPC just became available this chapter  -  show it.
                NPC->SetActorHiddenInGame(false);
                OnNPCAvailabilityChanged.Broadcast(NPC->GetNPCID());
            }
            else if (!bCurrentlyHidden && bShouldBeHidden)
            {
                // NPC no longer available  -  hide it.
                NPC->SetActorHiddenInGame(true);
                OnNPCAvailabilityChanged.Broadcast(NPC->GetNPCID());
            }
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVNPCManager::UpdateNPCChapterAvailability  -  updated %d NPCs for chapter %d."),
        RegisteredNPCs.Num(), NewChapter);
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVNPCManager::HandleChapterTransition(int32 NewChapter, FName DestLevelName)
{
    UE_LOG(LogTemp, Log,
        TEXT("UVNPCManager::HandleChapterTransition  -  chapter %d → '%s'. "
             "Updating NPC availability."),
        NewChapter, *DestLevelName.ToString());

    UpdateNPCChapterAvailability(NewChapter);
}
