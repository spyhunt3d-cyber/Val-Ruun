#include "VSaveLoadWidget.h"

#include "VValdruunGameInstance.h"
#include "Save/VSaveManager.h"
#include "Save/VValdruunSaveGame.h"


// ─────────────────────────────────────────────────────────────────────────────
// UUSERWIDGET LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVSaveLoadWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Build slot display data for all 4 slots, then fire PopulateSlots
    // so Blueprint can construct each row widget.
    RefreshSlotDisplayData();
    PopulateSlots(SlotDisplayData);
}


// ─────────────────────────────────────────────────────────────────────────────
// SLOT ACTIONS
// ─────────────────────────────────────────────────────────────────────────────

void UVSaveLoadWidget::OnSlotSelectedForSave(int32 SlotIndex)
{
    // Auto-save slot (3) cannot be manually saved to.
    if (SlotIndex < 0 || SlotIndex > 2)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveLoadWidget::OnSlotSelectedForSave  -  slot %d is invalid for manual save. "
                 "Only slots 0–2 are writable."),
            SlotIndex);
        return;
    }

    // If the slot already has data, ask the player to confirm before overwriting.
    if (SlotIndex < SlotDisplayData.Num() && SlotDisplayData[SlotIndex].bIsOccupied)
    {
        ShowOverwriteConfirmation(SlotIndex);
    }
    else
    {
        // Empty slot  -  write immediately, no confirmation needed.
        ExecuteSave(SlotIndex);
    }
}

void UVSaveLoadWidget::OnSlotSelectedForLoad(int32 SlotIndex)
{
    // Validate the slot range (0–3 inclusive).
    if (SlotIndex < 0 || SlotIndex >= VSaveSlots::TotalSlots)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveLoadWidget::OnSlotSelectedForLoad  -  invalid SlotIndex %d."),
            SlotIndex);
        return;
    }

    // Only load occupied slots. Blueprint should grey out empty rows, but guard here too.
    if (SlotIndex < SlotDisplayData.Num() && !SlotDisplayData[SlotIndex].bIsOccupied)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveLoadWidget::OnSlotSelectedForLoad  -  slot %d is empty."),
            SlotIndex);
        return;
    }

    ExecuteLoad(SlotIndex);
}

void UVSaveLoadWidget::ConfirmOverwrite(int32 SlotIndex)
{
    // The player clicked "Yes" on the overwrite dialog.
    ExecuteSave(SlotIndex);
}

void UVSaveLoadWidget::OnDeleteSlotPressed(int32 SlotIndex)
{
    // Only manual slots (0–2) can be deleted. Auto-save (3) is never deleted manually.
    if (SlotIndex < 0 || SlotIndex > 2)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveLoadWidget::OnDeleteSlotPressed  -  cannot delete slot %d. "
                 "Only manual slots 0–2 can be deleted."),
            SlotIndex);
        return;
    }

    // Ask the player to confirm before deleting.
    ShowDeleteConfirmation(SlotIndex);
}

void UVSaveLoadWidget::ConfirmDeleteSlot(int32 SlotIndex)
{
    if (SlotIndex < 0 || SlotIndex > 2)
    {
        return;
    }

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

    SaveMgr->DeleteSlot(SlotIndex);

    UE_LOG(LogTemp, Log,
        TEXT("UVSaveLoadWidget::ConfirmDeleteSlot  -  slot %d deleted."), SlotIndex);

    // Rebuild and redisplay the slot list to reflect the deletion.
    RefreshSlotDisplayData();
    PopulateSlots(SlotDisplayData);
}

void UVSaveLoadWidget::OnCancelPressed()
{
    // Remove this overlay without performing any action.
    RemoveFromParent();
}


// ─────────────────────────────────────────────────────────────────────────────
// PRIVATE HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVSaveLoadWidget::ExecuteSave(int32 SlotIndex)
{
    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        OnSaveFailed(SlotIndex);
        return;
    }

    UVSaveManager* SaveMgr = GameInst->GetSaveManager();
    if (!SaveMgr)
    {
        OnSaveFailed(SlotIndex);
        return;
    }

    const bool bSuccess = SaveMgr->SaveToSlot(SlotIndex);
    if (bSuccess)
    {
        // Update the GameInstance so it tracks which slot is "active".
        GameInst->SetActiveSaveSlotIndex(SlotIndex);

        // Rebuild slot display so the newly written slot shows correct metadata.
        RefreshSlotDisplayData();
        PopulateSlots(SlotDisplayData);

        UE_LOG(LogTemp, Log,
            TEXT("UVSaveLoadWidget::ExecuteSave  -  saved to slot %d."), SlotIndex);

        OnSaveSuccess(SlotIndex);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveLoadWidget::ExecuteSave  -  failed to save to slot %d."), SlotIndex);

        OnSaveFailed(SlotIndex);
    }
}

void UVSaveLoadWidget::ExecuteLoad(int32 SlotIndex)
{
    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        return;
    }

    // LoadGameFromSlot handles subsystem restoration, settings apply, level open.
    // This widget (and the pause menu beneath it) will be cleaned up when the
    // new level loads.
    GameInst->LoadGameFromSlot(SlotIndex);
}

void UVSaveLoadWidget::RefreshSlotDisplayData()
{
    SlotDisplayData.Reset();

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

    // Build one FVSaveSlotDisplayData entry per slot (0 = Manual1, ..., 3 = Auto).
    for (int32 i = 0; i < VSaveSlots::TotalSlots; ++i)
    {
        FVSaveSlotDisplayData Data;
        Data.SlotIndex   = i;
        Data.bIsOccupied = SaveMgr->DoesSaveExist(i);

        if (Data.bIsOccupied)
        {
            // GetSlotSaveData is a read-only load  -  it does NOT restore game state.
            // It only reads the metadata fields (ChapterName, playtime, TrueEnding).
            UVValdruunSaveGame* SaveObj = SaveMgr->GetSlotSaveData(i);
            if (SaveObj)
            {
                // Fields are directly on UVValdruunSaveGame  -  no nested Meta struct.
                Data.ChapterName       = SaveObj->ChapterDisplayName;
                Data.PlaytimeFormatted = FormatPlaytime(SaveObj->PlaytimeSeconds);
                Data.bIsTrueEnding     = SaveObj->bTrueEndingEligible;
            }
            else
            {
                // Slot exists on disk but failed to load metadata  -  show placeholder.
                Data.ChapterName       = TEXT("Unknown Chapter");
                Data.PlaytimeFormatted = TEXT("??:??");
            }
        }

        SlotDisplayData.Add(Data);
    }
}

FString UVSaveLoadWidget::FormatPlaytime(float TotalSeconds) const
{
    // Convert raw seconds to HH:MM format for the slot display.
    // Example: 9360 seconds → "02:36"
    const int32 TotalMinutes = FMath::FloorToInt(TotalSeconds / 60.0f);
    const int32 Hours        = TotalMinutes / 60;
    const int32 Minutes      = TotalMinutes % 60;

    // FString::Printf with zero-padding: %02d ensures "02" not "2".
    return FString::Printf(TEXT("%02d:%02d"), Hours, Minutes);
}

UVValdruunGameInstance* UVSaveLoadWidget::GetGameInst() const
{
    UVValdruunGameInstance* GameInst = Cast<UVValdruunGameInstance>(GetGameInstance());
    if (!GameInst)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveLoadWidget::GetGameInst  -  failed to cast to UVValdruunGameInstance. "
                 "Check Project Settings → Maps & Modes → Game Instance Class."));
    }
    return GameInst;
}
