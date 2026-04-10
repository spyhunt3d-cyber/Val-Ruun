#include "VRumorBoard.h"
#include "VQuestManager.h"
#include "../Story/VChapterStateMachine.h"
#include "VGameConstants.h"
#include "Engine/GameInstance.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVRumorBoard::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to chapter transitions so boards are wiped at each chapter boundary.
    // Blueprint-side logic repopulates boards via SetCityBoard() after each wipe.
    if (UVChapterStateMachine* CSM = GetGameInstance()->GetSubsystem<UVChapterStateMachine>())
    {
        CSM->OnChapterChanged.AddDynamic(this, &UVRumorBoard::HandleChapterChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VRumorBoard: VChapterStateMachine not available "
            "during Initialize — chapter-based board rotation will not fire automatically."));
    }
}

void UVRumorBoard::Deinitialize()
{
    // Unbind before destruction to prevent dangling delegate callbacks.
    if (UVChapterStateMachine* CSM = GetGameInstance()->GetSubsystem<UVChapterStateMachine>())
    {
        CSM->OnChapterChanged.RemoveDynamic(this, &UVRumorBoard::HandleChapterChanged);
    }

    Super::Deinitialize();
}

// ─────────────────────────────────────────────────────────────────────────────
// Board Management
// ─────────────────────────────────────────────────────────────────────────────

void UVRumorBoard::SetCityBoard(FName CityID, const TArray<UVRumorData*>& NewRumors)
{
    // Validate arguments — NAME_None city is a programmer error.
    if (CityID.IsNone())
    {
        UE_LOG(LogTemp, Warning, TEXT("VRumorBoard::SetCityBoard called with NAME_None CityID."));
        return;
    }

    // Replace the city's entire board. Clamp to the maximum slot count so
    // designers cannot accidentally post more rumors than the UI supports.
    TArray<TObjectPtr<UVRumorData>>& Slot = CityBoards.FindOrAdd(CityID);
    Slot.Reset();

    for (int32 Index = 0; Index < NewRumors.Num() && Index < ValdruunConstants::RumorBoardSlotCount; ++Index)
    {
        if (NewRumors[Index] != nullptr)
        {
            Slot.Add(NewRumors[Index]);
        }
    }

    // Notify UI that this city's board contents have changed.
    OnRumorBoardRefreshed.Broadcast(CityID);
}

TArray<UVRumorData*> UVRumorBoard::GetAvailableRumors(FName CityID) const
{
    // Return the subset of posted rumors that are unread and within the current chapter.
    TArray<UVRumorData*> Result;

    const TArray<TObjectPtr<UVRumorData>>* Board = CityBoards.Find(CityID);
    if (Board == nullptr)
    {
        // City has no board set yet — return empty (expected before first city visit).
        return Result;
    }

    const int32 CurrentChapter = GetCurrentChapterIndex();

    for (const TObjectPtr<UVRumorData>& Rumor : *Board)
    {
        if (Rumor == nullptr)
        {
            continue;
        }

        // Skip rumors the player has already read — they are no longer "available."
        if (ReadRumorIDs.Contains(Rumor->RumorID))
        {
            continue;
        }

        // Skip rumors gated to a later chapter so spoiler content stays hidden.
        if (Rumor->RequiredChapter > CurrentChapter)
        {
            continue;
        }

        Result.Add(Rumor);
    }

    return Result;
}

TArray<UVRumorData*> UVRumorBoard::GetAllBoardRumors(FName CityID) const
{
    // Debug / editor helper — returns all rumors regardless of read/chapter state.
    TArray<UVRumorData*> Result;

    const TArray<TObjectPtr<UVRumorData>>* Board = CityBoards.Find(CityID);
    if (Board == nullptr)
    {
        return Result;
    }

    for (const TObjectPtr<UVRumorData>& Rumor : *Board)
    {
        if (Rumor != nullptr)
        {
            Result.Add(Rumor);
        }
    }

    return Result;
}

void UVRumorBoard::ClearAllBoards()
{
    // Wipe all city board contents. Read history is preserved — the player keeps
    // credit for rumors they have already read after a chapter transition.
    CityBoards.Reset();
}

// ─────────────────────────────────────────────────────────────────────────────
// Rumor Reading
// ─────────────────────────────────────────────────────────────────────────────

void UVRumorBoard::ReadRumor(FName RumorID, FName CityID)
{
    // Guard: if already read, nothing to do.
    if (RumorID.IsNone() || ReadRumorIDs.Contains(RumorID))
    {
        return;
    }

    // 1. Mark this rumor as read.
    ReadRumorIDs.Add(RumorID);

    // 2. Set a decision flag in VQuestManager so quest scripts can check whether
    //    the player has seen this specific rumor (e.g. gate NPC dialogue).
    //    Flag name format: "RumorRead_<RumorID>" — predictable and self-describing.
    if (UVQuestManager* QM = GetQuestManager())
    {
        const FName FlagName = FName(*FString::Printf(TEXT("RumorRead_%s"), *RumorID.ToString()));
        QM->SetFlag(FlagName, 1);
    }

    // 3. Update the per-topic read count for threshold tracking.
    //    Search all boards to find the DataAsset for this RumorID so we can get its Topic.
    UVRumorData* RumorAsset = FindRumorOnAnyBoard(RumorID);
    if (RumorAsset != nullptr && !RumorAsset->Topic.IsNone())
    {
        int32& TopicCount = ReadCountByTopic.FindOrAdd(RumorAsset->Topic);
        ++TopicCount;

        // 4. Test whether this topic has now crossed the hidden quest unlock threshold.
        CheckTopicThreshold(RumorAsset->Topic);
    }

    // 5. Notify UI so the board widget removes the rumor entry.
    OnRumorRead.Broadcast(RumorID, CityID);
}

bool UVRumorBoard::HasReadRumor(FName RumorID) const
{
    // O(1) lookup — TSet.
    return ReadRumorIDs.Contains(RumorID);
}

int32 UVRumorBoard::GetReadRumorCountForTopic(FName Topic) const
{
    // Return how many distinct rumors with this topic the player has read.
    const int32* Count = ReadCountByTopic.Find(Topic);
    return Count != nullptr ? *Count : 0;
}

TArray<FName> UVRumorBoard::GetAllReadRumorIDs() const
{
    // Convert TSet to TArray for serialization by VSaveManager.
    return ReadRumorIDs.Array();
}

// ─────────────────────────────────────────────────────────────────────────────
// Save / Load
// ─────────────────────────────────────────────────────────────────────────────

void UVRumorBoard::RestoreFromSaveData(const TArray<FName>& SavedReadRumorIDs)
{
    // Restore read history without triggering delegate broadcasts or re-checking
    // topic thresholds — those already fired before the save was made.
    ReadRumorIDs.Reset();
    ReadCountByTopic.Reset();
    UnlockedTopics.Reset();

    for (const FName& RumorID : SavedReadRumorIDs)
    {
        ReadRumorIDs.Add(RumorID);

        // Rebuild ReadCountByTopic from the board DataAssets so the counts
        // are accurate for GetReadRumorCountForTopic() queries post-load.
        UVRumorData* RumorAsset = FindRumorOnAnyBoard(RumorID);
        if (RumorAsset != nullptr && !RumorAsset->Topic.IsNone())
        {
            int32& TopicCount = ReadCountByTopic.FindOrAdd(RumorAsset->Topic);
            ++TopicCount;

            // Rebuild UnlockedTopics for topics that were already past threshold at save time.
            if (TopicCount >= ValdruunConstants::RumorTopicUnlockThreshold)
            {
                UnlockedTopics.Add(RumorAsset->Topic);
            }
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Private Helpers
// ─────────────────────────────────────────────────────────────────────────────

void UVRumorBoard::CheckTopicThreshold(FName Topic)
{
    // Guard: if this topic already unlocked a hidden quest, don't fire again.
    if (UnlockedTopics.Contains(Topic))
    {
        return;
    }

    // Check whether the topic count has reached the unlock threshold.
    const int32* Count = ReadCountByTopic.Find(Topic);
    if (Count == nullptr || *Count < ValdruunConstants::RumorTopicUnlockThreshold)
    {
        return;
    }

    // Threshold crossed — find every UnlocksQuestFlag in the topic group and set it.
    // Iterate all boards to collect DataAssets matching this topic.
    bool bFoundAnyFlag = false;
    UVQuestManager* QM = GetQuestManager();

    for (auto& CityEntry : CityBoards)
    {
        for (const TObjectPtr<UVRumorData>& Rumor : CityEntry.Value)
        {
            if (Rumor == nullptr || Rumor->Topic != Topic)
            {
                continue;
            }

            // Only set flags that were explicitly authored (not NAME_None).
            if (!Rumor->UnlocksQuestFlag.IsNone() && QM != nullptr)
            {
                QM->SetFlag(Rumor->UnlocksQuestFlag, 1);
                bFoundAnyFlag = true;

                UE_LOG(LogTemp, Log, TEXT("VRumorBoard: Hidden Quest Chain unlocked "
                    "— Topic '%s', Flag '%s' set to 1."),
                    *Topic.ToString(), *Rumor->UnlocksQuestFlag.ToString());

                // Broadcast the unlock event so UI can show a "Hidden Quest Available" hint.
                OnHiddenQuestUnlocked.Broadcast(Topic, Rumor->UnlocksQuestFlag);
            }
        }
    }

    if (!bFoundAnyFlag)
    {
        UE_LOG(LogTemp, Warning, TEXT("VRumorBoard: Topic '%s' crossed threshold (%d reads) "
            "but no UVRumorData in any board has a non-None UnlocksQuestFlag for it."),
            *Topic.ToString(), ValdruunConstants::RumorTopicUnlockThreshold);
    }

    // Mark topic as unlocked to prevent duplicate fires.
    UnlockedTopics.Add(Topic);
}

UVRumorData* UVRumorBoard::FindRumorOnAnyBoard(FName InRumorID) const
{
    // Linear search across all city boards.
    // Boards are small (max RumorBoardSlotCount × num cities) so this is fine.
    for (const auto& CityEntry : CityBoards)
    {
        for (const TObjectPtr<UVRumorData>& Rumor : CityEntry.Value)
        {
            if (Rumor != nullptr && Rumor->RumorID == InRumorID)
            {
                return Rumor;
            }
        }
    }

    return nullptr;
}

void UVRumorBoard::HandleChapterChanged(int32 OldChapterIndex, int32 NewChapterIndex)
{
    // Clear all boards at the chapter boundary. Blueprint logic for each city will
    // call SetCityBoard() with the next chapter's rumor set.
    UE_LOG(LogTemp, Log, TEXT("VRumorBoard: Chapter %d → %d. Clearing all city boards "
        "for chapter-based rumor rotation."),
        OldChapterIndex, NewChapterIndex);

    ClearAllBoards();
}

UVQuestManager* UVRumorBoard::GetQuestManager() const
{
    // Lazy fetch from the owning game instance. Subsystems are stable for the
    // session lifetime so this pointer is safe to use immediately.
    UVQuestManager* QM = GetGameInstance()->GetSubsystem<UVQuestManager>();
    if (QM == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("VRumorBoard::GetQuestManager: VQuestManager subsystem "
            "not found. Decision flags for rumor reads will not be written."));
    }

    return QM;
}

int32 UVRumorBoard::GetCurrentChapterIndex() const
{
    // Fetch the current story chapter from VChapterStateMachine.
    // Fall back to chapter 0 if unavailable — this means no chapter-gated content
    // will be filtered, which is the safer failure mode (shows too much > too little).
    if (UVChapterStateMachine* CSM = GetGameInstance()->GetSubsystem<UVChapterStateMachine>())
    {
        return CSM->GetCurrentChapterIndex();
    }

    UE_LOG(LogTemp, Warning, TEXT("VRumorBoard::GetCurrentChapterIndex: "
        "VChapterStateMachine not found. Returning chapter 0 as fallback."));
    return 0;
}
