#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "VTypes.h"
#include "Save/VValdruunSaveGame.h"
#include "VValdruunGameInstance.generated.h"

// Forward declarations — full headers in .cpp.
class UVSaveManager;
class UVDifficultySubsystem;


// Broadcast when the player changes any setting via VSettingsWidget.
// VWorldMapWidget, VHUD, and Blueprint UI widgets bind this to re-apply
// colorblind palettes, text size, and reduced-FX flags immediately.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSettingsChanged,
    const FVSettingsSaveData&, NewSettings);


/**
 * VLevelNames
 *
 * String names for every loadable level in Valdruun.
 * Used by VValdruunGameInstance::StartNewGame(), LoadGameFromSlot(),
 * and ReturnToMainMenu() to call UGameplayStatics::OpenLevel().
 * Never use raw level name strings anywhere else in the codebase.
 */
namespace VLevelNames
{
    /** The main menu level — shown at startup and after Quit to Main Menu. */
    const FName MainMenu          = FName("L_MainMenu");

    /**
     * The opening cinematic level (3m 20s). Plays at the start of every new game.
     * GDD § 2.1: opens on the Ley Line network, ends with the Shadow Protagonist
     * walking into Firstaria. After completion, transitions to L_Firstaria.
     */
    const FName OpeningCinematic  = FName("L_OpeningCinematic");

    /**
     * Firstaria — the starting city and first explorable region.
     * The Shadow Protagonist begins here after the opening cinematic.
     * Character creation triggers at the end of Quest 3 (Elder Bram scene).
     */
    const FName Firstaria         = FName("L_Firstaria");
}


/**
 * UVValdruunGameInstance
 *
 * The game's persistent UGameInstance subclass. Exists for the entire process
 * lifetime — survives level loads, including transitions between the main menu
 * and gameplay levels. This makes it the correct place for:
 *
 *   • Live settings (FVSettingsSaveData) applied across all levels
 *   • Which save slot is currently loaded (ActiveSaveSlotIndex)
 *   • Top-level game flow: New Game, Load Game, Return to Menu, Quit
 *   • Subsystem convenience accessors (VSaveManager, VDifficultySubsystem)
 *
 * GAME FLOW (GDD § 2.1 / ARCHITECTURE.md § 9)
 * ─────────────────────────────────────────────
 * New Game:
 *   1. StartNewGame() — clears all subsystem state, resets settings to defaults
 *   2. Opens L_OpeningCinematic (3:20 cinematic, skippable except on first play)
 *   3. Cinematic level's Blueprint calls TransitionToFirstaria()
 *   4. Player explores Firstaria as Shadow Protagonist
 *   5. Character creation triggers at Quest 3 end (VSaveManager handles this)
 *
 * Load Game:
 *   1. LoadGameFromSlot(SlotIndex) — VSaveManager restores all subsystems
 *   2. Opens the level stored in the save metadata (Firstaria or deeper zones)
 *
 * Return to Main Menu:
 *   1. ReturnToMainMenu() — pauses playtime tracking, opens L_MainMenu
 *   2. All subsystem state is preserved until a new game starts or another load
 *
 * SETTINGS
 * ─────────
 * Settings are stored in FVSettingsSaveData and serialized as part of each save.
 * ApplySettings() updates CurrentSettings, calls VDifficultySubsystem::SetDifficulty(),
 * and broadcasts OnSettingsChanged for visual systems (colorblind, text size, etc.).
 * Call SaveCurrentSettings() after any change to persist to the active slot.
 *
 * GDD reference:       §§ 2.1, 4.1, 8, 13 — New Game, Difficulty, Save, Accessibility
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 */
UCLASS()
class VALDRUUN_API UVValdruunGameInstance : public UGameInstance
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstance lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the GameInstance is created (before any level is loaded).
     * Attempts to load saved settings from the settings slot so accessibility
     * and difficulty preferences are applied on the main menu immediately.
     * Falls back to FVSettingsSaveData defaults if no settings save exists.
     */
    virtual void Init() override;

    /**
     * Called when the game exits. Ensures any pending settings are persisted
     * and the playtime tracker is cleanly stopped.
     */
    virtual void Shutdown() override;


    // ─────────────────────────────────────────────────────────────────────
    // GAME FLOW
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Start a brand new game from scratch.
     *
     * Steps:
     *   1. Resets ActiveSaveSlotIndex to -1 (nothing saved yet).
     *   2. Resets all subsystems to default state via VSaveManager.
     *   3. Applies default settings.
     *   4. Calls VSaveManager::StartPlaytimeTracking().
     *   5. Opens L_OpeningCinematic via UGameplayStatics::OpenLevel().
     *
     * The opening cinematic's Blueprint calls TransitionToFirstaria() when done.
     * Do NOT call this if a save is already in progress — use LoadGameFromSlot().
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void StartNewGame();

    /**
     * Called by the opening cinematic Blueprint when the cinematic ends.
     * Opens L_Firstaria so the player can begin exploring as the Shadow Protagonist.
     * Auto-save fires here (first city visit to Firstaria will trigger it).
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void TransitionToFirstaria();

    /**
     * Load a saved game and transition to the game world.
     *
     * Steps:
     *   1. Calls VSaveManager::LoadFromSlot(SlotIndex) to restore all subsystems.
     *   2. Extracts and applies the save's SettingsData via ApplySettings().
     *   3. Stores SlotIndex as ActiveSaveSlotIndex.
     *   4. Calls VSaveManager::StartPlaytimeTracking().
     *   5. Opens the level appropriate for the save's chapter.
     *      (For the prototype, always opens L_Firstaria — full chapter-to-level
     *      mapping is wired in a later phase.)
     *
     * Fails silently with a log error if the slot is empty or corrupt.
     *
     * @param SlotIndex  0, 1, 2 = manual slots; 3 = auto-save.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void LoadGameFromSlot(int32 SlotIndex);

    /**
     * Return to the main menu from anywhere in the game.
     * Pauses playtime tracking and opens L_MainMenu.
     * Does NOT save the game — the caller (VPauseMenuWidget) is responsible
     * for checking IsDirty() and prompting the player to save first.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void ReturnToMainMenu();

    /**
     * Quit the game entirely.
     * Calls UKismetSystemLibrary::QuitGame() with the first player controller.
     * VPauseMenuWidget checks VSaveManager::IsDirty() before calling this
     * and shows an unsaved-changes confirmation dialog if needed.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Flow")
    void QuitGame();


    // ─────────────────────────────────────────────────────────────────────
    // SETTINGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Apply a new settings snapshot.
     *
     * This function:
     *   1. Stores NewSettings in CurrentSettings.
     *   2. Calls VDifficultySubsystem::SetDifficulty(NewSettings.Difficulty).
     *   3. Broadcasts OnSettingsChanged(NewSettings) so Blueprint UI and
     *      material parameter collections can respond immediately.
     *
     * Does NOT automatically write to a save file — call SaveCurrentSettings()
     * after calling this if the player has confirmed their changes.
     *
     * @param NewSettings  The new settings to apply.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void ApplySettings(const FVSettingsSaveData& NewSettings);

    /**
     * Persist the current settings to the active save slot.
     * If ActiveSaveSlotIndex == -1 (no game loaded), saves to the dedicated
     * settings slot (VSaveSlots::Settings) so settings survive across sessions
     * even before the first save game is written.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void SaveCurrentSettings();

    /**
     * Returns the currently active settings snapshot.
     * VSettingsWidget calls this to pre-populate all setting controls when opened.
     */
    UFUNCTION(BlueprintPure, Category = "Settings")
    FVSettingsSaveData GetCurrentSettings() const;

    /**
     * Returns the text scale multiplier for the current text size setting.
     * All UMG widget blueprints call this to set their font sizes.
     *
     *   Small = 0.80 | Normal = 1.00 | Large = 1.20 | ExtraLarge = 1.50
     */
    UFUNCTION(BlueprintPure, Category = "Settings")
    float GetTextSizeMultiplier() const;

    /**
     * Returns the current day length in real-world seconds.
     * VTimeSubsystem calls this (instead of reading ValdruunConstants::RealSecondsPerGameDay
     * directly) so the player's day length preference takes effect immediately.
     *
     * Maps DayLengthMinutes → seconds:
     *   24 min → 1440s | 48 min → 2880s (default) | 72 min → 4320s
     */
    UFUNCTION(BlueprintPure, Category = "Settings")
    float GetDayLengthSeconds() const;


    // ─────────────────────────────────────────────────────────────────────
    // ACTIVE SAVE SLOT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the index of the save slot currently loaded into the game.
     * -1 means no save is loaded (main menu, or new game not yet saved).
     * VSaveLoadWidget reads this to show which slot is "currently active"
     * with a visual indicator.
     */
    UFUNCTION(BlueprintPure, Category = "Save")
    int32 GetActiveSaveSlotIndex() const;

    /**
     * Set the active save slot index. Called internally by LoadGameFromSlot()
     * and by VSaveManager after the first manual save of a new game.
     *
     * @param Index  0–2 for manual slots, 3 for auto-save, -1 for none.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void SetActiveSaveSlotIndex(int32 Index);


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM ACCESSORS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Convenience getter for VSaveManager. Equivalent to calling
     * GetSubsystem<UVSaveManager>() on this GameInstance.
     * Returns nullptr if the subsystem is not initialized (should never happen).
     */
    UFUNCTION(BlueprintPure, Category = "Subsystems")
    UVSaveManager* GetSaveManager() const;

    /**
     * Convenience getter for VDifficultySubsystem.
     * Returns nullptr if the subsystem is not initialized (should never happen).
     */
    UFUNCTION(BlueprintPure, Category = "Subsystems")
    UVDifficultySubsystem* GetDifficultySubsystem() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast whenever ApplySettings() is called with a new settings snapshot.
     * Bind this in Blueprint to respond to colorblind mode, text size, or
     * visual effects changes without polling each frame.
     */
    UPROPERTY(BlueprintAssignable, Category = "Settings")
    FOnSettingsChanged OnSettingsChanged;


private:

    /**
     * Live settings snapshot for the current session.
     * Initialized to defaults in Init(), then updated by ApplySettings().
     * Saved to disk by SaveCurrentSettings().
     */
    UPROPERTY()
    FVSettingsSaveData CurrentSettings;

    /**
     * The save slot currently loaded into the game (0–2 = manual, 3 = auto).
     * -1 means the main menu is open with no active save (new game, or loaded
     * and then quit to menu without reloading).
     */
    UPROPERTY()
    int32 ActiveSaveSlotIndex = -1;

    /**
     * Name of the dedicated settings save slot.
     * Stores only FVSettingsSaveData so settings persist before any game save exists.
     * This slot is separate from the 4 game slots (SaveSlot_0 through SaveSlot_Auto).
     */
    static const FString SettingsSaveSlotName;
};
