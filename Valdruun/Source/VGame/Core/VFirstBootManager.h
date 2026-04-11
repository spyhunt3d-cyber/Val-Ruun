#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
#include "VFirstBootManager.generated.h"

// Forward declarations — full headers in .cpp
class UVValdruunSaveGame;
struct FVSettingsSaveData;


// Fired after accessibility settings are confirmed on first boot.
// Blueprint (VValdruunGameInstance or main menu level BP) binds here to
// proceed to the main menu and start the opening cinematic.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnFirstBootSequenceBegin);

// Fired after the opening cinematic completes on the first launch.
// Blueprint binds here to allow normal main menu flow to resume.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnFirstBootSequenceComplete);


/**
 * UVFirstBootManager
 *
 * A UGameInstanceSubsystem that manages the one-time first-launch setup.
 *
 * FIRST BOOT SEQUENCE
 * ────────────────────
 * On the very first game launch (no SaveSlot_Settings found):
 *   1. IsFirstBoot() returns true — Blueprint shows VAccessibilityPreScreenWidget.
 *   2. Player confirms settings → NotifyAccessibilitySettingsConfirmed() called.
 *      Settings are immediately written to SaveSlot_Settings and bIsFirstBoot=false.
 *      OnFirstBootSequenceBegin fires.
 *   3. Main menu loads. Opening cinematic plays WITHOUT a skip option
 *      because CanSkipOpeningCinematic() returns false.
 *   4. After the cinematic, Blueprint calls NotifyOpeningCinematicComplete().
 *      bOpeningCinematicComplete=true is written to SaveSlot_Settings.
 *      OnFirstBootSequenceComplete fires.
 *   5. From this point on, all subsequent launches skip the pre-screen and
 *      allow cinematic skip.
 *
 * WHY A SEPARATE SAVE SLOT
 * ─────────────────────────
 * The first-boot flag must survive even if the player deletes all gameplay
 * saves (manual slots 0–2 and auto-save). Storing it on a gameplay save
 * slot would cause the accessibility pre-screen to incorrectly re-appear
 * after a full save deletion. VSaveSlots::Settings is never shown in the
 * save/load UI and is never deleted by VSaveManager::DeleteSlot().
 *
 * IF THE PLAYER QUITS BETWEEN STEPS 2 AND 4
 * ───────────────────────────────────────────
 * Step 2 writes bIsFirstBoot=false to the slot immediately on settings
 * confirm, so the accessibility pre-screen will NOT re-appear next launch.
 * However, CanSkipOpeningCinematic() remains false until Step 4, so the
 * cinematic will still play in full on the next launch (without skip)
 * before normal flow resumes. This is the intended graceful fallback.
 *
 * GDD reference: § 14 — First Boot Sequence
 * Phase 67 — Game Over Screen & First Boot
 */
UCLASS()
class VGAME_API UVFirstBootManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by UE5 when the game instance creates this subsystem.
     * Loads SaveSlot_Settings to check for first-boot and cinematic flags.
     * If no settings save exists (truly first launch), sets bIsFirstBoot=true.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if this is the first time the game has been launched
     * (no SaveSlot_Settings was found during Initialize).
     *
     * Blueprint reads this in the main menu level's BeginPlay to decide
     * whether to show VAccessibilityPreScreenWidget or go directly to the
     * main menu. Becomes false after NotifyAccessibilitySettingsConfirmed().
     */
    UFUNCTION(BlueprintPure, Category = "First Boot")
    bool IsFirstBoot() const { return bIsFirstBoot; }

    /**
     * Returns true if the opening cinematic has been watched to completion
     * at least once (NotifyOpeningCinematicComplete has been called and saved).
     *
     * Blueprint uses this to decide whether to show/hide the skip input prompt
     * on the opening cinematic. False = skip is not allowed (first launch).
     */
    UFUNCTION(BlueprintPure, Category = "First Boot")
    bool CanSkipOpeningCinematic() const { return bOpeningCinematicComplete; }


    // ─────────────────────────────────────────────────────────────────────
    // CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by VAccessibilityPreScreenWidget when the player presses Confirm.
     *
     * Immediately writes the chosen settings to SaveSlot_Settings so they
     * survive even if the player quits before watching the cinematic.
     * Also sets bIsFirstBoot=false so the pre-screen never re-appears.
     * Fires OnFirstBootSequenceBegin so Blueprint knows to load the main menu.
     *
     * @param InTextSize           Chosen text size tier.
     * @param bInSubtitlesEnabled  Whether subtitles should be enabled.
     * @param InColorblindMode     Chosen colorblind filter (None = off).
     */
    UFUNCTION(BlueprintCallable, Category = "First Boot")
    void NotifyAccessibilitySettingsConfirmed(
        EVTextSize       InTextSize,
        bool             bInSubtitlesEnabled,
        EVColorblindMode InColorblindMode);

    /**
     * Called by Blueprint when the opening cinematic plays to completion
     * during a first-boot run (when CanSkipOpeningCinematic was false).
     *
     * Writes bOpeningCinematicComplete=true to SaveSlot_Settings.
     * Fires OnFirstBootSequenceComplete so Blueprint resumes normal flow.
     *
     * No-op if CanSkipOpeningCinematic() is already true (subsequent launches).
     */
    UFUNCTION(BlueprintCallable, Category = "First Boot")
    void NotifyOpeningCinematicComplete();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after accessibility settings are confirmed and saved.
     * Blueprint binds here to begin loading the main menu and starting
     * the opening cinematic (with skip locked on first boot).
     */
    UPROPERTY(BlueprintAssignable, Category = "First Boot")
    FOnFirstBootSequenceBegin OnFirstBootSequenceBegin;

    /**
     * Fires after NotifyOpeningCinematicComplete() writes the completion flag.
     * Blueprint binds here to allow the normal main menu flow to resume.
     */
    UPROPERTY(BlueprintAssignable, Category = "First Boot")
    FOnFirstBootSequenceComplete OnFirstBootSequenceComplete;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if no SaveSlot_Settings was found during Initialize().
     * Set to false by NotifyAccessibilitySettingsConfirmed().
     */
    bool bIsFirstBoot = false;

    /**
     * True once the opening cinematic has been watched to completion.
     * Set by NotifyOpeningCinematicComplete(). Persisted in SaveSlot_Settings.
     */
    bool bOpeningCinematicComplete = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to load SaveSlot_Settings and populate bIsFirstBoot /
     * bOpeningCinematicComplete from the stored flags.
     *
     * @return true if the save was found and loaded; false if no save exists.
     */
    bool LoadSettingsSave();

    /**
     * Write the current first-boot flags and the provided settings data
     * to SaveSlot_Settings via UGameplayStatics::SaveGameToSlot().
     *
     * The flags (Settings_FirstBootComplete, Settings_CinematicComplete) are
     * stored in DecisionFlags using "Settings_" prefixed FName keys to avoid
     * collision with gameplay decision flags.
     *
     * Logs a warning if the write fails (disk full, platform error, etc.).
     *
     * @param InSettings  The FVSettingsSaveData to persist alongside the flags.
     */
    void WriteSettingsSave(const FVSettingsSaveData& InSettings);
};
