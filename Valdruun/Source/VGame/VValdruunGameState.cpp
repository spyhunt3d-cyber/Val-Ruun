#include "VValdruunGameState.h"
#include "Combat/VBattleManager.h"

// =============================================================================
// FLOW STATE
// =============================================================================

void AVValdruunGameState::SetFlowState(EVGameFlowState NewState)
{
    // Don't broadcast or update if the state isn't actually changing.
    // Avoids spurious delegate calls that could cause UI re-layouts.
    if (NewState == CurrentFlowState)
    {
        return;
    }

    // Cache the old state before updating, so the delegate receives both values.
    // Blueprint listeners can compare OldState and NewState to decide what to show.
    EVGameFlowState OldState = CurrentFlowState;
    CurrentFlowState = NewState;

    // Notify all in-level Blueprint and C++ listeners.
    // VHUD Blueprint uses this to show/hide the reward screen, game over screen, etc.
    OnFlowStateChanged.Broadcast(OldState, NewState);
}

EVGameFlowState AVValdruunGameState::GetFlowState() const
{
    return CurrentFlowState;
}

bool AVValdruunGameState::IsInGameplay() const
{
    // Returns true for the two states where normal world interaction is possible.
    // Everything else (menus, cutscenes, transitions, game over) is "not in gameplay."
    return CurrentFlowState == EVGameFlowState::Exploring
        || CurrentFlowState == EVGameFlowState::Combat;
}


// =============================================================================
// CHAPTER
// =============================================================================

void AVValdruunGameState::SetCurrentChapter(int32 NewChapter)
{
    // Skip broadcast if the chapter isn't actually changing.
    // This can happen if SyncChapterToLevelSystems() is called on a load
    // where the chapter hasn't advanced.
    if (NewChapter == CurrentChapter)
    {
        return;
    }

    int32 OldChapter = CurrentChapter;
    CurrentChapter   = NewChapter;

    // Notify the chapter announcement overlay (Phase 57) so it can display
    // the full-screen chapter title card.
    OnChapterChanged.Broadcast(OldChapter, NewChapter);
}

int32 AVValdruunGameState::GetCurrentChapter() const
{
    return CurrentChapter;
}


// =============================================================================
// LAST INN
// =============================================================================

void AVValdruunGameState::SetLastInnName(FName InnName)
{
    // Record this inn as the latest rest point for game-over recovery.
    // Called by inn-rest trigger volumes when the player pays for a room.
    // On The Nullborn (Hard), a game over returns the player here instead of
    // a generic respawn (UVGameFlowManager::NotifyGameOverReturnToInn).
    LastInnName = InnName;
}

FName AVValdruunGameState::GetLastInnName() const
{
    return LastInnName;
}


// =============================================================================
// BATTLE MANAGER (Phase 86)
// =============================================================================

UVBattleManager* AVValdruunGameState::GetBattleManager() const
{
    // Walk up to the GameInstance to reach the subsystem.
    // This is the standard UE5 subsystem access pattern from within a level object.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVValdruunGameState::GetBattleManager — GameInstance is null."));
        return nullptr;
    }
    return GI->GetSubsystem<UVBattleManager>();
}
