#include "VValdruunGameInstance.h"

#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

// VSaveManager and VDifficultySubsystem are UGameInstanceSubsystems.
// GetSubsystem<T>() retrieves them from this GameInstance without manual registration.
#include "Save/VSaveManager.h"
#include "World/VDifficultySubsystem.h"
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// STATIC MEMBER DEFINITION
// ─────────────────────────────────────────────────────────────────────────────

// The dedicated slot name for settings-only saves (separate from the 4 game slots).
// Written when no game is loaded so accessibility prefs survive between sessions.
const FString UVValdruunGameInstance::SettingsSaveSlotName = TEXT("SaveSlot_Settings");


// ─────────────────────────────────────────────────────────────────────────────
// UGAMEINSTANCE LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVValdruunGameInstance::Init()
{
    Super::Init();

    // Try to load previously saved settings from the dedicated settings slot.
    // This runs before any level is loaded, so colorblind / text-size / subtitles
    // are already active when the main menu appears.
    if (UGameplayStatics::DoesSaveGameExist(SettingsSaveSlotName, VSaveSlots::UserIndex))
    {
        UVValdruunSaveGame* SettingsSave = Cast<UVValdruunSaveGame>(
            UGameplayStatics::LoadGameFromSlot(SettingsSaveSlotName, VSaveSlots::UserIndex));

        if (SettingsSave)
        {
            // Apply saved settings without broadcasting OnSettingsChanged yet  - 
            // there are no UI widgets alive at Init() time to receive the event.
            CurrentSettings = SettingsSave->SettingsData;
            UE_LOG(LogTemp, Log, TEXT("VValdruunGameInstance: Loaded saved settings from '%s'."),
                *SettingsSaveSlotName);
        }
        else
        {
            // File exists but failed to deserialize  -  use defaults and log the issue.
            UE_LOG(LogTemp, Warning,
                TEXT("VValdruunGameInstance: Settings slot '%s' exists but failed to load. Using defaults."),
                *SettingsSaveSlotName);
        }
    }
    else
    {
        // First run  -  no settings file yet. CurrentSettings already holds defaults
        // from FVSettingsSaveData's UPROPERTY initializers.
        UE_LOG(LogTemp, Log,
            TEXT("VValdruunGameInstance: No settings save found. Using defaults."));
    }
}

void UVValdruunGameInstance::Shutdown()
{
    // Persist the current settings before the game exits.
    // This covers cases where the player never opened Settings on this session
    // but difficulty changed via VSaveManager during gameplay.
    SaveCurrentSettings();

    // Pause playtime tracking so the timer doesn't fire during shutdown.
    if (UVSaveManager* SaveMgr = GetSaveManager())
    {
        SaveMgr->PausePlaytimeTracking();
    }

    Super::Shutdown();
}


// ─────────────────────────────────────────────────────────────────────────────
// GAME FLOW
// ─────────────────────────────────────────────────────────────────────────────

void UVValdruunGameInstance::StartNewGame()
{
    // Step 1: No save slot is active  -  this game hasn't been saved yet.
    ActiveSaveSlotIndex = -1;

    // Step 2: Reset all subsystem state so no data from a previous session leaks.
    // VSaveManager handles distributing the reset to each subsystem.
    if (UVSaveManager* SaveMgr = GetSaveManager())
    {
        SaveMgr->MarkDirty(); // Nothing to reload  -  mark dirty so auto-save will write.
    }

    // Step 3: Reset settings to defaults for the new playthrough.
    // (Player can change them at any time once they're in-game.)
    FVSettingsSaveData DefaultSettings;
    ApplySettings(DefaultSettings);

    // Step 4: Start accumulating playtime from the very first frame.
    if (UVSaveManager* SaveMgr = GetSaveManager())
    {
        SaveMgr->StartPlaytimeTracking();
    }

    // Step 5: Open the opening cinematic level.
    // The cinematic level's Blueprint calls TransitionToFirstaria() when it ends.
    UGameplayStatics::OpenLevel(this, VLevelNames::OpeningCinematic);

    UE_LOG(LogTemp, Log, TEXT("VValdruunGameInstance: StartNewGame  -  opening '%s'."),
        *VLevelNames::OpeningCinematic.ToString());
}

void UVValdruunGameInstance::TransitionToFirstaria()
{
    // Called by the opening cinematic level's Blueprint end-event.
    // Auto-save fires here: "first city visit" trigger will handle it
    // when VQuestManager::RecordCityVisit(VCityIDs::Firstaria) is called
    // by a trigger volume in L_Firstaria.

    UGameplayStatics::OpenLevel(this, VLevelNames::Firstaria);

    UE_LOG(LogTemp, Log, TEXT("VValdruunGameInstance: TransitionToFirstaria  -  opening '%s'."),
        *VLevelNames::Firstaria.ToString());
}

void UVValdruunGameInstance::LoadGameFromSlot(int32 SlotIndex)
{
    // Validate slot range: 0–2 = manual, 3 = auto-save.
    if (SlotIndex < 0 || SlotIndex >= VSaveSlots::TotalSlots)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VValdruunGameInstance::LoadGameFromSlot  -  invalid SlotIndex %d. "
                 "Valid range is 0–%d."),
            SlotIndex, VSaveSlots::TotalSlots - 1);
        return;
    }

    UVSaveManager* SaveMgr = GetSaveManager();
    if (!SaveMgr)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VValdruunGameInstance::LoadGameFromSlot  -  VSaveManager not available."));
        return;
    }

    // Step 1: Tell VSaveManager to restore all subsystems from this slot.
    // LoadFromSlot returns false if the slot is empty or the data is corrupt.
    const bool bSuccess = SaveMgr->LoadFromSlot(SlotIndex);
    if (!bSuccess)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VValdruunGameInstance::LoadGameFromSlot  -  slot %d is empty or corrupt."),
            SlotIndex);
        return;
    }

    // Step 2: Read the save's settings block and apply it now, so the player's
    // accessibility and difficulty preferences are live before the level loads.
    UVValdruunSaveGame* SaveData = SaveMgr->GetSlotSaveData(SlotIndex);
    if (SaveData)
    {
        ApplySettings(SaveData->SettingsData);
    }

    // Step 3: Record which slot is currently in use.
    ActiveSaveSlotIndex = SlotIndex;

    // Step 4: Resume playtime tracking from where this save left off.
    SaveMgr->StartPlaytimeTracking();

    // Step 5: Open the appropriate level.
    // For the prototype all saves load into Firstaria. Full chapter-to-level
    // mapping (Traderna, Irongate, etc.) is wired in a later phase.
    UGameplayStatics::OpenLevel(this, VLevelNames::Firstaria);

    UE_LOG(LogTemp, Log,
        TEXT("VValdruunGameInstance::LoadGameFromSlot  -  loaded slot %d, opening '%s'."),
        SlotIndex, *VLevelNames::Firstaria.ToString());
}

void UVValdruunGameInstance::ReturnToMainMenu()
{
    // Pause playtime so the counter doesn't accumulate while in the main menu.
    if (UVSaveManager* SaveMgr = GetSaveManager())
    {
        SaveMgr->PausePlaytimeTracking();
    }

    // Note: Do NOT save here. The caller (VPauseMenuWidget) is responsible for
    // calling VSaveManager::IsDirty() and presenting an "Unsaved changes" dialog
    // before calling this function.

    UGameplayStatics::OpenLevel(this, VLevelNames::MainMenu);

    UE_LOG(LogTemp, Log, TEXT("VValdruunGameInstance::ReturnToMainMenu  -  opening main menu."));
}

void UVValdruunGameInstance::QuitGame()
{
    // Quit through the first local player controller.
    // VPauseMenuWidget checks VSaveManager::IsDirty() before calling this
    // and presents an "Unsaved changes" dialog if needed.
    APlayerController* PC = GetFirstLocalPlayerController();
    if (!PC)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VValdruunGameInstance::QuitGame  -  no PlayerController found. "
                 "Attempting quit anyway."));
    }

    UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
}


// ─────────────────────────────────────────────────────────────────────────────
// SETTINGS
// ─────────────────────────────────────────────────────────────────────────────

void UVValdruunGameInstance::ApplySettings(const FVSettingsSaveData& NewSettings)
{
    // Step 1: Store the new snapshot as the live settings for this session.
    CurrentSettings = NewSettings;

    // Step 2: Propagate the difficulty change to VDifficultySubsystem immediately.
    // All combat systems query VDifficultySubsystem at runtime  -  never cache it.
    if (UVDifficultySubsystem* DiffSys = GetDifficultySubsystem())
    {
        DiffSys->SetDifficulty(NewSettings.Difficulty);
    }

    // Step 3: Notify all Blueprint UI listeners (colorblind palettes, text sizes,
    // reduced-FX flags, etc.). They respond via their OnSettingsChanged binding.
    OnSettingsChanged.Broadcast(CurrentSettings);

    UE_LOG(LogTemp, Log, TEXT("VValdruunGameInstance::ApplySettings  -  settings applied and broadcast."));
}

void UVValdruunGameInstance::SaveCurrentSettings()
{
    if (ActiveSaveSlotIndex >= 0 && ActiveSaveSlotIndex < VSaveSlots::TotalSlots)
    {
        // A game save exists  -  write settings into that slot via VSaveManager.
        // VSaveManager::SaveToSlot will pack CurrentSettings into SettingsData
        // when it calls CollectSaveData(). For now we persist to the settings
        // slot as the authoritative copy (the game save is updated on next manual save).
        //
        // Additionally always write to the dedicated settings slot so preferences
        // survive even if the player never manually saves.
    }

    // Always write the dedicated settings slot regardless of whether a game is loaded.
    // This is the fallback store used by Init() on next launch.
    UVValdruunSaveGame* SettingsSave = Cast<UVValdruunSaveGame>(
        UGameplayStatics::CreateSaveGameObject(UVValdruunSaveGame::StaticClass()));

    if (!SettingsSave)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VValdruunGameInstance::SaveCurrentSettings  -  failed to create settings save object."));
        return;
    }

    SettingsSave->SettingsData = CurrentSettings;

    const bool bSaved = UGameplayStatics::SaveGameToSlot(
        SettingsSave, SettingsSaveSlotName, VSaveSlots::UserIndex);

    if (!bSaved)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VValdruunGameInstance::SaveCurrentSettings  -  failed to write slot '%s'."),
            *SettingsSaveSlotName);
    }
    else
    {
        UE_LOG(LogTemp, Log,
            TEXT("VValdruunGameInstance::SaveCurrentSettings  -  settings persisted to '%s'."),
            *SettingsSaveSlotName);
    }
}

FVSettingsSaveData UVValdruunGameInstance::GetCurrentSettings() const
{
    // Returns the in-memory snapshot. VSettingsWidget calls this on open
    // to pre-populate all controls with the player's current preferences.
    return CurrentSettings;
}

float UVValdruunGameInstance::GetTextSizeMultiplier() const
{
    // Maps EVTextSize enum value to the scale multiplier documented in GDD § 13.
    // Blueprint UMG text widgets call this to set their font size.
    switch (CurrentSettings.TextSize)
    {
        case EVTextSize::Small:      return 0.80f;
        case EVTextSize::Normal:     return 1.00f;
        case EVTextSize::Large:      return 1.20f;
        case EVTextSize::ExtraLarge: return 1.50f;
        default:                     return 1.00f;
    }
}

float UVValdruunGameInstance::GetDayLengthSeconds() const
{
    // Converts the DayLengthMinutes setting to seconds.
    // VTimeSubsystem queries this instead of reading VGameConstants::RealSecondsPerGameDay
    // directly, so the player's day length preference takes effect immediately.
    //
    // Note: VGameConstants::DayLengthNormalMinutes == 48, which corresponds to
    // RealSecondsPerGameDay == 2880s. The Short and Long options scale proportionally.
    switch (CurrentSettings.DayLengthMinutes)
    {
        case ValdruunConstants::DayLengthShortMinutes:
            return static_cast<float>(ValdruunConstants::DayLengthShortMinutes) * 60.0f;   // 1440s
        case ValdruunConstants::DayLengthLongMinutes:
            return static_cast<float>(ValdruunConstants::DayLengthLongMinutes) * 60.0f;    // 4320s
        default:
            // Normal (48 min = 2880s)  -  matches VGameConstants::RealSecondsPerGameDay.
            return static_cast<float>(ValdruunConstants::DayLengthNormalMinutes) * 60.0f;  // 2880s
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// ACTIVE SAVE SLOT
// ─────────────────────────────────────────────────────────────────────────────

int32 UVValdruunGameInstance::GetActiveSaveSlotIndex() const
{
    return ActiveSaveSlotIndex;
}

void UVValdruunGameInstance::SetActiveSaveSlotIndex(int32 Index)
{
    // Called internally by LoadGameFromSlot() and by VSaveManager after the
    // player makes their first manual save in a new game (slot moves from -1).
    ActiveSaveSlotIndex = Index;
}


// ─────────────────────────────────────────────────────────────────────────────
// SUBSYSTEM ACCESSORS
// ─────────────────────────────────────────────────────────────────────────────

UVSaveManager* UVValdruunGameInstance::GetSaveManager() const
{
    // GetSubsystem<> looks up the subsystem by type on this GameInstance.
    // Returns nullptr only if the subsystem never initialized (should never happen).
    UVSaveManager* SaveMgr = GetSubsystem<UVSaveManager>();
    if (!SaveMgr)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VValdruunGameInstance::GetSaveManager  -  VSaveManager subsystem not found!"));
    }
    return SaveMgr;
}

UVDifficultySubsystem* UVValdruunGameInstance::GetDifficultySubsystem() const
{
    UVDifficultySubsystem* DiffSys = GetSubsystem<UVDifficultySubsystem>();
    if (!DiffSys)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VValdruunGameInstance::GetDifficultySubsystem  -  VDifficultySubsystem not found!"));
    }
    return DiffSys;
}
