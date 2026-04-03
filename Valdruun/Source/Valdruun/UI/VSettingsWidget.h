#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Save/VValdruunSaveGame.h"   // FVSettingsSaveData
#include "VSettingsWidget.generated.h"

// Forward declarations — full headers in .cpp.
class UVValdruunGameInstance;
class UVDifficultySubsystem;


/**
 * UVSettingsWidget
 *
 * The settings screen — opened as an overlay from VMainMenuWidget or VPauseMenuWidget.
 * All visual controls (dropdowns, toggles, sliders) are created in Blueprint.
 * This C++ class manages the settings snapshot, apply/revert logic, and
 * forwarding the confirmed changes to VValdruunGameInstance::ApplySettings().
 *
 * SETTINGS MANAGED
 * ─────────────────
 *   Difficulty        — WovenPath / Unveiled / Nullborn (EVDifficulty)
 *                       Applies live via VDifficultySubsystem — changeable at any time.
 *   Colorblind Mode   — None / Protanopia / Deuteranopia / Tritanopia
 *   Text Size         — Small (80%) / Normal (100%) / Large (120%) / Extra Large (150%)
 *   Subtitles         — Toggle bool
 *   Reduced VFX       — Toggle bool
 *   Day Length        — Short (24 min) / Normal (48 min) / Long (72 min)
 *
 * APPLY / REVERT PATTERN
 * ───────────────────────
 * NativeConstruct takes a snapshot of current settings into PendingSettings.
 * Blueprint controls update PendingSettings as the player interacts.
 * Confirm: calls ApplyAndSave() — writes PendingSettings to GameInstance + saves to disk.
 * Cancel:  calls RevertChanges() — discards PendingSettings, fires OnSettingsReverted
 *          so Blueprint can reset all controls back to their original values.
 *
 * GDD reference:       § 4.1 — Difficulty | § 13 — Accessibility
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 */
UCLASS()
class VALDRUUN_API UVSettingsWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UUserWidget lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the widget is constructed.
     * Takes a snapshot of the current settings into PendingSettings and
     * fires PopulateControls so Blueprint can pre-fill every control.
     */
    virtual void NativeConstruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // SETTINGS MUTATION (called by Blueprint as the player changes controls)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the difficulty in the pending snapshot.
     * Blueprint calls this when the player changes the difficulty selector.
     *
     * @param NewDifficulty  The difficulty the player selected.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void SetPendingDifficulty(EVDifficulty NewDifficulty);

    /**
     * Set the colorblind mode in the pending snapshot.
     *
     * @param NewMode  The colorblind mode the player selected.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void SetPendingColorblindMode(EVColorblindMode NewMode);

    /**
     * Set the text size in the pending snapshot.
     *
     * @param NewSize  The text size the player selected.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void SetPendingTextSize(EVTextSize NewSize);

    /**
     * Set the subtitles toggle in the pending snapshot.
     *
     * @param bEnabled  True to enable subtitles, false to disable.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void SetPendingSubtitles(bool bEnabled);

    /**
     * Set the reduced visual effects toggle in the pending snapshot.
     *
     * @param bEnabled  True to reduce particle and screen-shake effects.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void SetPendingReducedVFX(bool bEnabled);

    /**
     * Set the day length option in the pending snapshot.
     * Accepts only 24, 48, or 72 — other values are clamped to 48 (Normal).
     *
     * @param Minutes  24 = Short, 48 = Normal, 72 = Long.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void SetPendingDayLength(int32 Minutes);


    // ─────────────────────────────────────────────────────────────────────
    // GAME SPEED SETTINGS (Phase 33 Patch B)
    // Blueprint calls these when the player changes a speed toggle in
    // Settings → Gameplay. Values are validated against valid steps;
    // invalid values log a warning and snap to the nearest valid step.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Set the combat speed in the pending snapshot.
     * Valid values: 1.0 / 1.5 / 2.0 / 3.0.
     *
     * @param Multiplier  The requested combat speed multiplier.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings|Speed")
    void SetPendingCombatSpeed(float Multiplier);

    /**
     * Set the dialogue speed in the pending snapshot.
     * Valid values: 0.0 (Instant) / 1.0 / 1.5 / 2.0.
     *
     * @param Multiplier  The requested dialogue speed multiplier.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings|Speed")
    void SetPendingDialogueSpeed(float Multiplier);

    /**
     * Set the overworld speed in the pending snapshot.
     * Valid values: 1.0 / 1.5 / 2.0.
     *
     * @param Multiplier  The requested overworld speed multiplier.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings|Speed")
    void SetPendingOverworldSpeed(float Multiplier);

    /**
     * Set the cutscene speed in the pending snapshot.
     * Valid values: 1.0 / 1.5 / 2.0.
     *
     * @param Multiplier  The requested cutscene speed multiplier.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings|Speed")
    void SetPendingCutsceneSpeed(float Multiplier);

    /**
     * Reset all four speed settings in the pending snapshot to 1.0 (Normal).
     * Blueprint calls this from the "Reset Speed to Default" button in the
     * Gameplay section.
     *
     * Fires OnSpeedSettingsReset so Blueprint resets the four toggle buttons
     * to their 1× labels without the player needing to click each one.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings|Speed")
    void ResetSpeedToDefault();


    /**
     * Fired by ResetSpeedToDefault() so Blueprint can reset all four speed
     * toggle buttons to their 1× display state without the player clicking each.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Settings|Speed")
    void OnSpeedSettingsReset();


    // ─────────────────────────────────────────────────────────────────────
    // CONFIRM / CANCEL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Apply and save the pending settings snapshot.
     *
     * Steps:
     *   1. Calls VValdruunGameInstance::ApplySettings(PendingSettings).
     *      This updates CurrentSettings, calls VDifficultySubsystem::SetDifficulty(),
     *      and broadcasts OnSettingsChanged to all UI listeners.
     *   2. Calls VValdruunGameInstance::SaveCurrentSettings() to persist to disk.
     *   3. Fires OnSettingsApplied so Blueprint can close this overlay.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void ApplyAndSave();

    /**
     * Discard the pending changes and restore the original snapshot.
     * Fires OnSettingsReverted so Blueprint can reset all controls.
     * Does NOT call ApplySettings() — the live settings are unchanged.
     */
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void RevertChanges();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS (fired by C++, implemented in Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called after NativeConstruct finishes loading the current settings.
     * Blueprint uses the snapshot to pre-populate all controls (dropdowns,
     * toggles, etc.) with the player's current preferences.
     *
     * @param CurrentSettings  The settings snapshot to display.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Settings")
    void PopulateControls(const FVSettingsSaveData& CurrentSettings);

    /**
     * Called by ApplyAndSave() after settings are committed.
     * Blueprint closes this overlay in response.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Settings")
    void OnSettingsApplied();

    /**
     * Called by RevertChanges() after the snapshot is discarded.
     * Blueprint resets all controls back to OriginalSettings' values.
     *
     * @param OriginalSettings  The snapshot taken at widget open time.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Settings")
    void OnSettingsReverted(const FVSettingsSaveData& InOriginalSettings);


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (readable by Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The settings snapshot the player is currently editing.
     * Updated incrementally as each control changes.
     * Written to the GameInstance only when ApplyAndSave() is called.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Settings")
    FVSettingsSaveData PendingSettings;

    /**
     * The settings snapshot taken when this widget opened.
     * Used by RevertChanges() to restore state if the player cancels.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Settings")
    FVSettingsSaveData OriginalSettings;


private:

    /**
     * Convenience getter — retrieves UVValdruunGameInstance from the world.
     */
    UVValdruunGameInstance* GetGameInst() const;
};
