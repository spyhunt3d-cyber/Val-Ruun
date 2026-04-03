#include "VMemoryStoneManager.h"

// Full headers for every system this file calls into.
#include "Cinematics/VCinematicManager.h"
#include "Quests/VQuestManager.h"
#include "Audio/VSevenfoldTracker.h"
#include "VGameConstants.h"

// Save game struct  -  all save structs are defined here (project convention).
#include "Save/VValdruunSaveGame.h"

// UE5 helper to reach the game instance from a subsystem.
#include "Engine/GameInstance.h"

// Sorting algorithm for GetAllStonesOrdered().
#include "Algo/Sort.h"


void UVMemoryStoneManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Build the StoneID → UVMemoryStoneData lookup map from the designer-assigned array.
    // This is the same initialization pattern used by VBestiaryManager and VAchievementManager.
    for (UVMemoryStoneData* StoneData : StoneDataAssets)
    {
        // Skip null entries  -  designer left a slot empty in the array.
        if (!StoneData)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVMemoryStoneManager::Initialize  -  null entry in StoneDataAssets. "
                     "Fix: all 31 DA_MemoryStone_* assets must be assigned in BP_VMemoryStoneManager."));
            continue;
        }

        // Skip entries without a valid StoneID  -  they cannot be looked up or saved.
        if (StoneData->StoneID.IsNone())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVMemoryStoneManager::Initialize  -  '%s' has no StoneID. "
                     "Fix: assign a unique FName to StoneID on this data asset."),
                *StoneData->GetName());
            continue;
        }

        // Warn on duplicate StoneIDs  -  two stones sharing an ID would break lookup
        // and cause collection/save conflicts.
        if (StoneMap.Contains(StoneData->StoneID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVMemoryStoneManager::Initialize  -  duplicate StoneID '%s' found on '%s'. "
                     "Each Memory Stone must have a unique ID. Skipping duplicate."),
                *StoneData->StoneID.ToString(),
                *StoneData->GetName());
            continue;
        }

        StoneMap.Add(StoneData->StoneID, StoneData);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVMemoryStoneManager::Initialize  -  registered %d / %d Memory Stones."),
        StoneMap.Num(),
        ValdruunConstants::MemoryStoneTotal);
}

void UVMemoryStoneManager::Deinitialize()
{
    Super::Deinitialize();
    // StoneMap cleared automatically when the subsystem is destroyed.
    // CollectedStones and PlayedStones cleared automatically.
}


// =============================================================================
// COLLECTION
// =============================================================================

void UVMemoryStoneManager::CollectStone(FName StoneID)
{
    // Guard: stones need a valid ID to be tracked.
    if (StoneID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVMemoryStoneManager::CollectStone  -  called with NAME_None. "
                 "Fix: the stone actor must have its StoneID set before calling CollectStone()."));
        return;
    }

    // De-duplicate: if already collected, nothing to do.
    // This is safe to call on every world-enter for stones that persist across saves.
    if (CollectedStones.Contains(StoneID))
    {
        return;
    }

    // Add to the collected set and broadcast.
    CollectedStones.Add(StoneID);
    OnStoneCollected.Broadcast(StoneID);

    UE_LOG(LogTemp, Log,
        TEXT("UVMemoryStoneManager::CollectStone  -  '%s' collected. Total: %d / %d."),
        *StoneID.ToString(),
        CollectedStones.Num(),
        ValdruunConstants::MemoryStoneTotal);

    // Check if all 31 are now collected and fire the completion event if so.
    // bAllStonesCollectedEventFired prevents double-firing even if CollectStone
    // is somehow called twice for the last stone in the same frame.
    if (!bAllStonesCollectedEventFired
        && CollectedStones.Num() >= ValdruunConstants::MemoryStoneTotal)
    {
        bAllStonesCollectedEventFired = true;
        OnAllMemoryStonesCollected.Broadcast();

        UE_LOG(LogTemp, Log,
            TEXT("UVMemoryStoneManager::CollectStone  -  all %d Memory Stones collected! "
                 "Unveiled Archive unlock triggered."),
            ValdruunConstants::MemoryStoneTotal);
    }
}


// =============================================================================
// PLAYBACK
// =============================================================================

void UVMemoryStoneManager::PlayStone(FName StoneID)
{
    // Step 1: Validate the stone has been collected  -  can't play what you don't have.
    if (!CollectedStones.Contains(StoneID))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVMemoryStoneManager::PlayStone  -  stone '%s' is not in CollectedStones. "
                 "Only call PlayStone() for stones the player has already collected."),
            *StoneID.ToString());
        return;
    }

    // Step 2: Look up the data asset.
    const TObjectPtr<UVMemoryStoneData>* FoundData = StoneMap.Find(StoneID);
    UVMemoryStoneData* StoneData = FoundData ? *FoundData : nullptr;

    if (!StoneData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVMemoryStoneManager::PlayStone  -  no data asset registered for stone '%s'. "
                 "Fix: assign DA_MemoryStone_* asset for this ID in BP_VMemoryStoneManager."),
            *StoneID.ToString());
        return;
    }

    // Step 3: Validate PlaybackContent  -  every stone needs a cinematic to play.
    if (!StoneData->PlaybackContent)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVMemoryStoneManager::PlayStone  -  stone '%s' ('%s') has no PlaybackContent. "
                 "Fix: assign a DA_Cinematic_MemStone_* TypeB asset to PlaybackContent."),
            *StoneID.ToString(),
            *StoneData->StoneTitle.ToString());
        return;
    }

    // Step 4: Broadcast that playback is starting.
    // HUD and other listeners can hide elements before the cinematic widget appears.
    OnStonePlaybackStarted.Broadcast(StoneID);

    // Step 5: Kick off the cinematic via VCinematicManager.
    // VCinematicManager handles all input blocking, panel progression, skip logic,
    // and restore of exploration input when playback ends.
    UGameInstance* GI = GetGameInstance();
    UVCinematicManager* CinematicMgr = GI ? GI->GetSubsystem<UVCinematicManager>() : nullptr;

    if (CinematicMgr)
    {
        CinematicMgr->PlayCinematic(StoneData->PlaybackContent);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMemoryStoneManager::PlayStone  -  VCinematicManager not found. "
                 "Memory stone '%s' cannot play. "
                 "Fix: confirm BP_CinematicManager is configured in Project Settings."),
            *StoneID.ToString());
        return;
    }

    // Step 6: Mark the stone as played.
    // This clears the UnplayedIndicatorIcon glow in the gallery.
    // We add it here (not after the cinematic ends) so that if the player skips,
    // the stone is still counted as played  -  they heard enough.
    PlayedStones.Add(StoneID);

    // Step 7: Set the lore flag on first playback only.
    // SetsFlag affects later dialogue and quest checks  -  only set it once.
    if (!StoneData->SetsFlag.IsNone())
    {
        UVQuestManager* QuestMgr = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;
        if (QuestMgr && QuestMgr->GetFlag(StoneData->SetsFlag) == 0)
        {
            // Only set if currently 0 (first play)  -  don't overwrite story flags.
            QuestMgr->SetFlag(StoneData->SetsFlag, 1);

            UE_LOG(LogTemp, Log,
                TEXT("UVMemoryStoneManager::PlayStone  -  flag '%s' set to 1 (first play of '%s')."),
                *StoneData->SetsFlag.ToString(),
                *StoneID.ToString());
        }
    }

    // Step 8: Trigger VSevenfoldTracker if this stone contains motif notes.
    // Stone 31 (Aveth's message) plays notes 1–4 (EVMotifScene::FirstArchonDefeat note set).
    if (StoneData->bTriggersSevenfoldMotif)
    {
        UVSevenfoldTracker* MotifTracker = GI ? GI->GetSubsystem<UVSevenfoldTracker>() : nullptr;
        if (MotifTracker)
        {
            MotifTracker->NotifyMotifAppearance(StoneData->MotifScene);

            UE_LOG(LogTemp, Log,
                TEXT("UVMemoryStoneManager::PlayStone  -  Sevenfold Motif triggered for stone '%s' "
                     "(Scene: %d)."),
                *StoneID.ToString(),
                static_cast<int32>(StoneData->MotifScene));
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVMemoryStoneManager::PlayStone  -  VSevenfoldTracker not found. "
                     "Sevenfold Motif will not play for stone '%s'."),
                *StoneID.ToString());
        }
    }
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVMemoryStoneManager::IsStoneCollected(FName StoneID) const
{
    return CollectedStones.Contains(StoneID);
}

bool UVMemoryStoneManager::IsstonePlayed(FName StoneID) const
{
    return PlayedStones.Contains(StoneID);
}

UVMemoryStoneData* UVMemoryStoneManager::GetStoneData(FName StoneID) const
{
    const TObjectPtr<UVMemoryStoneData>* Found = StoneMap.Find(StoneID);
    if (!Found || !(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMemoryStoneManager::GetStoneData  -  no data asset found for stone '%s'. "
                 "Returning nullptr."),
            *StoneID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVMemoryStoneData*> UVMemoryStoneManager::GetAllStonesOrdered() const
{
    // Collect all registered data assets into a raw-pointer array for Blueprint use.
    TArray<UVMemoryStoneData*> AllStones;
    AllStones.Reserve(StoneMap.Num());

    for (const auto& Pair : StoneMap)
    {
        if (Pair.Value)
        {
            AllStones.Add(Pair.Value);
        }
    }

    // Sort by SequenceNumber ascending (1→31) so the gallery shows Vethran history
    // in chronological order regardless of the order stones were added to StoneMap.
    Algo::Sort(AllStones, [](const UVMemoryStoneData* A, const UVMemoryStoneData* B)
    {
        return A->SequenceNumber < B->SequenceNumber;
    });

    return AllStones;
}

TArray<UVMemoryStoneData*> UVMemoryStoneManager::GetCollectedStonesOrdered() const
{
    // Get the full sorted list, then filter to only collected entries.
    TArray<UVMemoryStoneData*> CollectedOrdered;
    TArray<UVMemoryStoneData*> AllOrdered = GetAllStonesOrdered();

    for (UVMemoryStoneData* Stone : AllOrdered)
    {
        if (Stone && CollectedStones.Contains(Stone->StoneID))
        {
            CollectedOrdered.Add(Stone);
        }
    }

    return CollectedOrdered;
}

int32 UVMemoryStoneManager::GetCollectedCount() const
{
    return CollectedStones.Num();
}

bool UVMemoryStoneManager::AreAllStonesCollected() const
{
    // Use the constant  -  this is the authoritative check used by achievements and NG+.
    return CollectedStones.Num() >= ValdruunConstants::MemoryStoneTotal;
}


// =============================================================================
// SAVE / LOAD
// =============================================================================

void UVMemoryStoneManager::SaveToSaveGame(UVValdruunSaveGame* SaveGame) const
{
    // Guard  -  should never happen in practice (VSaveManager always passes a valid object).
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVMemoryStoneManager::SaveToSaveGame  -  SaveGame is null. Cannot save Memory Stone progress."));
        return;
    }

    // TSet → TArray for UPROPERTY serialization.
    // FVWorldSaveData::MemoryStonesCollected already existed in the save game (Phase 8).
    SaveGame->WorldData.MemoryStonesCollected.Reset();
    for (const FName& StoneID : CollectedStones)
    {
        SaveGame->WorldData.MemoryStonesCollected.Add(StoneID);
    }

    // MemoryStonesPlayed was added in Phase 23 (see VValdruunSaveGame.h).
    SaveGame->WorldData.MemoryStonesPlayed.Reset();
    for (const FName& StoneID : PlayedStones)
    {
        SaveGame->WorldData.MemoryStonesPlayed.Add(StoneID);
    }
}

void UVMemoryStoneManager::LoadFromSaveGame(const UVValdruunSaveGame* SaveGame)
{
    // Guard.
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVMemoryStoneManager::LoadFromSaveGame  -  SaveGame is null. Cannot restore Memory Stone progress."));
        return;
    }

    // Restore collected stones from the save array into the runtime TSet.
    CollectedStones.Reset();
    for (const FName& StoneID : SaveGame->WorldData.MemoryStonesCollected)
    {
        CollectedStones.Add(StoneID);
    }

    // Restore played stones.
    PlayedStones.Reset();
    for (const FName& StoneID : SaveGame->WorldData.MemoryStonesPlayed)
    {
        PlayedStones.Add(StoneID);
    }

    // If all 31 were already collected when this save was made, mark the event as
    // fired so we don't re-broadcast OnAllMemoryStonesCollected in this session.
    // The player already saw that notification  -  re-firing would be misleading.
    if (CollectedStones.Num() >= ValdruunConstants::MemoryStoneTotal)
    {
        bAllStonesCollectedEventFired = true;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVMemoryStoneManager::LoadFromSaveGame  -  loaded %d collected, %d played Memory Stones."),
        CollectedStones.Num(),
        PlayedStones.Num());
}
