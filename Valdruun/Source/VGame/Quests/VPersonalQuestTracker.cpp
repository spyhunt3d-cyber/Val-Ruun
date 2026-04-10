#include "VPersonalQuestTracker.h"
#include "VQuestManager.h"
#include "../Companions/VApprovalSystem.h"
#include "../Companions/VCompanionManager.h"
#include "../Story/VChapterStateMachine.h"
#include "VGameConstants.h"
#include "Engine/GameInstance.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVPersonalQuestTracker::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to approval tier changes so quests unlock the moment a companion reaches
    // the required tier — no polling needed.
    if (UVApprovalSystem* AS = GetApprovalSystem())
    {
        AS->OnApprovalTierChanged.AddDynamic(this, &UVPersonalQuestTracker::HandleApprovalTierChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VPersonalQuestTracker: VApprovalSystem unavailable "
            "during Initialize. Personal quest unlocks on approval change will not fire."));
    }

    // Bind to chapter transitions so quests gated to a future chapter unlock as
    // soon as the player reaches that chapter.
    if (UVChapterStateMachine* CSM = GetChapterStateMachine())
    {
        CSM->OnChapterChanged.AddDynamic(this, &UVPersonalQuestTracker::HandleChapterChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VPersonalQuestTracker: VChapterStateMachine unavailable "
            "during Initialize. Chapter-gated personal quest unlocks will not fire."));
    }

    // Bind to decision flag changes so stage completions are detected the instant
    // a quest script sets the relevant ObjectiveFlag.
    if (UVQuestManager* QM = GetQuestManager())
    {
        QM->OnDecisionFlagChanged.AddDynamic(this, &UVPersonalQuestTracker::HandleDecisionFlagChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VPersonalQuestTracker: VQuestManager unavailable "
            "during Initialize. Personal quest stage advancement will not fire."));
    }
}

void UVPersonalQuestTracker::Deinitialize()
{
    // Remove all delegate bindings before destruction to avoid dangling callbacks.
    if (UVApprovalSystem* AS = GetApprovalSystem())
    {
        AS->OnApprovalTierChanged.RemoveDynamic(this, &UVPersonalQuestTracker::HandleApprovalTierChanged);
    }

    if (UVChapterStateMachine* CSM = GetChapterStateMachine())
    {
        CSM->OnChapterChanged.RemoveDynamic(this, &UVPersonalQuestTracker::HandleChapterChanged);
    }

    if (UVQuestManager* QM = GetQuestManager())
    {
        QM->OnDecisionFlagChanged.RemoveDynamic(this, &UVPersonalQuestTracker::HandleDecisionFlagChanged);
    }

    Super::Deinitialize();
}

// ─────────────────────────────────────────────────────────────────────────────
// Registration
// ─────────────────────────────────────────────────────────────────────────────

void UVPersonalQuestTracker::RegisterPersonalQuestData(UVPersonalQuestData* QuestData)
{
    // Validate: null or unnamed data assets are programmer errors.
    if (QuestData == nullptr)
    {
        UE_LOG(LogTemp, Warning, TEXT("VPersonalQuestTracker::RegisterPersonalQuestData: "
            "Called with null DataAsset — ignored."));
        return;
    }

    if (QuestData->CompanionID.IsNone())
    {
        UE_LOG(LogTemp, Warning, TEXT("VPersonalQuestTracker::RegisterPersonalQuestData: "
            "DataAsset has no CompanionID set — ignored."));
        return;
    }

    // Overwrite any existing entry for this companion (safe for BeginPlay re-registration).
    QuestDataMap.Add(QuestData->CompanionID, QuestData);
}

// ─────────────────────────────────────────────────────────────────────────────
// Unlock Checking
// ─────────────────────────────────────────────────────────────────────────────

void UVPersonalQuestTracker::CheckUnlockConditions()
{
    // Iterate all registered companion quests and unlock any that are now eligible.
    // This runs on every approval tier change and chapter change — it must stay fast.
    for (auto& Entry : QuestDataMap)
    {
        TryUnlockPersonalQuest(Entry.Key);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Queries
// ─────────────────────────────────────────────────────────────────────────────

bool UVPersonalQuestTracker::IsPersonalQuestActive(FName CompanionID) const
{
    // A quest is "active" when it has been unlocked and is not yet complete.
    return ActiveStages.Contains(CompanionID) && !CompletedPersonalQuests.Contains(CompanionID);
}

bool UVPersonalQuestTracker::IsPersonalQuestComplete(FName CompanionID) const
{
    // O(1) TSet lookup.
    return CompletedPersonalQuests.Contains(CompanionID);
}

FVPersonalQuestStage UVPersonalQuestTracker::GetCurrentStage(FName CompanionID) const
{
    // Return the active stage struct, or a default (invalid) struct if not active.
    const FName* ActiveStageID = ActiveStages.Find(CompanionID);
    if (ActiveStageID == nullptr || ActiveStageID->IsNone())
    {
        // Quest not active — return an empty stage. Caller should check IsPersonalQuestActive().
        return FVPersonalQuestStage{};
    }

    // Look up the stage in the DataAsset.
    const TObjectPtr<UVPersonalQuestData>* QuestAsset = QuestDataMap.Find(CompanionID);
    if (QuestAsset == nullptr || *QuestAsset == nullptr)
    {
        return FVPersonalQuestStage{};
    }

    for (const FVPersonalQuestStage& Stage : (*QuestAsset)->QuestStages)
    {
        if (Stage.StageID == *ActiveStageID)
        {
            return Stage;
        }
    }

    // StageID was set but not found in the DataAsset — log and return empty.
    UE_LOG(LogTemp, Warning, TEXT("VPersonalQuestTracker::GetCurrentStage: StageID '%s' "
        "for companion '%s' not found in registered DataAsset."),
        *ActiveStageID->ToString(), *CompanionID.ToString());

    return FVPersonalQuestStage{};
}

TArray<FName> UVPersonalQuestTracker::GetActivePersonalQuestCompanionIDs() const
{
    // Return all companions with quests in progress (unlocked and not yet complete).
    TArray<FName> Result;
    for (const auto& Entry : ActiveStages)
    {
        if (!CompletedPersonalQuests.Contains(Entry.Key))
        {
            Result.Add(Entry.Key);
        }
    }

    return Result;
}

TArray<FName> UVPersonalQuestTracker::GetCompletedPersonalQuestCompanionIDs() const
{
    // Convert TSet to TArray for serialization by VSaveManager.
    return CompletedPersonalQuests.Array();
}

// ─────────────────────────────────────────────────────────────────────────────
// Save / Load
// ─────────────────────────────────────────────────────────────────────────────

void UVPersonalQuestTracker::RestoreFromSaveData(const TMap<FName, FName>& SavedActiveStages,
                                                  const TArray<FName>& SavedCompleted)
{
    // Restore state without firing delegates or re-granting rewards.
    ActiveStages.Reset();
    CompletedPersonalQuests.Reset();
    UnlockedCompanions.Reset();

    // Restore active stages — also rebuild UnlockedCompanions from this data.
    for (const auto& Entry : SavedActiveStages)
    {
        ActiveStages.Add(Entry.Key, Entry.Value);
        UnlockedCompanions.Add(Entry.Key);
    }

    // Restore completed quests.
    for (const FName& CompanionID : SavedCompleted)
    {
        CompletedPersonalQuests.Add(CompanionID);
        UnlockedCompanions.Add(CompanionID); // completed quests were also unlocked
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Private Helpers
// ─────────────────────────────────────────────────────────────────────────────

void UVPersonalQuestTracker::TryUnlockPersonalQuest(FName CompanionID)
{
    // Guard: already unlocked or completed — nothing to do.
    if (UnlockedCompanions.Contains(CompanionID))
    {
        return;
    }

    // Guard: no DataAsset registered for this companion.
    TObjectPtr<UVPersonalQuestData>* QuestAsset = QuestDataMap.Find(CompanionID);
    if (QuestAsset == nullptr || *QuestAsset == nullptr)
    {
        return;
    }

    UVPersonalQuestData* Data = *QuestAsset;

    // Guard: no stages authored in the DataAsset (designer error).
    if (Data->QuestStages.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("VPersonalQuestTracker::TryUnlockPersonalQuest: "
            "Companion '%s' has no QuestStages in their DataAsset."), *CompanionID.ToString());
        return;
    }

    // Condition 1: companion must be recruited.
    UVCompanionManager* CM = GetCompanionManager();
    if (CM == nullptr || !CM->IsRecruited(CompanionID))
    {
        return;
    }

    // Condition 2: companion's approval must meet or exceed MinApprovalToUnlock.
    UVApprovalSystem* AS = GetApprovalSystem();
    if (AS == nullptr || AS->GetApproval(CompanionID) < Data->MinApprovalToUnlock)
    {
        return;
    }

    // Condition 3: the current chapter index must meet RequiredChapter.
    UVChapterStateMachine* CSM = GetChapterStateMachine();
    if (CSM == nullptr || CSM->GetCurrentChapterIndex() < Data->RequiredChapter)
    {
        return;
    }

    // All conditions met — unlock the quest by activating Stage 1.
    const FVPersonalQuestStage& FirstStage = Data->QuestStages[0];
    ActiveStages.Add(CompanionID, FirstStage.StageID);
    UnlockedCompanions.Add(CompanionID);

    UE_LOG(LogTemp, Log, TEXT("VPersonalQuestTracker: Personal quest unlocked "
        "for companion '%s'. Stage 1 active: '%s'."),
        *CompanionID.ToString(), *FirstStage.StageID.ToString());

    // Notify dialogue system and quest journal that this quest is now live.
    OnPersonalQuestStageUnlocked.Broadcast(CompanionID, FirstStage);
}

void UVPersonalQuestTracker::AdvanceStage(FName CompanionID,
                                           const FVPersonalQuestStage& CompletedStage,
                                           UVPersonalQuestData* QuestData)
{
    // Write the completed stage's NextStageFlag so quest scripts and save data
    // can confirm this stage was reached.
    if (!CompletedStage.NextStageFlag.IsNone())
    {
        if (UVQuestManager* QM = GetQuestManager())
        {
            QM->SetFlag(CompletedStage.NextStageFlag, 1);
        }
    }

    // Grant the stage's approval reward (base constant + per-stage override).
    const int32 TotalReward = ValdruunConstants::PersonalQuestStageBaseApprovalReward
                              + CompletedStage.ApprovalReward;
    if (TotalReward > 0)
    {
        if (UVApprovalSystem* AS = GetApprovalSystem())
        {
            AS->ModifyApproval(CompanionID, TotalReward);
        }
    }

    // Find the next stage in the DataAsset.
    bool bFoundCurrent = false;
    for (const FVPersonalQuestStage& Stage : QuestData->QuestStages)
    {
        if (bFoundCurrent)
        {
            // This is the next stage after the one that just completed.
            ActiveStages.Add(CompanionID, Stage.StageID);

            UE_LOG(LogTemp, Log, TEXT("VPersonalQuestTracker: Companion '%s' advanced to "
                "stage '%s'."), *CompanionID.ToString(), *Stage.StageID.ToString());

            // Notify dialogue system that a new stage is now active.
            OnPersonalQuestStageUnlocked.Broadcast(CompanionID, Stage);
            return;
        }

        if (Stage.StageID == CompletedStage.StageID)
        {
            bFoundCurrent = true;
        }
    }

    // Reached end of stage list — the completed stage was the final one.
    FinalizePersonalQuest(CompanionID, QuestData);
}

void UVPersonalQuestTracker::FinalizePersonalQuest(FName CompanionID,
                                                     UVPersonalQuestData* QuestData)
{
    // Remove the active stage entry — quest is complete.
    ActiveStages.Remove(CompanionID);
    CompletedPersonalQuests.Add(CompanionID);

    // Write the permanent completion flag to VQuestManager.
    // Flag name convention: "CompanionID_PersonalQuestDone" → 1.
    const FName CompletionFlag = FName(*FString::Printf(TEXT("%s_PersonalQuestDone"),
                                                         *CompanionID.ToString()));
    if (UVQuestManager* QM = GetQuestManager())
    {
        QM->SetFlag(CompletionFlag, 1);
    }

    UE_LOG(LogTemp, Log, TEXT("VPersonalQuestTracker: Personal quest completed for "
        "companion '%s'. Bond Item recipe '%s' unlocked."),
        *CompanionID.ToString(), *QuestData->CompletionReward.ToString());

    // Broadcast so the crafting system can make the Bond Item recipe available.
    OnPersonalQuestCompleted.Broadcast(CompanionID, QuestData->CompletionReward);
}

void UVPersonalQuestTracker::HandleApprovalTierChanged(FName CompanionID,
                                                        EVApprovalTier OldTier,
                                                        EVApprovalTier NewTier)
{
    // An approval tier change may push a companion over MinApprovalToUnlock.
    // Check ALL companions on each change — changing one companion's approval
    // cannot affect another's unlock conditions, so checking the changed companion
    // specifically is enough, but CheckUnlockConditions is cheap enough to run all.
    CheckUnlockConditions();
}

void UVPersonalQuestTracker::HandleChapterChanged(int32 OldChapterIndex,
                                                   int32 NewChapterIndex)
{
    // A chapter change may satisfy a RequiredChapter condition for one or more
    // companion quests. Run the full check so none are missed.
    CheckUnlockConditions();
}

void UVPersonalQuestTracker::HandleDecisionFlagChanged(FName FlagName, int32 NewValue)
{
    // Only non-zero flag values indicate objective completion.
    if (NewValue == 0)
    {
        return;
    }

    // Check every active stage's ObjectiveFlag against the changed flag name.
    // Active stages is small (max 8 entries) so linear scan is fine.
    for (const auto& Entry : ActiveStages)
    {
        const FName& CompanionID = Entry.Key;
        const FName& ActiveStageID = Entry.Value;

        // Skip completed quests — their stages should not be in ActiveStages, but guard anyway.
        if (CompletedPersonalQuests.Contains(CompanionID))
        {
            continue;
        }

        // Look up the current stage struct.
        const TObjectPtr<UVPersonalQuestData>* QuestAsset = QuestDataMap.Find(CompanionID);
        if (QuestAsset == nullptr || *QuestAsset == nullptr)
        {
            continue;
        }

        for (const FVPersonalQuestStage& Stage : (*QuestAsset)->QuestStages)
        {
            if (Stage.StageID != ActiveStageID)
            {
                continue;
            }

            // Found the active stage — check if the changed flag is its objective.
            if (Stage.ObjectiveFlag == FlagName)
            {
                UE_LOG(LogTemp, Log, TEXT("VPersonalQuestTracker: Stage '%s' objective "
                    "completed for companion '%s' (flag '%s' = %d)."),
                    *ActiveStageID.ToString(), *CompanionID.ToString(),
                    *FlagName.ToString(), NewValue);

                AdvanceStage(CompanionID, Stage, *QuestAsset);
            }

            // Stage found — no need to continue the inner loop.
            break;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Subsystem Accessors
// ─────────────────────────────────────────────────────────────────────────────

UVApprovalSystem* UVPersonalQuestTracker::GetApprovalSystem() const
{
    UVApprovalSystem* AS = GetGameInstance()->GetSubsystem<UVApprovalSystem>();
    if (AS == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("VPersonalQuestTracker::GetApprovalSystem: "
            "VApprovalSystem subsystem not found."));
    }
    return AS;
}

UVCompanionManager* UVPersonalQuestTracker::GetCompanionManager() const
{
    UVCompanionManager* CM = GetGameInstance()->GetSubsystem<UVCompanionManager>();
    if (CM == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("VPersonalQuestTracker::GetCompanionManager: "
            "VCompanionManager subsystem not found."));
    }
    return CM;
}

UVChapterStateMachine* UVPersonalQuestTracker::GetChapterStateMachine() const
{
    UVChapterStateMachine* CSM = GetGameInstance()->GetSubsystem<UVChapterStateMachine>();
    if (CSM == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("VPersonalQuestTracker::GetChapterStateMachine: "
            "VChapterStateMachine subsystem not found."));
    }
    return CSM;
}

UVQuestManager* UVPersonalQuestTracker::GetQuestManager() const
{
    UVQuestManager* QM = GetGameInstance()->GetSubsystem<UVQuestManager>();
    if (QM == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("VPersonalQuestTracker::GetQuestManager: "
            "VQuestManager subsystem not found."));
    }
    return QM;
}
