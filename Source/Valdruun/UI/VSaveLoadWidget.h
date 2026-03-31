#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VSaveLoadWidget.generated.h"

// Forward declarations — full headers in .cpp.
class UVValdruunGameInstance;
class UVSaveManager;
class UVValdruunSaveGame;


/**
 * EVSaveLoadMode
 *
 * Whether the widget is in Save mode or Load mode.
 * Set by the caller (VPauseMenuWidget or VMainMenuWidget) before adding to viewport.
 * Blueprint reads WidgetMode to show the correct title and button labels.
 */
UENUM(BlueprintType)
enum class EVSaveLoadMode : uint8
{
    Save    UMETA(DisplayName = "Save"),
    Load    UMETA(DisplayName = "Load")
};


/**
 * FVSaveSlotDisplayData
 *
 * Data for one slot row in the save/load grid.
 * Populated by VSaveLoadWidget and passed to Blueprint so it can build
 * each row widget without calling VSaveManager directly.
 */
USTRUCT(BlueprintType)
struct FVSaveSlotDisplayData
{
    GENERATED_BODY()

    /** Slot index (0 = Manual1, 1 = Manual2, 2 = Manual3, 3 = Auto-save). */
    UPROPERTY(BlueprintReadOnly, Category = "Save Slot")
    int32 SlotIndex = -1;

    /** True if this slot contains a save file. */
    UPROPERTY(BlueprintReadOnly, Category = "Save Slot")
    bool bIsOccupied = false;

    /**
     * The chapter name stored in save metadata.
     * Empty if the slot is unoccupied.
     * Example: "Chapter 1 — Firstaria" (set by NotifyChapterTransition).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Save Slot")
    FString ChapterName;

    /**
     * Total playtime for display. Formatted as "HH:MM" by FormatPlaytime().
     * Empty if the slot is unoccupied.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Save Slot")
    FString PlaytimeFormatted;

    /**
     * Whether the True Ending has been triggered on this save.
     * Blueprint uses this to display a special "True Ending" badge on the slot.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Save Slot")
    bool bIsTrueEnding = false;
};


/**
 * UVSaveLoadWidget
 *
 * Handles both Save and Load screen interactions.
 * Opened as an overlay from VPauseMenuWidget (both modes) or VMainMenuWidget (Load only).
 *
 * SLOT GRID
 * ──────────
 * 4 rows — Manual 1, Manual 2, Manual 3, Auto-save.
 * Each row shows: slot name, chapter name, playtime, date (via save metadata).
 * Empty slots show "Empty" in Blueprint.
 *
 * SAVE MODE
 * ──────────
 * Clicking an occupied slot fires ShowOverwriteConfirmation.
 * Blueprint shows "Overwrite this save?" → Yes calls ExecuteSave(SlotIndex).
 * Clicking an empty slot calls ExecuteSave(SlotIndex) directly.
 * Auto-save slot is display-only in Save mode — cannot be manually overwritten.
 *
 * LOAD MODE
 * ──────────
 * Clicking an occupied slot calls ExecuteLoad(SlotIndex).
 * Clicking an empty slot does nothing (Blueprint greys it out).
 * Auto-save slot is loadable in Load mode.
 *
 * DELETE
 * ───────
 * Each occupied manual slot has a Delete button.
 * Fires ShowDeleteConfirmation → Yes calls ExecuteDelete(SlotIndex).
 * Auto-save cannot be deleted.
 *
 * GDD reference:       § 8 — Save/Load System
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 */
UCLASS()
class VALDRUUN_API UVSaveLoadWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the widget is constructed.
     * Reads all 4 save slots via VSaveManager::GetSlotSaveData() and
     * builds the SlotDisplayData array, then fires PopulateSlots.
     */
    virtual void NativeConstruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION (set by the opener before adding to viewport)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Whether this widget is in Save mode or Load mode.
     * The opener (VPauseMenuWidget or VMainMenuWidget) sets this before
     * calling AddToViewport() so NativeConstruct reads the correct mode.
     *
     * Blueprint reads WidgetMode to set the title text and button labels.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Save Load Widget")
    EVSaveLoadMode WidgetMode = EVSaveLoadMode::Load;


    // ─────────────────────────────────────────────────────────────────────
    // SLOT ACTIONS (BlueprintCallable — wired from Blueprint slot row widgets)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The player has selected a slot in Save mode.
     *
     * If the slot is occupied, fires ShowOverwriteConfirmation(SlotIndex).
     * If the slot is empty, calls ExecuteSave(SlotIndex) immediately.
     * Auto-save slot (index 3) is ignored in Save mode.
     *
     * @param SlotIndex  0, 1, or 2 for manual slots.
     */
    UFUNCTION(BlueprintCallable, Category = "Save Load Widget")
    void OnSlotSelectedForSave(int32 SlotIndex);

    /**
     * The player has selected a slot in Load mode.
     * Calls ExecuteLoad(SlotIndex) if the slot is occupied.
     * No-op if the slot is empty.
     *
     * @param SlotIndex  0, 1, 2 (manual) or 3 (auto-save).
     */
    UFUNCTION(BlueprintCallable, Category = "Save Load Widget")
    void OnSlotSelectedForLoad(int32 SlotIndex);

    /**
     * The player confirmed "Yes" on the overwrite dialog.
     * Proceeds with writing the save to the specified slot.
     *
     * @param SlotIndex  0, 1, or 2.
     */
    UFUNCTION(BlueprintCallable, Category = "Save Load Widget")
    void ConfirmOverwrite(int32 SlotIndex);

    /**
     * The player clicked Delete on a manual save slot.
     * Fires ShowDeleteConfirmation(SlotIndex) so Blueprint can ask for confirmation.
     * Auto-save slot cannot be deleted — Blueprint should hide the Delete button for index 3.
     *
     * @param SlotIndex  0, 1, or 2 (manual slots only).
     */
    UFUNCTION(BlueprintCallable, Category = "Save Load Widget")
    void OnDeleteSlotPressed(int32 SlotIndex);

    /**
     * The player confirmed "Yes" on the delete confirmation dialog.
     * Deletes the slot and refreshes the display.
     *
     * @param SlotIndex  0, 1, or 2.
     */
    UFUNCTION(BlueprintCallable, Category = "Save Load Widget")
    void ConfirmDeleteSlot(int32 SlotIndex);

    /**
     * Close this widget without performing any action.
     * Blueprint calls this when the player presses Back / Cancel.
     */
    UFUNCTION(BlueprintCallable, Category = "Save Load Widget")
    void OnCancelPressed();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS (fired by C++, implemented in Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Tell Blueprint to build the 4 slot rows from the display data array.
     * Called by NativeConstruct() and after a save/delete operation refreshes state.
     *
     * @param Slots  Display data for all 4 slots in order (0–3).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Save Load Widget")
    void PopulateSlots(const TArray<FVSaveSlotDisplayData>& Slots);

    /**
     * Tell Blueprint to show "Overwrite this save?" confirmation for the slot.
     * Blueprint wires Yes→ConfirmOverwrite(SlotIndex), Cancel→dismiss.
     *
     * @param SlotIndex  The slot the player is about to overwrite.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Save Load Widget")
    void ShowOverwriteConfirmation(int32 SlotIndex);

    /**
     * Tell Blueprint to show "Delete this save?" confirmation for the slot.
     * Blueprint wires Yes→ConfirmDeleteSlot(SlotIndex), Cancel→dismiss.
     *
     * @param SlotIndex  The slot the player wants to delete.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Save Load Widget")
    void ShowDeleteConfirmation(int32 SlotIndex);

    /**
     * Notifies Blueprint that a save completed successfully.
     * Blueprint shows a brief "Saved" toast and can close the overlay.
     *
     * @param SlotIndex  The slot that was written.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Save Load Widget")
    void OnSaveSuccess(int32 SlotIndex);

    /**
     * Notifies Blueprint that a save failed.
     * Blueprint shows an error message.
     *
     * @param SlotIndex  The slot that failed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Save Load Widget")
    void OnSaveFailed(int32 SlotIndex);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (readable by Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Display data for all 4 save slots, built by NativeConstruct().
     * Blueprint iterates this array to construct each slot row widget.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Save Load Widget")
    TArray<FVSaveSlotDisplayData> SlotDisplayData;


private:

    /**
     * Write the current game state to the specified slot.
     * Calls VSaveManager::SaveToSlot(SlotIndex).
     * On success: refreshes SlotDisplayData and fires OnSaveSuccess.
     * On failure: fires OnSaveFailed.
     *
     * @param SlotIndex  0, 1, or 2 (manual slots only).
     */
    void ExecuteSave(int32 SlotIndex);

    /**
     * Load the specified slot and transition to the game world.
     * Calls VValdruunGameInstance::LoadGameFromSlot(SlotIndex).
     *
     * @param SlotIndex  0, 1, 2 (manual) or 3 (auto-save).
     */
    void ExecuteLoad(int32 SlotIndex);

    /**
     * Build the SlotDisplayData array by reading all 4 slots via VSaveManager.
     * Called by NativeConstruct() and after any state-changing operation.
     */
    void RefreshSlotDisplayData();

    /**
     * Format total playtime seconds into "HH:MM" string for display.
     *
     * @param TotalSeconds  Raw playtime in seconds from the save metadata.
     * @return              Formatted string, e.g. "02:34".
     */
    FString FormatPlaytime(float TotalSeconds) const;

    /**
     * Convenience getter — retrieves UVValdruunGameInstance from the world.
     */
    UVValdruunGameInstance* GetGameInst() const;
};
