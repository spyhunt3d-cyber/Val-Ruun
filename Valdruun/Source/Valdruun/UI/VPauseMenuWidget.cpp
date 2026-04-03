#include "VPauseMenuWidget.h"

#include "VValdruunGameInstance.h"
#include "Save/VSaveManager.h"


// ─────────────────────────────────────────────────────────────────────────────
// UUSERWIDGET LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVPauseMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Pause playtime while the pause menu is open. Resume happens in NativeDestruct
    // (if the player resumes) or in ExecuteReturnToMenu (if the player quits).
    if (UVValdruunGameInstance* GameInst = GetGameInst())
    {
        if (UVSaveManager* SaveMgr = GameInst->GetSaveManager())
        {
            SaveMgr->PausePlaytimeTracking();
            bPausedPlaytime = true;

            // Cache the dirty state for Blueprint to style the "Resume" button
            // or show a dot indicator on the Save option.
            bHasUnsavedChanges = SaveMgr->IsDirty();
        }
    }
}

void UVPauseMenuWidget::NativeDestruct()
{
    // Only resume playtime if we paused it (and we're returning to gameplay,
    // not transitioning to another level). ReturnToMain/LoadGame paths do not
    // need to resume because the level load will reset the tracker.
    if (bPausedPlaytime)
    {
        if (UVValdruunGameInstance* GameInst = GetGameInst())
        {
            if (UVSaveManager* SaveMgr = GameInst->GetSaveManager())
            {
                SaveMgr->StartPlaytimeTracking();
            }
        }
        bPausedPlaytime = false;
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// BUTTON HANDLERS
// ─────────────────────────────────────────────────────────────────────────────

void UVPauseMenuWidget::OnResumePressed()
{
    // Remove this widget from the viewport. NativeDestruct resumes playtime.
    RemoveFromParent();
}

void UVPauseMenuWidget::OnSaveGamePressed()
{
    // Tell Blueprint to open VSaveLoadWidget in Save mode.
    OpenSaveScreen();
}

void UVPauseMenuWidget::OnLoadGamePressed()
{
    // Tell Blueprint to open VSaveLoadWidget in Load mode.
    OpenLoadScreen();
}

void UVPauseMenuWidget::OnSettingsPressed()
{
    // Tell Blueprint to open VSettingsWidget.
    OpenSettingsScreen();
}

void UVPauseMenuWidget::OnQuitToMenuPressed()
{
    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        return;
    }

    UVSaveManager* SaveMgr = GameInst->GetSaveManager();
    if (SaveMgr && SaveMgr->IsDirty())
    {
        // Unsaved changes exist  -  ask the player what to do.
        // Blueprint shows the dialog and calls SaveAndReturnToMenu or
        // ReturnToMenuWithoutSaving based on the player's choice.
        ShowUnsavedChangesDialog();
    }
    else
    {
        // Nothing unsaved  -  quit cleanly.
        ExecuteReturnToMenu();
    }
}

void UVPauseMenuWidget::SaveAndReturnToMenu()
{
    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        return;
    }

    UVSaveManager* SaveMgr = GameInst->GetSaveManager();
    if (!SaveMgr)
    {
        ExecuteReturnToMenu();
        return;
    }

    // Determine which slot to save to.
    // If the player has an active slot (loaded from a prior save), use it.
    // If this is a brand new game that hasn't been saved yet (slot == -1),
    // default to slot 0 so the player doesn't lose progress.
    int32 SlotIndex = GameInst->GetActiveSaveSlotIndex();
    if (SlotIndex < 0)
    {
        SlotIndex = 0;
        UE_LOG(LogTemp, Log,
            TEXT("UVPauseMenuWidget::SaveAndReturnToMenu  -  no active slot, saving to slot 0."));
    }

    const bool bSaved = SaveMgr->SaveToSlot(SlotIndex);
    if (!bSaved)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPauseMenuWidget::SaveAndReturnToMenu  -  save to slot %d failed. "
                 "Returning to menu anyway."),
            SlotIndex);
    }

    ExecuteReturnToMenu();
}

void UVPauseMenuWidget::ReturnToMenuWithoutSaving()
{
    // The player chose "Don't Save"  -  proceed directly.
    ExecuteReturnToMenu();
}


// ─────────────────────────────────────────────────────────────────────────────
// PRIVATE HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVPauseMenuWidget::ExecuteReturnToMenu()
{
    // Level transition to main menu.
    // NativeDestruct will fire when this widget is cleaned up during the load,
    // but bPausedPlaytime should be false at that point so the tracker isn't
    // incorrectly restarted  -  the level load will already have reset VSaveManager.
    bPausedPlaytime = false;

    if (UVValdruunGameInstance* GameInst = GetGameInst())
    {
        GameInst->ReturnToMainMenu();
    }
}

UVValdruunGameInstance* UVPauseMenuWidget::GetGameInst() const
{
    UVValdruunGameInstance* GameInst = Cast<UVValdruunGameInstance>(GetGameInstance());
    if (!GameInst)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPauseMenuWidget::GetGameInst  -  failed to cast to UVValdruunGameInstance. "
                 "Check Project Settings → Maps & Modes → Game Instance Class."));
    }
    return GameInst;
}
