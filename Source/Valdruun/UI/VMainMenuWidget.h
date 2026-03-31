#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VMainMenuWidget.generated.h"

// Forward declarations — full headers in .cpp.
class UVValdruunGameInstance;
class UVSaveManager;


/**
 * UVMainMenuWidget
 *
 * The main menu screen shown at startup and after Quit to Main Menu.
 * Inherits UUserWidget; all visual layout is done in Blueprint.
 * This C++ class handles the button logic, slot checking, and game-flow calls.
 *
 * BUTTONS
 * ────────
 *   New Game    — Always available. Calls VValdruunGameInstance::StartNewGame().
 *   Continue    — Enabled only when at least one save slot exists.
 *                 Loads the most recently modified slot automatically.
 *   Load Game   — Opens VSaveLoadWidget in Load mode as an overlay.
 *   Settings    — Opens VSettingsWidget as an overlay.
 *   Quit        — Calls VValdruunGameInstance::QuitGame().
 *
 * OVERLAY PATTERN
 * ────────────────
 * VSettingsWidget and VSaveLoadWidget are not separate levels — they are
 * child widgets added to the main menu's overlay stack via Blueprint.
 * This C++ class fires BlueprintImplementableEvents to trigger those transitions.
 * Blueprint owns the actual widget construction and z-ordering.
 *
 * GDD reference:       § 2.1 — New Game / Load Game flow
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 */
UCLASS()
class VALDRUUN_API UVMainMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the widget is constructed.
     * Checks whether any save slots exist and updates bHasAnySave,
     * which Blueprint reads to enable or disable the Continue button.
     */
    virtual void NativeConstruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // BUTTON HANDLERS (BlueprintCallable — wired to button OnClicked in BP)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Handle New Game button press.
     * Calls VValdruunGameInstance::StartNewGame() to begin a fresh playthrough.
     * No save confirmation — the player has explicitly chosen New Game.
     */
    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void OnNewGamePressed();

    /**
     * Handle Continue button press.
     * Loads the most recently modified save slot without showing the slot picker.
     * Only reachable when bHasAnySave is true (button is disabled otherwise).
     */
    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void OnContinuePressed();

    /**
     * Handle Load Game button press.
     * Fires OpenSaveLoadScreen so Blueprint creates and shows VSaveLoadWidget.
     */
    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void OnLoadGamePressed();

    /**
     * Handle Settings button press.
     * Fires OpenSettingsScreen so Blueprint creates and shows VSettingsWidget.
     */
    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void OnSettingsPressed();

    /**
     * Handle Quit button press.
     * Calls VValdruunGameInstance::QuitGame() to exit the process.
     */
    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void OnQuitPressed();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS (fired by C++, implemented in Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Tell Blueprint to open the Save/Load screen overlay in Load mode.
     * Blueprint creates and adds VSaveLoadWidget to the overlay stack.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Main Menu")
    void OpenSaveLoadScreen();

    /**
     * Tell Blueprint to open the Settings screen overlay.
     * Blueprint creates and adds VSettingsWidget to the overlay stack.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Main Menu")
    void OpenSettingsScreen();

    /**
     * Called after NativeConstruct finishes scanning save slots.
     * Blueprint uses bHasAnySave to set the Continue button's IsEnabled state.
     *
     * @param bHasSave  True if at least one save slot contains data.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Main Menu")
    void OnSaveStateChecked(bool bHasSave);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (read by Blueprint via BlueprintReadOnly)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if at least one of the 4 save slots has data.
     * Blueprint reads this to enable/disable the Continue button.
     * Set by NativeConstruct() and refreshed if the widget is re-shown.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Main Menu")
    bool bHasAnySave = false;

    /**
     * The slot index that Continue will load (most recently modified slot).
     * -1 if no saves exist. Set by NativeConstruct().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Main Menu")
    int32 MostRecentSaveSlot = -1;


private:

    /**
     * Scan all save slots and set bHasAnySave and MostRecentSaveSlot.
     * Called by NativeConstruct().
     */
    void RefreshSaveState();

    /**
     * Convenience getter — retrieves UVValdruunGameInstance from the world.
     * Returns nullptr with a log error if unavailable.
     */
    UVValdruunGameInstance* GetGameInst() const;
};
