#include "VSettingsWidget.h"

#include "VValdruunGameInstance.h"
#include "VGameConstants.h"


// ─────────────────────────────────────────────────────────────────────────────
// UUSERWIDGET LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVSettingsWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSettingsWidget::NativeConstruct  -  could not find UVValdruunGameInstance. "
                 "Settings controls will not be populated."));
        return;
    }

    // Take a snapshot of the player's current settings.
    // OriginalSettings is used by RevertChanges() if the player cancels.
    // PendingSettings is updated as the player edits each control.
    OriginalSettings = GameInst->GetCurrentSettings();
    PendingSettings  = OriginalSettings;

    // Fire the Blueprint event so it can pre-fill all controls with the snapshot.
    PopulateControls(PendingSettings);
}


// ─────────────────────────────────────────────────────────────────────────────
// SETTINGS MUTATION
// ─────────────────────────────────────────────────────────────────────────────

void UVSettingsWidget::SetPendingDifficulty(EVDifficulty NewDifficulty)
{
    // Update the in-progress snapshot  -  not yet applied to the game.
    PendingSettings.Difficulty = NewDifficulty;
}

void UVSettingsWidget::SetPendingColorblindMode(EVColorblindMode NewMode)
{
    PendingSettings.ColorblindMode = NewMode;
}

void UVSettingsWidget::SetPendingTextSize(EVTextSize NewSize)
{
    PendingSettings.TextSize = NewSize;
}

void UVSettingsWidget::SetPendingSubtitles(bool bEnabled)
{
    PendingSettings.bSubtitlesEnabled = bEnabled;
}

void UVSettingsWidget::SetPendingReducedVFX(bool bEnabled)
{
    PendingSettings.bReducedVisualEffects = bEnabled;
}

void UVSettingsWidget::SetPendingDayLength(int32 Minutes)
{
    // Validate against the three allowed values.
    // Any other value (e.g. from a Blueprint slider mistake) defaults to Normal.
    if (Minutes == ValdruunConstants::DayLengthShortMinutes ||
        Minutes == ValdruunConstants::DayLengthNormalMinutes ||
        Minutes == ValdruunConstants::DayLengthLongMinutes)
    {
        PendingSettings.DayLengthMinutes = Minutes;
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSettingsWidget::SetPendingDayLength  -  invalid value %d. "
                 "Expected 24, 48, or 72. Defaulting to Normal (48)."),
            Minutes);
        PendingSettings.DayLengthMinutes = ValdruunConstants::DayLengthNormalMinutes;
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// GAME SPEED SETTINGS (Phase 33 Patch B)
// ─────────────────────────────────────────────────────────────────────────────

void UVSettingsWidget::SetPendingCombatSpeed(float Multiplier)
{
    // Store the requested multiplier in the pending snapshot.
    // VGameSpeedManager::ValidateSpeedValue() will snap it to the nearest valid
    // step {1.0, 1.5, 2.0, 3.0} when ApplySettings() is called  -  no validation here.
    if (Multiplier < 0.0f || Multiplier > 10.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSettingsWidget::SetPendingCombatSpeed  -  value %.2f is outside the "
                 "sane range [0, 10]. VGameSpeedManager will clamp it on apply."),
            Multiplier);
    }
    PendingSettings.SavedCombatSpeed = Multiplier;
}

void UVSettingsWidget::SetPendingDialogueSpeed(float Multiplier)
{
    // Valid steps: 0.0 (Instant), 1.0, 1.5, 2.0.
    // 0.0 is allowed here  -  Instant mode is a legitimate player preference.
    if (Multiplier < 0.0f || Multiplier > 10.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSettingsWidget::SetPendingDialogueSpeed  -  value %.2f is outside the "
                 "sane range [0, 10]. VGameSpeedManager will clamp it on apply."),
            Multiplier);
    }
    PendingSettings.SavedDialogueSpeed = Multiplier;
}

void UVSettingsWidget::SetPendingOverworldSpeed(float Multiplier)
{
    // Valid steps: 1.0, 1.5, 2.0.
    if (Multiplier < 0.0f || Multiplier > 10.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSettingsWidget::SetPendingOverworldSpeed  -  value %.2f is outside the "
                 "sane range [0, 10]. VGameSpeedManager will clamp it on apply."),
            Multiplier);
    }
    PendingSettings.SavedOverworldSpeed = Multiplier;
}

void UVSettingsWidget::SetPendingCutsceneSpeed(float Multiplier)
{
    // Valid steps: 1.0, 1.5, 2.0.
    if (Multiplier < 0.0f || Multiplier > 10.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSettingsWidget::SetPendingCutsceneSpeed  -  value %.2f is outside the "
                 "sane range [0, 10]. VGameSpeedManager will clamp it on apply."),
            Multiplier);
    }
    PendingSettings.SavedCutsceneSpeed = Multiplier;
}

void UVSettingsWidget::ResetSpeedToDefault()
{
    // Reset all four speed settings to 1.0 (Normal) in the pending snapshot.
    // This does NOT apply to the game yet  -  the player still needs to hit Confirm.
    PendingSettings.SavedCombatSpeed    = ValdruunConstants::GameSpeedNormal;
    PendingSettings.SavedDialogueSpeed  = ValdruunConstants::GameSpeedNormal;
    PendingSettings.SavedOverworldSpeed = ValdruunConstants::GameSpeedNormal;
    PendingSettings.SavedCutsceneSpeed  = ValdruunConstants::GameSpeedNormal;

    UE_LOG(LogTemp, Log,
        TEXT("UVSettingsWidget::ResetSpeedToDefault  -  all four speed settings reset to 1.0 (Normal)."));

    // Notify Blueprint so it can reset the four toggle buttons to their 1× display state.
    OnSpeedSettingsReset();
}


// ─────────────────────────────────────────────────────────────────────────────
// CONFIRM / CANCEL
// ─────────────────────────────────────────────────────────────────────────────

void UVSettingsWidget::ApplyAndSave()
{
    UVValdruunGameInstance* GameInst = GetGameInst();
    if (!GameInst)
    {
        return;
    }

    // Step 1: Apply the pending snapshot to the live game.
    // This broadcasts OnSettingsChanged to all UI listeners (colorblind palettes,
    // text sizes, etc.) and calls VDifficultySubsystem::SetDifficulty() immediately.
    GameInst->ApplySettings(PendingSettings);

    // Step 2: Persist to disk so settings survive the next session.
    GameInst->SaveCurrentSettings();

    UE_LOG(LogTemp, Log, TEXT("UVSettingsWidget::ApplyAndSave  -  settings applied and saved."));

    // Step 3: Tell Blueprint this overlay can close.
    OnSettingsApplied();
}

void UVSettingsWidget::RevertChanges()
{
    // Discard the pending edits  -  the live settings remain unchanged.
    PendingSettings = OriginalSettings;

    UE_LOG(LogTemp, Log,
        TEXT("UVSettingsWidget::RevertChanges  -  pending changes discarded, reverting to original."));

    // Tell Blueprint to reset all controls back to OriginalSettings.
    OnSettingsReverted(OriginalSettings);
}


// ─────────────────────────────────────────────────────────────────────────────
// PRIVATE HELPERS
// ─────────────────────────────────────────────────────────────────────────────

UVValdruunGameInstance* UVSettingsWidget::GetGameInst() const
{
    UVValdruunGameInstance* GameInst = Cast<UVValdruunGameInstance>(GetGameInstance());
    if (!GameInst)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSettingsWidget::GetGameInst  -  failed to cast to UVValdruunGameInstance. "
                 "Check Project Settings → Maps & Modes → Game Instance Class."));
    }
    return GameInst;
}
