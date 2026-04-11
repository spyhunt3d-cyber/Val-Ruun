#include "Core/VFirstBootManager.h"
#include "Save/VValdruunSaveGame.h"
#include "Save/VSaveManager.h"
#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVFirstBootManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Check whether SaveSlot_Settings exists to determine if this is the first launch.
    // This fires before any level loads, so the save query is always safe.
    const bool bSaveFound = LoadSettingsSave();
    if (!bSaveFound)
    {
        // No settings save found — treat this as a first-boot run.
        bIsFirstBoot              = true;
        bOpeningCinematicComplete = false;
        UE_LOG(LogTemp, Log, TEXT("VFirstBootManager: No settings save found. First boot detected."));
    }
}


// =============================================================================
// CONTROL
// =============================================================================

void UVFirstBootManager::NotifyAccessibilitySettingsConfirmed(
    EVTextSize       InTextSize,
    bool             bInSubtitlesEnabled,
    EVColorblindMode InColorblindMode)
{
    // Build the settings struct from the player's choices.
    // Difficulty is not set here — it defaults to EVDifficulty::Unveiled (Normal)
    // and can be changed at any inn. Other fields default to their FVSettingsSaveData defaults.
    FVSettingsSaveData Settings;
    Settings.TextSize          = InTextSize;
    Settings.bSubtitlesEnabled = bInSubtitlesEnabled;
    Settings.ColorblindMode    = InColorblindMode;

    // Mark first boot as complete in-memory BEFORE writing the save, so
    // WriteSettingsSave records the correct flag value (1 = complete).
    bIsFirstBoot = false;

    // Persist immediately so these settings survive even if the player quits
    // before watching the opening cinematic.
    WriteSettingsSave(Settings);

    UE_LOG(LogTemp, Log,
        TEXT("VFirstBootManager: Accessibility settings confirmed. TextSize=%d Subtitles=%s Colorblind=%d"),
        static_cast<int32>(InTextSize),
        bInSubtitlesEnabled ? TEXT("true") : TEXT("false"),
        static_cast<int32>(InColorblindMode));

    // Signal Blueprint to proceed — main menu loads and cinematic starts.
    OnFirstBootSequenceBegin.Broadcast();
}

void UVFirstBootManager::NotifyOpeningCinematicComplete()
{
    // No-op on subsequent launches — the flag is already written.
    if (bOpeningCinematicComplete)
    {
        return;
    }

    bOpeningCinematicComplete = true;

    // Load any settings we already wrote during NotifyAccessibilitySettingsConfirmed()
    // so we don't clobber them with FVSettingsSaveData defaults.
    UVValdruunSaveGame* Existing = Cast<UVValdruunSaveGame>(
        UGameplayStatics::LoadGameFromSlot(VSaveSlots::Settings, VSaveSlots::UserIndex));

    // If no existing save is found (e.g., first call to this function without
    // a prior NotifyAccessibilitySettingsConfirmed call), use defaults.
    const FVSettingsSaveData Settings = Existing ? Existing->SettingsData : FVSettingsSaveData{};
    WriteSettingsSave(Settings);

    UE_LOG(LogTemp, Log,
        TEXT("VFirstBootManager: Opening cinematic complete. Flags written to settings slot."));

    OnFirstBootSequenceComplete.Broadcast();
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

bool UVFirstBootManager::LoadSettingsSave()
{
    UVValdruunSaveGame* Loaded = Cast<UVValdruunSaveGame>(
        UGameplayStatics::LoadGameFromSlot(VSaveSlots::Settings, VSaveSlots::UserIndex));

    if (!Loaded)
    {
        // No settings save exists — this is a first launch.
        return false;
    }

    // Read the first-boot completion flags from the save's DecisionFlags map.
    // "Settings_FirstBootComplete" value of 1 means the pre-screen has been shown.
    // "Settings_CinematicComplete" value of 1 means the cinematic has been watched.
    const int32 FirstBootFlag  = Loaded->DecisionFlags.FindRef(FName("Settings_FirstBootComplete"));
    const int32 CinematicFlag  = Loaded->DecisionFlags.FindRef(FName("Settings_CinematicComplete"));

    bIsFirstBoot              = (FirstBootFlag == 0);
    bOpeningCinematicComplete = (CinematicFlag != 0);

    UE_LOG(LogTemp, Log,
        TEXT("VFirstBootManager: Settings save loaded. FirstBootComplete=%d CinematicComplete=%d"),
        FirstBootFlag, CinematicFlag);

    return true;
}

void UVFirstBootManager::WriteSettingsSave(const FVSettingsSaveData& InSettings)
{
    // Create a fresh save object. We always overwrite the entire settings slot —
    // it is a small, self-contained file and partial-update logic would be fragile.
    UVValdruunSaveGame* Save = Cast<UVValdruunSaveGame>(
        UGameplayStatics::CreateSaveGameObject(UVValdruunSaveGame::StaticClass()));

    if (!Save)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VFirstBootManager::WriteSettingsSave — failed to create save game object."));
        return;
    }

    // Store the accessibility/difficulty preferences.
    Save->SettingsData = InSettings;

    // Store the first-boot flags in the DecisionFlags map using prefixed keys
    // to avoid colliding with gameplay decision flag names.
    Save->DecisionFlags.Add(FName("Settings_FirstBootComplete"), bIsFirstBoot ? 0 : 1);
    Save->DecisionFlags.Add(FName("Settings_CinematicComplete"), bOpeningCinematicComplete ? 1 : 0);

    const bool bSuccess = UGameplayStatics::SaveGameToSlot(
        Save, VSaveSlots::Settings, VSaveSlots::UserIndex);

    if (!bSuccess)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VFirstBootManager::WriteSettingsSave — SaveGameToSlot failed for slot '%s'."),
            *VSaveSlots::Settings);
    }
}
