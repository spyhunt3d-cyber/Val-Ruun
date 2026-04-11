#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "VAccessibilityPreScreenWidget.generated.h"

// Forward declarations — full header in .cpp
class UVFirstBootManager;


/**
 * UVAccessibilityPreScreenWidget
 *
 * The one-time accessibility setup screen shown before the main menu
 * on the very first game launch.
 *
 * SETTINGS EXPOSED
 * ─────────────────
 * 1. Text Size    — Small / Normal / Large / Extra Large (default: Normal)
 * 2. Subtitles    — Off / On                            (default: On)
 * 3. Colorblind   — None / Protanopia / Deuteranopia / Tritanopia (default: None)
 *
 * These three settings are chosen for the pre-screen because they are the
 * accessibility options that affect READING the game from frame one. Difficulty
 * and other preferences are left to the pause menu / in-game settings screen.
 *
 * FLOW
 * ─────
 * 1. Created and added to viewport at AccessibilityPreScreenWidgetZOrder (300).
 * 2. Player adjusts options (all start at accessibility-friendly defaults).
 * 3. Player presses Confirm — there is NO cancel/back button by design.
 *    A positive confirmation is required to write the settings save slot.
 * 4. NotifyConfirmPressed() calls VFirstBootManager::NotifyAccessibilitySettingsConfirmed().
 * 5. OnConfirmed() fires — Blueprint removes the widget and loads the main menu.
 *
 * LIVE PREVIEW
 * ─────────────
 * OnSettingChanged() fires whenever any selection changes. Blueprint can apply
 * changes immediately (e.g. resize all on-screen text) so the player sees the
 * effect before pressing Confirm.
 *
 * GDD reference: § 14 — First Boot Sequence
 * Phase 67 — Game Over Screen & First Boot
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVAccessibilityPreScreenWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // CONTROL (bind these to Blueprint UI element events)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player presses the Confirm button.
     * Reads SelectedTextSize, bSelectedSubtitlesEnabled, and SelectedColorblindMode,
     * then calls VFirstBootManager::NotifyAccessibilitySettingsConfirmed().
     * Fires OnConfirmed() so Blueprint can remove the widget and load the main menu.
     *
     * Safe to call with all options at defaults — the save still writes.
     * Logs a warning and no-ops if VFirstBootManager is not available.
     */
    UFUNCTION(BlueprintCallable, Category = "Accessibility")
    void NotifyConfirmPressed();

    /**
     * Called when the player changes the text size selector.
     * Updates SelectedTextSize and fires OnSettingChanged() for a live preview.
     *
     * @param NewTextSize  The newly selected text size tier.
     */
    UFUNCTION(BlueprintCallable, Category = "Accessibility")
    void NotifyTextSizeChanged(EVTextSize NewTextSize);

    /**
     * Called when the player toggles the subtitles option.
     * Updates bSelectedSubtitlesEnabled and fires OnSettingChanged().
     *
     * @param bEnabled  True = subtitles on; false = off.
     */
    UFUNCTION(BlueprintCallable, Category = "Accessibility")
    void NotifySubtitleToggled(bool bEnabled);

    /**
     * Called when the player changes the colorblind filter selector.
     * Updates SelectedColorblindMode and fires OnSettingChanged().
     *
     * @param NewMode  The newly selected colorblind mode (None = no filter).
     */
    UFUNCTION(BlueprintCallable, Category = "Accessibility")
    void NotifyColorblindModeChanged(EVColorblindMode NewMode);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the currently selected text size.
     * Blueprint reads this to initialize dropdowns/button states after widget creation.
     */
    UFUNCTION(BlueprintPure, Category = "Accessibility")
    EVTextSize GetSelectedTextSize() const { return SelectedTextSize; }

    /**
     * Returns true if subtitles are currently selected as enabled.
     * Blueprint reads this to set the initial toggle state.
     */
    UFUNCTION(BlueprintPure, Category = "Accessibility")
    bool GetSelectedSubtitlesEnabled() const { return bSelectedSubtitlesEnabled; }

    /**
     * Returns the currently selected colorblind mode.
     * Blueprint reads this to set the initial dropdown state.
     */
    UFUNCTION(BlueprintPure, Category = "Accessibility")
    EVColorblindMode GetSelectedColorblindMode() const { return SelectedColorblindMode; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the player presses Confirm and settings have been written.
     * Blueprint should remove this widget and call VGameFlowManager or the
     * main menu level's initialization path to proceed.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Accessibility")
    void OnConfirmed();

    /**
     * Fires whenever any setting is changed (text size, subtitles, or colorblind).
     * Blueprint applies a live preview so the player sees the effect before confirming.
     * For example: update all FText widget sizes using VValdruunGameInstance::GetTextSizeMultiplier().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Accessibility")
    void OnSettingChanged();


private:

    // ─────────────────────────────────────────────────────────────────────
    // CURRENT SELECTION STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Currently selected text size.
     * Default: Normal — readable for most players without any setup.
     * Corresponds to 1.00× text scale in VValdruunGameInstance.
     */
    EVTextSize SelectedTextSize = EVTextSize::Normal;

    /**
     * Whether subtitles are currently selected as enabled.
     * Default: true — on by default for accessibility compliance.
     * Matches the FVSettingsSaveData default.
     */
    bool bSelectedSubtitlesEnabled = true;

    /**
     * Currently selected colorblind filter mode.
     * Default: None — the majority of players do not need a colorblind filter.
     * Matches the FVSettingsSaveData default.
     */
    EVColorblindMode SelectedColorblindMode = EVColorblindMode::None;
};
