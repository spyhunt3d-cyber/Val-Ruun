#include "Story/VChapterStateMachine.h"
#include "Story/VChapterData.h"

// Subsystem headers  -  full includes here, only forward declarations in the .h
#include "Save/VSaveManager.h"
#include "World/VDifficultySubsystem.h"
#include "Quests/VQuestManager.h"
#include "Spawning/VSpawnManager.h"

// Engine constants used in this file
#include "VGameConstants.h"


// =============================================================================
// UGameInstanceSubsystem lifecycle
// =============================================================================

void UVChapterStateMachine::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Validate that all 10 chapter data assets are assigned and in index order.
    // This runs at startup so the designer sees the error immediately in the
    // Output Log, rather than getting a confusing crash mid-game on chapter transition.
    const int32 ExpectedChapterCount = ValdruunConstants::TotalGameChapters;

    if (ChapterDataAssets.Num() != ExpectedChapterCount)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VChapterStateMachine: ChapterDataAssets has %d entries but expected %d. "
                 "Assign all 10 UVChapterData assets in the Blueprint class defaults."),
            ChapterDataAssets.Num(), ExpectedChapterCount);
        return;
    }

    // Verify each asset is assigned and its ChapterIndex matches its array position.
    for (int32 Index = 0; Index < ExpectedChapterCount; ++Index)
    {
        const UVChapterData* Data = ChapterDataAssets[Index].Get();

        if (!Data)
        {
            UE_LOG(LogTemp, Error,
                TEXT("VChapterStateMachine: ChapterDataAssets[%d] is null. "
                     "Assign a UVChapterData asset for chapter %d."),
                Index, Index);
            continue;
        }

        if (Data->ChapterIndex != Index)
        {
            UE_LOG(LogTemp, Error,
                TEXT("VChapterStateMachine: ChapterDataAssets[%d] has ChapterIndex=%d. "
                     "The asset is out of order  -  index and ChapterIndex must match."),
                Index, Data->ChapterIndex);
        }
    }

    UE_LOG(LogTemp, Log, TEXT("VChapterStateMachine: Initialized. Current chapter: %d (Prologue)."),
        CurrentChapterIndex);
}


// =============================================================================
// CHAPTER TRANSITION  -  primary entry point
// =============================================================================

bool UVChapterStateMachine::RequestChapterAdvance()
{
    // Can't advance past the final chapter (index 9 = Finale).
    const int32 NextChapterIndex = CurrentChapterIndex + 1;
    if (NextChapterIndex >= ValdruunConstants::TotalGameChapters)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VChapterStateMachine: RequestChapterAdvance called at chapter %d (Finale). "
                 "No further chapters exist  -  call VGameFlowManager::CheckTrueEndingEligibility() instead."),
            CurrentChapterIndex);
        return false;
    }

    // Fetch and validate the current chapter's data asset.
    const UVChapterData* CurrentData = GetChapterData(CurrentChapterIndex);
    if (!CurrentData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VChapterStateMachine: RequestChapterAdvance  -  no data asset for chapter %d. "
                 "Assign the asset in Blueprint class defaults."),
            CurrentChapterIndex);
        return false;
    }

    // Step 1a: Check all quest flag prerequisites for the current chapter.
    // If any required flag is missing, the story isn't done  -  block the transition.
    if (!CheckCompletionFlags(CurrentData))
    {
        // CheckCompletionFlags already logged which flag is missing.
        return false;
    }

    // Step 1b: Chapter 7 special case  -  The Archon Hunt.
    // The player can defeat the 6 non-Voryn Archons in any order. The chapter
    // only ends when all 6 are done, regardless of quest flags.
    const int32 Chapter7Index = 7;
    if (CurrentChapterIndex == Chapter7Index && !AreAllArchonsDefeated())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VChapterStateMachine: Chapter 7 gate blocked  -  %d/%d Archons defeated. "
                 "All 6 non-Voryn Archons must be defeated before advancing to Chapter 8."),
            ArchonsDefeated, ValdruunConstants::ArchonsRequiredForChapter8);
        return false;
    }

    // All checks passed  -  run the full transition sequence.
    AdvanceToChapter(NextChapterIndex);
    return true;
}


void UVChapterStateMachine::SetChapterDirect(int32 InChapterIndex)
{
    // Clamp to the valid chapter range so a bad save value can't crash the game.
    const int32 ClampedIndex = FMath::Clamp(InChapterIndex, 0, ValdruunConstants::TotalGameChapters - 1);

    if (ClampedIndex != InChapterIndex)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VChapterStateMachine: SetChapterDirect received out-of-range index %d  -  clamped to %d."),
            InChapterIndex, ClampedIndex);
    }

    CurrentChapterIndex = ClampedIndex;

    // Keep VDifficultySubsystem in sync so enemy scaling is correct immediately
    // after a save is loaded. VDifficultySubsystem uses 1-based chapter numbers.
    UVDifficultySubsystem* DiffSys = GetDifficultySubsystem();
    if (DiffSys)
    {
        DiffSys->SetCurrentChapter(CurrentChapterIndex + 1);
    }

    // Reset Archon count if loading into Chapter 7  -  the save system will
    // restore the correct count separately (Phase 9 save wiring).
    if (CurrentChapterIndex == 7)
    {
        ArchonsDefeated = 0;
    }

    UE_LOG(LogTemp, Log,
        TEXT("VChapterStateMachine: SetChapterDirect  -  chapter restored to %d (save load path)."),
        CurrentChapterIndex);
}


// =============================================================================
// CHAPTER QUERIES
// =============================================================================

int32 UVChapterStateMachine::GetCurrentChapterIndex() const
{
    return CurrentChapterIndex;
}


UVChapterData* UVChapterStateMachine::GetCurrentChapterData() const
{
    return GetChapterData(CurrentChapterIndex);
}


UVChapterData* UVChapterStateMachine::GetChapterData(int32 InChapterIndex) const
{
    // Bounds check  -  return null for invalid indices rather than asserting.
    // Callers should check the return value before using it.
    if (!ChapterDataAssets.IsValidIndex(InChapterIndex))
    {
        UE_LOG(LogTemp, Error,
            TEXT("VChapterStateMachine: GetChapterData(%d)  -  index out of range (array size: %d)."),
            InChapterIndex, ChapterDataAssets.Num());
        return nullptr;
    }

    UVChapterData* Data = ChapterDataAssets[InChapterIndex].Get();
    if (!Data)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VChapterStateMachine: ChapterDataAssets[%d] is null  -  assign the asset in Blueprint class defaults."),
            InChapterIndex);
    }

    return Data;
}


bool UVChapterStateMachine::IsChapterComplete(int32 InChapterIndex) const
{
    // Get the chapter data to find its completion flag name.
    const UVChapterData* Data = GetChapterData(InChapterIndex);
    if (!Data)
    {
        return false;
    }

    // A chapter with no completion flag is treated as not complete.
    if (Data->CompletionFlag.IsNone())
    {
        return false;
    }

    // Check if VQuestManager has the completion flag set to non-zero.
    const UVQuestManager* QuestMgr = GetQuestManager();
    if (!QuestMgr)
    {
        return false;
    }

    return QuestMgr->GetFlag(Data->CompletionFlag) != 0;
}


// =============================================================================
// CHAPTER 7  -  THE ARCHON HUNT
// =============================================================================

void UVChapterStateMachine::NotifyArchonDefeated()
{
    // Only count Archon defeats during Chapter 7 (The Archon Hunt).
    // Calls outside this chapter are silently ignored.
    const int32 Chapter7Index = 7;
    if (CurrentChapterIndex != Chapter7Index)
    {
        return;
    }

    // Do not exceed the required count  -  the gate is already open if we're at 6.
    if (ArchonsDefeated >= ValdruunConstants::ArchonsRequiredForChapter8)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VChapterStateMachine: NotifyArchonDefeated called but all %d Archons are already recorded as defeated."),
            ValdruunConstants::ArchonsRequiredForChapter8);
        return;
    }

    ++ArchonsDefeated;

    UE_LOG(LogTemp, Log,
        TEXT("VChapterStateMachine: Archon defeated  -  %d/%d. %s"),
        ArchonsDefeated,
        ValdruunConstants::ArchonsRequiredForChapter8,
        AreAllArchonsDefeated()
            ? TEXT("All Archons defeated  -  Chapter 7 gate is now open.")
            : TEXT("Gate still locked."));
}


int32 UVChapterStateMachine::GetArchonsDefeated() const
{
    return ArchonsDefeated;
}


bool UVChapterStateMachine::AreAllArchonsDefeated() const
{
    return ArchonsDefeated >= ValdruunConstants::ArchonsRequiredForChapter8;
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

bool UVChapterStateMachine::CheckCompletionFlags(const UVChapterData* InChapterData) const
{
    // A chapter with no required flags always passes (e.g. Prologue).
    if (InChapterData->RequiredQuestFlags.IsEmpty())
    {
        return true;
    }

    const UVQuestManager* QuestMgr = GetQuestManager();
    if (!QuestMgr)
    {
        // Can't check flags without VQuestManager  -  fail safe, block the transition.
        UE_LOG(LogTemp, Error,
            TEXT("VChapterStateMachine: CheckCompletionFlags  -  VQuestManager not found. "
                 "Chapter transition blocked."));
        return false;
    }

    bool bAllFlagsMet = true;

    // Check each required flag. A value of 0 means "not set / not done".
    for (const FName& FlagName : InChapterData->RequiredQuestFlags)
    {
        const int32 FlagValue = QuestMgr->GetFlag(FlagName);
        if (FlagValue == 0)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VChapterStateMachine: Chapter %d completion blocked  -  required flag '%s' is not set (value: 0)."),
                CurrentChapterIndex, *FlagName.ToString());
            bAllFlagsMet = false;
            // Continue checking all flags so the log shows every missing one at once.
        }
    }

    return bAllFlagsMet;
}


void UVChapterStateMachine::AdvanceToChapter(int32 NewChapterIndex)
{
    const int32 OldChapterIndex = CurrentChapterIndex;

    // Fetch the incoming chapter's data  -  needed for steps 2, 3, 5, 6, 9.
    UVChapterData* NewChapterData = GetChapterData(NewChapterIndex);
    if (!NewChapterData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VChapterStateMachine: AdvanceToChapter(%d)  -  data asset is missing. "
                 "Transition aborted to prevent data loss."),
            NewChapterIndex);
        return;
    }

    // Fetch the old chapter data so we can write its completion flag in step 9.
    UVChapterData* OldChapterData = GetChapterData(OldChapterIndex);

    UE_LOG(LogTemp, Log,
        TEXT("VChapterStateMachine: Beginning chapter transition %d → %d ('%s')."),
        OldChapterIndex, NewChapterIndex, *NewChapterData->ChapterTitle.ToString());

    // ------------------------------------------------------------------
    // Step 2: Broadcast OnChapterTransitionBegin so the UI can show the
    // kingdom name card cinematic (the chapter title card overlay).
    // The save and difficulty update happen AFTER this so the cinematic
    // can start playing while the backend work finishes.
    // ------------------------------------------------------------------
    OnChapterTransitionBegin.Broadcast(OldChapterIndex, NewChapterData);

    // ------------------------------------------------------------------
    // Step 3: Auto-save via VSaveManager.
    // Always fires on chapter transition regardless of dirty state.
    // Passes the new chapter index and its title for the save slot display.
    // ------------------------------------------------------------------
    UVSaveManager* SaveMgr = GetSaveManager();
    if (SaveMgr)
    {
        SaveMgr->NotifyChapterTransition(NewChapterIndex, NewChapterData->ChapterTitle.ToString());
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("VChapterStateMachine: Step 3  -  VSaveManager not found. Chapter auto-save skipped."));
    }

    // ------------------------------------------------------------------
    // Step 4: Update CurrentChapterIndex and notify VDifficultySubsystem.
    // VDifficultySubsystem uses 1-based chapter numbers (Prologue = 1),
    // so we pass NewChapterIndex + 1.
    // Enemy scaling for the new chapter takes effect immediately.
    // ------------------------------------------------------------------
    CurrentChapterIndex = NewChapterIndex;

    UVDifficultySubsystem* DiffSys = GetDifficultySubsystem();
    if (DiffSys)
    {
        // +1 converts from 0-based (this system) to 1-based (VDifficultySubsystem).
        DiffSys->SetCurrentChapter(CurrentChapterIndex + 1);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("VChapterStateMachine: Step 4  -  VDifficultySubsystem not found. Enemy scaling not updated."));
    }

    // ------------------------------------------------------------------
    // Step 5: Record unlocked zones.
    // Zone access is gated by VZoneData::RequiredChapter checked at runtime
    // in VZoneManager  -  no explicit unlock call is needed here.
    // We log the newly available zones for debugging. VNPCManager and
    // VZoneManager will automatically re-evaluate their RequiredChapter
    // gates when VGameFlowManager broadcasts OnChapterTransition (which
    // the caller should fire after RequestChapterAdvance returns true).
    // ------------------------------------------------------------------
    if (!NewChapterData->UnlockedZones.IsEmpty())
    {
        for (const FName& ZoneID : NewChapterData->UnlockedZones)
        {
            UE_LOG(LogTemp, Log,
                TEXT("VChapterStateMachine: Step 5  -  Zone now accessible: '%s' (chapter gate met)."),
                *ZoneID.ToString());
        }
    }

    // ------------------------------------------------------------------
    // Step 6: Record unlocked NPCs.
    // NPC availability is driven by UVNPCData::RequiredChapter  -  VNPCManager's
    // HandleChapterTransition (bound to VGameFlowManager::OnChapterTransition)
    // will show/hide them automatically after the caller fires BeginChapterTransition.
    // We log new NPCs here for debugging.
    // ------------------------------------------------------------------
    if (!NewChapterData->UnlockedNPCs.IsEmpty())
    {
        for (const FName& NPCID : NewChapterData->UnlockedNPCs)
        {
            UE_LOG(LogTemp, Log,
                TEXT("VChapterStateMachine: Step 6  -  NPC now available: '%s' (chapter gate met)."),
                *NPCID.ToString());
        }
    }

    // ------------------------------------------------------------------
    // Step 7: Refresh spawn tables via VSpawnManager.
    // Repopulates all volumes with EVRespawnCondition::OnChapterTransition
    // so the new chapter's enemy pools appear in the world immediately.
    // Boss zones are automatically skipped by VSpawnManager (bosses never respawn).
    // ------------------------------------------------------------------
    UVSpawnManager* SpawnMgr = GetSpawnManager();
    if (SpawnMgr)
    {
        SpawnMgr->TriggerChapterTransitionRespawn();
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("VChapterStateMachine: Step 7  -  VSpawnManager not found. Spawn tables not refreshed."));
    }

    // ------------------------------------------------------------------
    // Step 8: Broadcast OnChapterChanged.
    // At this point the chapter index, difficulty scaling, and spawn tables
    // are all settled. UI systems (quest log, minimap, bestiary) bind here
    // to refresh their display with the new chapter's content.
    // ------------------------------------------------------------------
    OnChapterChanged.Broadcast(OldChapterIndex, CurrentChapterIndex);

    // ------------------------------------------------------------------
    // Step 9: Set the completion flag on the chapter we just left.
    // This permanently records in VQuestManager that the old chapter ended.
    // Other systems can read VQuestManager::GetFlag("ChapterN_Complete") to
    // check whether a chapter has been completed (dialogue, NG+ gating, etc.).
    // ------------------------------------------------------------------
    if (OldChapterData)
    {
        if (!OldChapterData->CompletionFlag.IsNone())
        {
            UVQuestManager* QuestMgr = GetQuestManager();
            if (QuestMgr)
            {
                QuestMgr->SetFlag(OldChapterData->CompletionFlag, 1);

                UE_LOG(LogTemp, Log,
                    TEXT("VChapterStateMachine: Step 9  -  Set completion flag '%s' = 1 for chapter %d."),
                    *OldChapterData->CompletionFlag.ToString(), OldChapterIndex);
            }
            else
            {
                UE_LOG(LogTemp, Error,
                    TEXT("VChapterStateMachine: Step 9  -  VQuestManager not found. "
                         "CompletionFlag '%s' not written. This will break True Ending checks."),
                    *OldChapterData->CompletionFlag.ToString());
            }
        }
        else
        {
            // A missing completion flag is a designer error  -  log it loudly.
            UE_LOG(LogTemp, Warning,
                TEXT("VChapterStateMachine: Step 9  -  Chapter %d data has no CompletionFlag set. "
                     "Assign a CompletionFlag in the UVChapterData asset."),
                OldChapterIndex);
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("VChapterStateMachine: 9-step transition complete. Now in chapter %d ('%s'). "
             "Call VGameFlowManager::BeginChapterTransition() to load the destination level."),
        CurrentChapterIndex, *NewChapterData->ChapterTitle.ToString());
}


// =============================================================================
// SUBSYSTEM ACCESSORS
// =============================================================================

UVSaveManager* UVChapterStateMachine::GetSaveManager() const
{
    // GetGameInstance() is safe on a GameInstanceSubsystem  -  it's always valid.
    UVSaveManager* SaveMgr = GetGameInstance()->GetSubsystem<UVSaveManager>();
    if (!SaveMgr)
    {
        UE_LOG(LogTemp, Error, TEXT("VChapterStateMachine: VSaveManager subsystem not found."));
    }
    return SaveMgr;
}


UVDifficultySubsystem* UVChapterStateMachine::GetDifficultySubsystem() const
{
    UVDifficultySubsystem* DiffSys = GetGameInstance()->GetSubsystem<UVDifficultySubsystem>();
    if (!DiffSys)
    {
        UE_LOG(LogTemp, Error, TEXT("VChapterStateMachine: VDifficultySubsystem subsystem not found."));
    }
    return DiffSys;
}


UVQuestManager* UVChapterStateMachine::GetQuestManager() const
{
    UVQuestManager* QuestMgr = GetGameInstance()->GetSubsystem<UVQuestManager>();
    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Error, TEXT("VChapterStateMachine: VQuestManager subsystem not found."));
    }
    return QuestMgr;
}


UVSpawnManager* UVChapterStateMachine::GetSpawnManager() const
{
    UVSpawnManager* SpawnMgr = GetGameInstance()->GetSubsystem<UVSpawnManager>();
    if (!SpawnMgr)
    {
        UE_LOG(LogTemp, Error, TEXT("VChapterStateMachine: VSpawnManager subsystem not found."));
    }
    return SpawnMgr;
}
