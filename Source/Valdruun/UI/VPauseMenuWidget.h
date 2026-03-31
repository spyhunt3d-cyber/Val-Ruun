#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VPauseMenuWidget.generated.h"

// Forward declarations — full headers in .cpp.
class UVValdruunGameInstance;
class UVSaveManager;


/**
 * UVPauseMenuWidget
 *
 * The in-game pause menu. Shown when the player presses the pause button
 * during gameplay. Pauses playtime tracking while visible.
 *
 * BUTTONS
 * ────────
 *   Resume          — Hides this widget, unpauses the game.
 *   Save Game       — Opens VSaveLoadWidget in Save mode as an overlay.
 *   Load Game       — Opens VSaveLoadWidget in Load mode as an overlay.
 *   Settings        — Opens VSettingsWidget as an overlay.
 *   Quit to Menu    — Checks IsDirty(), shows confirmation if needed, then
 *                     calls VValdruunGameInstance::ReturnToMainMenu().
 *
 * DIRTY-STATE CONFIRMATION
 * ─────────────────────────
 * When the player presses Quit to Menu (or Quit Game), this widget checks
 * VSaveManager::IsDirty(). If dirty, it fires ShowUnsavedChangesDialog so
 * Blueprint can display a "You have unsaved changes. Save before quitting?"
 * dialog with Yes / No / Cancel buttons.
 * Blueprint routes Yes→SaveAndQuit, No→QuitWithoutSaving, Cancel→dismiss.
 *
 * GDD reference:       § 8 — Save/Load flow, unsaved changes
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 */
UCLASS()
class VALDRUUN_API UVPauseMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the widget is constructed (player opens the pause menu).
     * Pauses playtime tracking so the counter doesn't tick during the menu.
     */
    virtual void NativeConstruct() override;

    /**
     * Called when the widget is destroyed (player resumes or transitions away).
     * Resumes playtime tracking if we're returning to gameplay (not to a level load).
     */
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // BUTTON HANDLERS (BlueprintCallable — wired to button OnClicked in BP)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Resume the game.
     * Removes this widget from the viewport and resumes playtime tracking.
     */
    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void OnResumePressed();

    /**
     * Open the Save Game screen.
     * Fires OpenSaveScreen so Blueprint creates VSaveLoadWidget in Save mode.
     */
    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void OnSaveGamePressed();

    /**
     * Open the Load Game screen.
     * Fires OpenLoadScreen so Blueprint creates VSaveLoadWidget in Load mode.
     */
    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void OnLoadGamePressed();

    /**
     * Open the Settings screen.
     * Fires OpenSettingsScreen so Blueprint creates VSettingsWidget as an overlay.
     */
    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void OnSettingsPressed();

    /**
     * Attempt to quit to the main menu.
     *
     * If VSaveManager::IsDirty() is true, fires ShowUnsavedChangesDialog and
     * waits for the player to choose Save/Don't Save/Cancel.
     * If not dirty (or the player chooses Don't Save), calls ReturnToMainMenu().
     */
    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void OnQuitToMenuPressed();

    /**
     * Save the current slot then quit to menu.
     * Called by Blueprint after the player clicks "Save" in the unsaved-changes dialog.
     * SlotIndex uses GetActiveSaveSlotIndex() — if -1 (new unsaved game), saves to slot 0.
     */
    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void SaveAndReturnToMenu();

    /**
     * Quit to menu without saving.
     * Called by Blueprint after the player clicks "Don't Save" in the dialog.
     */
    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void ReturnToMenuWithoutSaving();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS (fired by C++, implemented in Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Tell Blueprint to open VSaveLoadWidget in Save mode.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Pause Menu")
    void OpenSaveScreen();

    /**
     * Tell Blueprint to open VSaveLoadWidget in Load mode.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Pause Menu")
    void OpenLoadScreen();

    /**
     * Tell Blueprint to open VSettingsWidget.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Pause Menu")
    void OpenSettingsScreen();

    /**
     * Tell Blueprint to show the "Unsaved changes" confirmation dialog.
     * Blueprint offers: Save / Don't Save / Cancel.
     * Wires Save→SaveAndReturnToMenu, Don't Save→ReturnToMenuWithoutSaving.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Pause Menu")
    void ShowUnsavedChangesDialog();


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Whether there are unsaved changes in the current session.
     * Set by NativeConstruct() by reading VSaveManager::IsDirty().
     * Blueprint reads this to grey out the Resume button (optional styling).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Pause Menu")
    bool bHasUnsavedChanges = false;


private:

    /**
     * True while this widget is alive and playtime was paused by us.
     * Prevents NativeDestruct from double-resuming if another system
     * already called StartPlaytimeTracking.
     */
    bool bPausedPlaytime = false;

    /**
     * Perform the actual level transition to the main menu.
     * Called by both SaveAndReturnToMenu (after save) and ReturnToMenuWithoutSaving.
     */
    void ExecuteReturnToMenu();

    /**
     * Convenience getter — retrieves UVValdruunGameInstance from the world.
     */
    UVValdruunGameInstance* GetGameInst() const;
};
