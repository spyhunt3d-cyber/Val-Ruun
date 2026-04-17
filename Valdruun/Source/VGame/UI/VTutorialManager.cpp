#include "VTutorialManager.h"

#include "VTutorialData.h"
#include "Save/VValdruunSaveGame.h"
#include "Core/VGameEventDispatcher.h"
#include "World/VDifficultySubsystem.h"
#include "Data/VAllZonesData.h"          // VCityIDs namespace
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVTutorialManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to VGameEventDispatcher for automatic hint triggers.
    // The dispatcher is guaranteed to be available by the time subsystems initialize
    // because it is also a UGameInstanceSubsystem (same lifecycle).
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VTutorialManager: Initialize — no GameInstance. "
                    "Tutorial event bindings will not be active."));
        return;
    }

    UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
    if (!Dispatcher)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialManager: Initialize — VGameEventDispatcher not found. "
                    "Automatic hint triggers will not fire. "
                    "Tutorials can still be shown via TryFireTutorial()."));
        return;
    }

    // Each handler maps a gameplay event to one or more tutorial IDs.
    Dispatcher->OnCombatStarted.AddDynamic(this, &UVTutorialManager::HandleCombatStarted);
    Dispatcher->OnItemPickedUp.AddDynamic(this, &UVTutorialManager::HandleItemPickedUp);
    Dispatcher->OnLevelUp.AddDynamic(this, &UVTutorialManager::HandleLevelUp);
    Dispatcher->OnCompanionRecruited.AddDynamic(this, &UVTutorialManager::HandleCompanionRecruited);
    Dispatcher->OnZoneTransitioned.AddDynamic(this, &UVTutorialManager::HandleZoneTransitioned);
    Dispatcher->OnNullriftLevelChanged.AddDynamic(this, &UVTutorialManager::HandleNullriftLevelChanged);
    Dispatcher->OnBurstPhaseStarted.AddDynamic(this, &UVTutorialManager::HandleBurstPhaseStarted);
    Dispatcher->OnQuestCompleted.AddDynamic(this, &UVTutorialManager::HandleQuestCompleted);

    UE_LOG(LogTemp, Log,
           TEXT("VTutorialManager: Initialized. Bound to 8 VGameEventDispatcher delegates."));
}

void UVTutorialManager::Deinitialize()
{
    // Remove all delegate bindings to prevent stale handles on shutdown.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
        if (Dispatcher)
        {
            Dispatcher->OnCombatStarted.RemoveDynamic(this, &UVTutorialManager::HandleCombatStarted);
            Dispatcher->OnItemPickedUp.RemoveDynamic(this, &UVTutorialManager::HandleItemPickedUp);
            Dispatcher->OnLevelUp.RemoveDynamic(this, &UVTutorialManager::HandleLevelUp);
            Dispatcher->OnCompanionRecruited.RemoveDynamic(this, &UVTutorialManager::HandleCompanionRecruited);
            Dispatcher->OnZoneTransitioned.RemoveDynamic(this, &UVTutorialManager::HandleZoneTransitioned);
            Dispatcher->OnNullriftLevelChanged.RemoveDynamic(this, &UVTutorialManager::HandleNullriftLevelChanged);
            Dispatcher->OnBurstPhaseStarted.RemoveDynamic(this, &UVTutorialManager::HandleBurstPhaseStarted);
            Dispatcher->OnQuestCompleted.RemoveDynamic(this, &UVTutorialManager::HandleQuestCompleted);
        }
    }

    Super::Deinitialize();
}


// =============================================================================
// DATA REGISTRATION
// =============================================================================

void UVTutorialManager::RegisterTutorial(UVTutorialData* TutorialData)
{
    if (!IsValid(TutorialData))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialManager: RegisterTutorial — null or invalid data asset. Skipping."));
        return;
    }

    if (TutorialData->TutorialID == NAME_None)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialManager: RegisterTutorial — data asset '%s' has no TutorialID set. "
                    "Assign one in the editor."),
               *TutorialData->GetName());
        return;
    }

    if (TutorialRegistry.Contains(TutorialData->TutorialID))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialManager: RegisterTutorial — duplicate TutorialID '%s'. "
                    "Only the first registration is used. "
                    "Check for duplicate DataAssets."),
               *TutorialData->TutorialID.ToString());
        return;
    }

    TutorialRegistry.Add(TutorialData->TutorialID, TutorialData);
}

void UVTutorialManager::RegisterAllTutorials(const TArray<UVTutorialData*>& Tutorials)
{
    for (UVTutorialData* Data : Tutorials)
    {
        RegisterTutorial(Data);
    }

    UE_LOG(LogTemp, Log,
           TEXT("VTutorialManager: RegisterAllTutorials — registered %d entries "
                "(total registry size: %d)."),
           Tutorials.Num(), TutorialRegistry.Num());
}


// =============================================================================
// TRIGGERING
// =============================================================================

void UVTutorialManager::TryFireTutorial(FName TutorialID)
{
    if (TutorialID == NAME_None)
    {
        return;
    }

    // Look up the data asset. If it hasn't been registered, log and bail.
    const TObjectPtr<UVTutorialData>* Found = TutorialRegistry.Find(TutorialID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialManager: TryFireTutorial('%s') — TutorialID not in registry. "
                    "Call RegisterTutorial() with the matching DataAsset at startup."),
               *TutorialID.ToString());
        return;
    }

    UVTutorialData* Data = *Found;

    // Tier 3 entries go to the log, not the toast widget.
    if (Data->Tier == EVTutorialTier::Tier3_Log)
    {
        UnlockLogEntry(TutorialID);
        return;
    }

    // Tier 1/2: skip if already shown.
    if (ShownHintIDs.Contains(TutorialID))
    {
        return;
    }

    FireTutorial(Data);
}

void UVTutorialManager::UnlockLogEntry(FName TutorialID)
{
    if (TutorialID == NAME_None)
    {
        return;
    }

    // Idempotent — no-op if already unlocked.
    if (UnlockedLogEntryIDs.Contains(TutorialID))
    {
        return;
    }

    // Verify the entry exists in the registry. Not a hard error — the entry
    // may be unlocked before the DataAsset is registered (level load timing).
    // We store the ID anyway and fire the delegate so Blueprint can react.
    if (!TutorialRegistry.Contains(TutorialID))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VTutorialManager: UnlockLogEntry('%s') — ID not in registry. "
                    "Entry is being unlocked but tutorial text is unavailable. "
                    "Make sure to register the DataAsset before gameplay starts."),
               *TutorialID.ToString());
    }

    UnlockedLogEntryIDs.Add(TutorialID);
    OnLogEntryUnlocked.Broadcast(TutorialID);

    UE_LOG(LogTemp, Verbose,
           TEXT("VTutorialManager: Unlocked Tutorial Log entry '%s'."),
           *TutorialID.ToString());
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVTutorialManager::HasSeenHint(FName TutorialID) const
{
    return ShownHintIDs.Contains(TutorialID);
}

bool UVTutorialManager::IsLogEntryUnlocked(FName TutorialID) const
{
    return UnlockedLogEntryIDs.Contains(TutorialID);
}

TArray<UVTutorialData*> UVTutorialManager::GetUnlockedLogEntries(EVTutorialCategory Category) const
{
    TArray<UVTutorialData*> Result;

    for (const FName& EntryID : UnlockedLogEntryIDs)
    {
        const TObjectPtr<UVTutorialData>* DataPtr = TutorialRegistry.Find(EntryID);
        if (!DataPtr || !IsValid(*DataPtr))
        {
            continue;
        }

        UVTutorialData* Data = *DataPtr;

        // Filter by category unless All is requested.
        if (Category != EVTutorialCategory::All && Data->Category != Category)
        {
            continue;
        }

        Result.Add(Data);
    }

    return Result;
}

UVTutorialData* UVTutorialManager::GetTutorialData(FName TutorialID) const
{
    const TObjectPtr<UVTutorialData>* Found = TutorialRegistry.Find(TutorialID);
    if (!Found || !IsValid(*Found))
    {
        return nullptr;
    }

    return *Found;
}

bool UVTutorialManager::IsWovenPathDifficulty() const
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return false;
    }

    UVDifficultySubsystem* DifficultySys = GI->GetSubsystem<UVDifficultySubsystem>();
    if (!DifficultySys)
    {
        return false;
    }

    return DifficultySys->GetCurrentDifficulty() == EVDifficulty::WovenPath;
}


// =============================================================================
// SAVE PERSISTENCE
// =============================================================================

void UVTutorialManager::SaveToSaveGame(UVValdruunSaveGame* SaveGame) const
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VTutorialManager: SaveToSaveGame — null SaveGame passed."));
        return;
    }

    // Convert TSet<FName> → TArray<FName> because USaveGame cannot serialize TSet.
    TArray<FName> ShownArray  = ShownHintIDs.Array();
    TArray<FName> LogArray    = UnlockedLogEntryIDs.Array();

    SaveGame->TutorialData.ShownHintIDs       = MoveTemp(ShownArray);
    SaveGame->TutorialData.UnlockedLogEntryIDs = MoveTemp(LogArray);
}

void UVTutorialManager::LoadFromSaveGame(const UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VTutorialManager: LoadFromSaveGame — null SaveGame passed."));
        return;
    }

    // Rebuild TSet<FName> from the saved TArray<FName> for O(1) lookups at runtime.
    ShownHintIDs        = TSet<FName>(SaveGame->TutorialData.ShownHintIDs);
    UnlockedLogEntryIDs = TSet<FName>(SaveGame->TutorialData.UnlockedLogEntryIDs);

    UE_LOG(LogTemp, Log,
           TEXT("VTutorialManager: Loaded — %d shown hints, %d unlocked log entries."),
           ShownHintIDs.Num(), UnlockedLogEntryIDs.Num());
}

void UVTutorialManager::ResetAllProgress()
{
    ShownHintIDs.Reset();
    UnlockedLogEntryIDs.Reset();

    UE_LOG(LogTemp, Log,
           TEXT("VTutorialManager: All tutorial progress reset (NG+ or new playthrough)."));
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVTutorialManager::HandleCombatStarted(FName FirstEnemyName, bool bIsBossEncounter)
{
    // Tier 1: force-show the combat tutorial on the very first battle.
    TryFireTutorial(FName("Tutorial_CombatStart"));

    // Tier 3 Log: unlock the ATB System entry so it is available after the
    // first battle (the player has now experienced the system it describes).
    UnlockLogEntry(FName("Log_ATBSystem"));
    UnlockLogEntry(FName("Log_BreakMechanic"));
    UnlockLogEntry(FName("Log_StatusEffects"));
}

void UVTutorialManager::HandleItemPickedUp(FName ItemID, int32 Quantity)
{
    // Tier 1: fire the item-pickup tutorial the first time any item is found.
    TryFireTutorial(FName("Tutorial_ItemPickup"));
}

void UVTutorialManager::HandleLevelUp(FName CharacterName, int32 NewLevel)
{
    if (NewLevel == 5)
    {
        // Tier 2: inform the player that the second weapon slot just unlocked.
        TryFireTutorial(FName("Hint_SecondWeaponSlot"));

        // Tier 3 Log: the class system entry is relevant once the player has
        // levelled up enough to explore class growth meaningfully.
        UnlockLogEntry(FName("Log_ClassSystem"));
    }

    if (NewLevel == 10)
    {
        // Unlock the Companions log entry once the player is mid-game and
        // likely has at least one companion (companions join around Lv6–10).
        UnlockLogEntry(FName("Log_Companions"));
    }
}

void UVTutorialManager::HandleCompanionRecruited(FName CompanionID)
{
    // Tier 2: show the approval hint on the first companion recruitment.
    TryFireTutorial(FName("Hint_CompanionApproval"));

    // Tier 3 Log: unlock companion-related entries.
    UnlockLogEntry(FName("Log_Companions"));
    UnlockLogEntry(FName("Log_ApprovalSystem"));
}

void UVTutorialManager::HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID)
{
    // Tier 2: fire the Waystone hint the first time the player enters a city.
    // Cities are the only zones where Waystone charges can be spent for fast travel.
    if (IsCityZone(NewZoneID))
    {
        TryFireTutorial(FName("Hint_WaystoneCharge"));
        UnlockLogEntry(FName("Log_LeyLines"));
        UnlockLogEntry(FName("Log_DayNightCycle"));
    }

    // Unlock the Guild System log entry on first city visit
    // (guild posts are only in cities).
    if (IsCityZone(NewZoneID))
    {
        UnlockLogEntry(FName("Log_GuildSystem"));
    }
}

void UVTutorialManager::HandleNullriftLevelChanged(FName ZoneID, float NewLevel)
{
    if (NewLevel >= 0.5f)
    {
        // Tier 2: warn the player that Nullrift is becoming dangerous in this zone.
        TryFireTutorial(FName("Hint_NullriftWarning"));

        // Tier 3 Log: unlock the Nullrift entry so the player can read about it.
        UnlockLogEntry(FName("Log_Nullrift"));
    }
}

void UVTutorialManager::HandleBurstPhaseStarted(FName CharacterName)
{
    // Tier 2: show the Burst Bar hint the first time a burst activates.
    TryFireTutorial(FName("Hint_BurstBar"));

    // Tier 3 Log: unlock the Burst Phase entry.
    UnlockLogEntry(FName("Log_BurstPhase"));
}

void UVTutorialManager::HandleQuestCompleted(FName QuestID)
{
    // Quest 3 (Elder Bram's Secret) is when the world and story are revealed.
    // Unlock story-related log entries at this point.
    if (QuestID == FName("Quest_ElderBramsSecret"))
    {
        UnlockLogEntry(FName("Log_ShadowProtagonist"));
        UnlockLogEntry(FName("Log_TheCascade"));
        UnlockLogEntry(FName("Log_DifficultySettings"));
        UnlockLogEntry(FName("Log_AccessibilityOptions"));
    }
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVTutorialManager::FireTutorial(UVTutorialData* Data)
{
    if (!IsValid(Data))
    {
        return;
    }

    // Mark as shown BEFORE broadcasting so that if the handler itself calls
    // TryFireTutorial again (e.g. via a chain), it won't re-fire.
    ShownHintIDs.Add(Data->TutorialID);

    // Broadcast to Blueprint — the widget layer handles display.
    OnTutorialTriggered.Broadcast(Data);

    UE_LOG(LogTemp, Log,
           TEXT("VTutorialManager: Fired tutorial '%s' (Tier %d)."),
           *Data->TutorialID.ToString(), static_cast<int32>(Data->Tier));
}

bool UVTutorialManager::IsCityZone(FName ZoneID) const
{
    // VCityIDs namespace defines all 10 city zone IDs. Check membership directly.
    // We can't iterate a namespace, so check the known city list explicitly.
    // This is only called on zone transitions — not performance-critical.
    static const TArray<FName> KnownCityIDs =
    {
        VCityIDs::Firstaria,
        VCityIDs::Traderna,
        VCityIDs::Fraterna,
        VCityIDs::Irongate,
        VCityIDs::Tidegate,
        VCityIDs::Dawnmere,
        VCityIDs::Duskfall,
        VCityIDs::Cloudfall,
        VCityIDs::Maulvast,
        VCityIDs::Scorchwall
    };

    return KnownCityIDs.Contains(ZoneID);
}
