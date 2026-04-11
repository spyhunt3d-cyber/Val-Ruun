#include "VQuestManager.h"
#include "VGameConstants.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVQuestManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    ActiveQuests.Empty();
    CompletedQuests.Empty();
    DecisionFlags.Empty();
    FirstCityVisits.Empty();

    UE_LOG(LogTemp, Log,
        TEXT("UVQuestManager: Initialized. All quest state cleared. "
             "VSaveManager will restore saved data on load."));
}


// =============================================================================
// QUEST LIFECYCLE
// =============================================================================

bool UVQuestManager::StartQuest(UVQuestData* InQuestData)
{
    if (!InQuestData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVQuestManager::StartQuest  -  InQuestData is null. Cannot start quest."));
        return false;
    }

    if (!CanStartQuest(InQuestData))
    {
        // CanStartQuest already logs the specific reason.
        return false;
    }

    // Create a new quest instance and add it to the active list.
    FVQuestInstance NewInstance;
    NewInstance.QuestData   = InQuestData;
    NewInstance.bIsCompleted = false;

    ActiveQuests.Add(NewInstance);

    UE_LOG(LogTemp, Log,
        TEXT("UVQuestManager: Started quest '%s' (%d objective(s))."),
        *InQuestData->QuestID.ToString(),
        InQuestData->ObjectiveIDs.Num());

    OnQuestStarted.Broadcast(InQuestData->QuestID);
    return true;
}

bool UVQuestManager::CanStartQuest(const UVQuestData* InQuestData) const
{
    if (!InQuestData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestManager::CanStartQuest  -  InQuestData is null."));
        return false;
    }

    // Block if already active.
    if (IsQuestActive(InQuestData->QuestID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVQuestManager::CanStartQuest  -  Quest '%s' is already active."),
            *InQuestData->QuestID.ToString());
        return false;
    }

    // Block if already completed.
    if (IsQuestComplete(InQuestData->QuestID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVQuestManager::CanStartQuest  -  Quest '%s' is already completed."),
            *InQuestData->QuestID.ToString());
        return false;
    }

    // Check all prerequisite flags. Every listed flag must match exactly.
    for (const TPair<FName, int32>& Prereq : InQuestData->PrerequisiteFlags)
    {
        const int32 CurrentValue = GetFlag(Prereq.Key);
        if (CurrentValue != Prereq.Value)
        {
            UE_LOG(LogTemp, Verbose,
                TEXT("UVQuestManager::CanStartQuest  -  Quest '%s' requires flag '%s' = %d "
                     "(current value: %d). Prerequisite not met."),
                *InQuestData->QuestID.ToString(),
                *Prereq.Key.ToString(),
                Prereq.Value,
                CurrentValue);
            return false;
        }
    }

    return true;
}

bool UVQuestManager::CompleteObjective(FName QuestID, FName ObjectiveID)
{
    const int32 Index = FindActiveQuestIndex(QuestID);
    if (Index == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestManager::CompleteObjective  -  Quest '%s' is not active. "
                 "Start the quest before completing objectives."),
            *QuestID.ToString());
        return false;
    }

    FVQuestInstance& Instance = ActiveQuests[Index];

    // Guard: objective must exist in the quest definition.
    if (!Instance.QuestData->ObjectiveIDs.Contains(ObjectiveID))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVQuestManager::CompleteObjective  -  ObjectiveID '%s' does not exist "
                 "in quest '%s'. Check the DataAsset's ObjectiveIDs array."),
            *ObjectiveID.ToString(), *QuestID.ToString());
        return false;
    }

    // No-op if already completed.
    if (Instance.CompletedObjectiveIDs.Contains(ObjectiveID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVQuestManager::CompleteObjective  -  Objective '%s' in quest '%s' is already done."),
            *ObjectiveID.ToString(), *QuestID.ToString());
        return false;
    }

    Instance.CompletedObjectiveIDs.Add(ObjectiveID);

    UE_LOG(LogTemp, Log,
        TEXT("UVQuestManager: Completed objective '%s' in quest '%s' (%d / %d objectives done)."),
        *ObjectiveID.ToString(),
        *QuestID.ToString(),
        Instance.CompletedObjectiveIDs.Num(),
        Instance.QuestData->ObjectiveIDs.Num());

    OnObjectiveCompleted.Broadcast(QuestID, ObjectiveID);

    // Auto-complete the quest when all objectives are done.
    const bool bAllDone =
        (Instance.CompletedObjectiveIDs.Num() == Instance.QuestData->ObjectiveIDs.Num());

    if (bAllDone)
    {
        FinalizeQuestCompletion(Index);
    }

    return true;
}

bool UVQuestManager::ForceCompleteQuest(FName QuestID)
{
    const int32 Index = FindActiveQuestIndex(QuestID);
    if (Index == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestManager::ForceCompleteQuest  -  Quest '%s' is not active."),
            *QuestID.ToString());
        return false;
    }

    FinalizeQuestCompletion(Index);
    return true;
}


// =============================================================================
// QUEST QUERIES
// =============================================================================

bool UVQuestManager::IsQuestActive(FName QuestID) const
{
    return FindActiveQuestIndex(QuestID) != INDEX_NONE;
}

bool UVQuestManager::IsQuestComplete(FName QuestID) const
{
    return CompletedQuests.Contains(QuestID);
}

FVQuestInstance UVQuestManager::GetActiveQuestInstance(FName QuestID) const
{
    const int32 Index = FindActiveQuestIndex(QuestID);
    if (Index == INDEX_NONE)
    {
        return FVQuestInstance();   // Empty (IsValid() == false)
    }
    return ActiveQuests[Index];
}

TArray<FVQuestInstance> UVQuestManager::GetAllActiveQuests() const
{
    return ActiveQuests;
}

TArray<FName> UVQuestManager::GetAllCompletedQuestIDs() const
{
    return CompletedQuests.Array();
}

bool UVQuestManager::IsObjectiveComplete(FName QuestID, FName ObjectiveID) const
{
    const int32 Index = FindActiveQuestIndex(QuestID);
    if (Index == INDEX_NONE)
    {
        return false;   // Quest not active  -  treat objective as not done.
    }
    return ActiveQuests[Index].CompletedObjectiveIDs.Contains(ObjectiveID);
}


// =============================================================================
// DECISION FLAGS
// =============================================================================

void UVQuestManager::SetFlag(FName FlagName, int32 Value)
{
    if (FlagName.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVQuestManager::SetFlag  -  FlagName is None. Ignoring."));
        return;
    }

    const int32* Existing = DecisionFlags.Find(FlagName);
    const bool bIsNewFlag = (Existing == nullptr);
    const int32 OldValue  = Existing ? *Existing : 0;

    DecisionFlags.FindOrAdd(FlagName) = Value;

    UE_LOG(LogTemp, Log,
        TEXT("UVQuestManager: Flag '%s' set to %d (was %d%s)."),
        *FlagName.ToString(),
        Value,
        OldValue,
        bIsNewFlag ? TEXT(", new flag") : TEXT(""));

    // Notify VSaveManager (and any listener) that a flag changed.
    // This is especially important for True Ending flags.
    OnDecisionFlagChanged.Broadcast(FlagName, Value);
}

int32 UVQuestManager::GetFlag(FName FlagName) const
{
    // Returns 0 for any flag that has never been set.
    // 0 always means "not triggered / default state."
    const int32* ValuePtr = DecisionFlags.Find(FlagName);
    return ValuePtr ? *ValuePtr : 0;
}

bool UVQuestManager::HasFlag(FName FlagName) const
{
    // Use this when 0 is a meaningful value and you need to distinguish
    // "player chose option 0" from "flag was never set."
    return DecisionFlags.Contains(FlagName);
}

TMap<FName, int32> UVQuestManager::GetAllDecisionFlags() const
{
    return DecisionFlags;
}


// =============================================================================
// TRUE ENDING
// =============================================================================

bool UVQuestManager::IsTrueEndingEligible() const
{
    // True Ending requires ALL three of these flags (GDD § 12.2):
    //
    //   1. KaelBossFight_Path == 2  →  Path C chosen during Kael's final fight
    //   2. KaelsEmber_Obtained == 1 →  Kael's Ember key item was obtained
    //   3. TrueEnding_Eligible == 1 →  Manually set by the story at the correct scene
    //
    // Companion Bond checks and Noxvael dossier delivery must be verified
    // separately by VApprovalSystem and VInventoryComponent respectively  - 
    // those systems are not available here without circular includes.

    const bool bPathC        = (GetFlag(FName("KaelBossFight_Path"))  == 2);
    const bool bEmberObtained = (GetFlag(FName("KaelsEmber_Obtained")) == 1);
    const bool bEligible      = (GetFlag(FName("TrueEnding_Eligible")) == 1);

    if (!bPathC || !bEmberObtained || !bEligible)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVQuestManager::IsTrueEndingEligible  -  Not eligible. "
                 "KaelBossFight_Path=%d (need 2), KaelsEmber_Obtained=%d (need 1), "
                 "TrueEnding_Eligible=%d (need 1)."),
            GetFlag(FName("KaelBossFight_Path")),
            GetFlag(FName("KaelsEmber_Obtained")),
            GetFlag(FName("TrueEnding_Eligible")));
    }

    return bPathC && bEmberObtained && bEligible;
}


// =============================================================================
// CITY VISIT TRACKING
// =============================================================================

bool UVQuestManager::RecordCityVisit(FName CityID)
{
    if (CityID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVQuestManager::RecordCityVisit  -  CityID is None."));
        return false;
    }

    if (FirstCityVisits.Contains(CityID))
    {
        return false;   // Already visited  -  no auto-save needed.
    }

    FirstCityVisits.Add(CityID);

    UE_LOG(LogTemp, Log,
        TEXT("UVQuestManager: First visit to city '%s' recorded. Auto-save should trigger."),
        *CityID.ToString());

    return true;   // New visit  -  caller (VSaveManager) should fire auto-save.
}

bool UVQuestManager::HasVisitedCity(FName CityID) const
{
    return FirstCityVisits.Contains(CityID);
}

TArray<FName> UVQuestManager::GetAllFirstCityVisitIDs() const
{
    // Convert TSet to TArray for serialization  -  TSet is not directly
    // serializable as a UPROPERTY in save game objects.
    return FirstCityVisits.Array();
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVQuestManager::RestoreFromSaveData(const TArray<FName>& SavedCompletedQuests,
                                         const TMap<FName, int32>& SavedDecisionFlags,
                                         const TArray<FName>& SavedCityVisits)
{
    // Clear current state before restoring.
    ActiveQuests.Empty();
    CompletedQuests.Empty();
    DecisionFlags.Empty();
    FirstCityVisits.Empty();

    // Restore completed quests.
    for (const FName& QuestID : SavedCompletedQuests)
    {
        CompletedQuests.Add(QuestID);
    }

    // Restore ALL decision flags exactly as saved  -  no filtering.
    // These flags are authoritative history and must not be modified on load.
    DecisionFlags = SavedDecisionFlags;

    // Restore city visits.
    for (const FName& CityID : SavedCityVisits)
    {
        FirstCityVisits.Add(CityID);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVQuestManager: Restored %d completed quest(s), %d decision flag(s), "
             "%d city visit(s) from save."),
        CompletedQuests.Num(),
        DecisionFlags.Num(),
        FirstCityVisits.Num());
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

int32 UVQuestManager::FindActiveQuestIndex(FName QuestID) const
{
    for (int32 i = 0; i < ActiveQuests.Num(); ++i)
    {
        const FVQuestInstance& Instance = ActiveQuests[i];
        if (Instance.IsValid() && Instance.QuestData->QuestID == QuestID)
        {
            return i;
        }
    }
    return INDEX_NONE;
}

void UVQuestManager::FinalizeQuestCompletion(int32 QuestIndex)
{
    if (!ActiveQuests.IsValidIndex(QuestIndex))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVQuestManager::FinalizeQuestCompletion  -  QuestIndex %d out of range."),
            QuestIndex);
        return;
    }

    FVQuestInstance& Instance = ActiveQuests[QuestIndex];
    if (!Instance.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVQuestManager::FinalizeQuestCompletion  -  Quest at index %d has null QuestData."),
            QuestIndex);
        return;
    }

    const FName QuestID = Instance.QuestData->QuestID;
    Instance.bIsCompleted = true;

    UE_LOG(LogTemp, Log,
        TEXT("UVQuestManager: Quest '%s' completed."),
        *QuestID.ToString());

    // Apply all flags from FlagsSetOnComplete.
    // This is how story choices (True Ending flags, etc.) are written.
    for (const TPair<FName, int32>& FlagEntry : Instance.QuestData->FlagsSetOnComplete)
    {
        SetFlag(FlagEntry.Key, FlagEntry.Value);
    }

    // Move to the completed set and remove from active list.
    CompletedQuests.Add(QuestID);
    ActiveQuests.RemoveAt(QuestIndex);

    // If the completing quest was being tracked, clear the tracker so the HUD
    // strip doesn't linger showing a quest the player no longer has active.
    if (TrackedQuestID == QuestID)
    {
        SetTrackedQuest(NAME_None);
    }

    // Broadcast completion AFTER flag writes so listeners see the updated flag state.
    OnQuestCompleted.Broadcast(QuestID);
}


// =============================================================================
// TRACKED QUEST
// =============================================================================

void UVQuestManager::SetTrackedQuest(FName QuestID)
{
    // No-op if the tracked quest is already this ID.
    if (TrackedQuestID == QuestID)
    {
        return;
    }

    // Guard: if a non-None QuestID is given, it must be currently active.
    if (!QuestID.IsNone() && !IsQuestActive(QuestID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVQuestManager::SetTrackedQuest — QuestID '%s' is not active. "
                 "Clearing tracked quest instead."),
            *QuestID.ToString());
        QuestID = NAME_None;
    }

    TrackedQuestID = QuestID;
    OnTrackedQuestChanged.Broadcast(TrackedQuestID);

    UE_LOG(LogTemp, Log,
        TEXT("UVQuestManager: Tracked quest changed to '%s'."),
        *TrackedQuestID.ToString());
}

FName UVQuestManager::GetTrackedQuestID() const
{
    return TrackedQuestID;
}

FVQuestInstance UVQuestManager::GetTrackedQuestInstance() const
{
    if (TrackedQuestID.IsNone())
    {
        // No quest tracked — return an invalid default instance.
        // Caller checks IsValid() before using the result.
        return FVQuestInstance{};
    }

    return GetActiveQuestInstance(TrackedQuestID);
}
