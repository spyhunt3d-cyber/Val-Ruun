#include "VMainMenuWidget.h"

#include "VValdruunGameInstance.h"
#include "Save/VSaveManager.h"
#include "Kismet/GameplayStatics.h"


// ─────────────────────────────────────────────────────────────────────────────
// UGAMEINSTANCE LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVMainMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Check which save slots are populated so the Continue button state is correct.
    RefreshSaveState();

    // Fire the Blueprint event so BP can update the Continue button's enabled state.
    OnSaveStateChecked(bHasAnySave);
}


// ─────────────────────────────────────────────────────────────────────────────
// BUTTON HANDLERS
// ─────────────────────────────────────────────────────────────────────────────

void UVMainMenuWidget::OnNewGamePressed()
{
    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        return;
    }

    // StartNewGame resets all subsystems, applies default settings, and opens
    // L_OpeningCinematic. This widget is destroyed when the level changes.
    GameInst->StartNewGame();
}

void UVMainMenuWidget::OnContinuePressed()
{
    // Continue is only reachable via Blueprint when bHasAnySave is true.
    // Guard anyway in case something bypasses the button's IsEnabled state.
    if (MostRecentSaveSlot < 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVMainMenuWidget::OnContinuePressed  -  no valid save slot found. "
                 "Continue button should have been disabled."));
        return;
    }

    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        return;
    }

    GameInst->LoadGameFromSlot(MostRecentSaveSlot);
}

void UVMainMenuWidget::OnLoadGamePressed()
{
    // Delegate to Blueprint  -  it creates VSaveLoadWidget and adds it as an overlay.
    OpenSaveLoadScreen();
}

void UVMainMenuWidget::OnSettingsPressed()
{
    // Delegate to Blueprint  -  it creates VSettingsWidget and adds it as an overlay.
    OpenSettingsScreen();
}

void UVMainMenuWidget::OnQuitPressed()
{
    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        return;
    }

    // No unsaved-changes check needed here  -  the player is on the main menu,
    // where no game state is active.
    GameInst->QuitGame();
}


// ─────────────────────────────────────────────────────────────────────────────
// PRIVATE HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVMainMenuWidget::RefreshSaveState()
{
    // Reset to defaults before scanning.
    bHasAnySave      = false;
    MostRecentSaveSlot = -1;

    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        return;
    }

    UVSaveManager* SaveMgr = GameInst->GetSaveManager();
    if (!SaveMgr)
    {
        return;
    }

    // Walk all 4 slots (0 = Manual0, 1 = Manual1, 2 = Manual2, 3 = Auto).
    // For Continue we prefer the first slot that exists, scanning in priority order:
    // manual slots first (0, 1, 2), then auto-save last.
    // A more robust version would compare file timestamps  -  wired in a later phase.
    for (int32 i = 0; i < VSaveSlots::TotalSlots; ++i)
    {
        if (SaveMgr->DoesSaveExist(i))
        {
            bHasAnySave = true;

            // Use the lowest-index slot as the "most recent" for now.
            // Phase 10 adds timestamp comparison via save metadata.
            if (MostRecentSaveSlot < 0)
            {
                MostRecentSaveSlot = i;
            }
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVMainMenuWidget::RefreshSaveState  -  bHasAnySave=%s, MostRecentSlot=%d."),
        bHasAnySave ? TEXT("true") : TEXT("false"), MostRecentSaveSlot);
}

UVValdruunGameInstance* UVMainMenuWidget::GetGameInst() const
{
    UVValdruunGameInstance* GameInst = Cast<UVValdruunGameInstance>(GetGameInstance());
    if (!GameInst)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVMainMenuWidget::GetGameInst  -  failed to cast GameInstance to "
                 "UVValdruunGameInstance. Check Project Settings → Maps & Modes → "
                 "Game Instance Class."));
    }
    return GameInst;
}
