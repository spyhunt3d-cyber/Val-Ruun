#include "World/VZoneManager.h"

// Subsystem includes  -  all subsystems we notify during zone transitions.
#include "World/VLeyLineSubsystem.h"    // Nullrift level per zone
#include "World/VWeatherSystem.h"       // Weather per zone
#include "World/VTimeSubsystem.h"       // Day/night cycle, dungeon time pause
#include "Audio/VAudioManager.h"        // Kingdom music switching
#include "Spawning/VSpawnManager.h"     // Enemy spawn volumes
#include "Quests/VQuestManager.h"       // First-visit quest flags
#include "Save/VSaveManager.h"          // Auto-save dirty mark
#include "VGameFlowManager.h"           // Current chapter number
#include "VTypes.h"                     // VKingdomIDs namespace, EVKingdom

// UE5 engine includes
#include "Engine/GameInstance.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVZoneManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Build the ZoneID → UVZoneData lookup map from the designer-assigned asset array.
    // This runs once at game start and gives us O(1) lookups in TransitionToZone().
    for (UVZoneData* ZoneData : AllZoneDataAssets)
    {
        if (!ZoneData)
        {
            // A null entry in the array means an unassigned slot in the editor.
            UE_LOG(LogTemp, Warning,
                TEXT("VZoneManager: Null entry in AllZoneDataAssets  -  check BP_VZoneManager class defaults."));
            continue;
        }

        if (ZoneData->ZoneID == NAME_None)
        {
            // A zone asset without a ZoneID won't be findable at runtime.
            UE_LOG(LogTemp, Warning,
                TEXT("VZoneManager: Zone asset '%s' has ZoneID = NAME_None. Assign a ZoneID in the data asset."),
                *ZoneData->GetName());
            continue;
        }

        if (ZoneRegistry.Contains(ZoneData->ZoneID))
        {
            // Two assets with the same ZoneID  -  the second one wins. Warn loudly.
            UE_LOG(LogTemp, Warning,
                TEXT("VZoneManager: Duplicate ZoneID '%s' in AllZoneDataAssets. The first entry will be replaced."),
                *ZoneData->ZoneID.ToString());
        }

        ZoneRegistry.Add(ZoneData->ZoneID, ZoneData);
    }

    UE_LOG(LogTemp, Log,
        TEXT("VZoneManager: Initialized with %d registered zones."), ZoneRegistry.Num());
}

void UVZoneManager::Deinitialize()
{
    // Clear all state so we don't hold stale references across level transitions
    // or when the player returns to the main menu.
    ZoneRegistry.Empty();
    VisitedZones.Empty();
    CurrentZoneID  = NAME_None;
    PreviousZoneID = NAME_None;
    bTransitionInProgress = false;
    bTimePausedForDungeon = false;

    Super::Deinitialize();
}


// =============================================================================
// ZONE TRANSITIONS  -  PRIMARY API
// =============================================================================

void UVZoneManager::TransitionToZone(FName ZoneID)
{
    // ── Step 1: Validate the transition is legal ──────────────────────────
    UVZoneData* NewZoneData = nullptr;
    if (!ValidateTransition(ZoneID, NewZoneData))
    {
        // ValidateTransition already logged the specific failure reason.
        return;
    }

    // Mark a transition as in-progress to block re-entrant calls.
    // For example, if a Blueprint event handler for OnZoneTransitioned somehow
    // calls TransitionToZone() again before the first one completes.
    bTransitionInProgress = true;

    // ── Step 2: Update zone ID tracking ──────────────────────────────────
    PreviousZoneID = CurrentZoneID;
    CurrentZoneID  = ZoneID;

    // Track whether this is the player's first visit to this zone.
    const bool bIsFirstVisit = !VisitedZones.Contains(ZoneID);
    VisitedZones.Add(ZoneID);

    UE_LOG(LogTemp, Log,
        TEXT("VZoneManager: Transitioning from '%s' to '%s'%s."),
        *PreviousZoneID.ToString(),
        *ZoneID.ToString(),
        bIsFirstVisit ? TEXT(" [FIRST VISIT]") : TEXT(""));

    // ── Step 3: Handle dungeon time pause / resume ────────────────────────
    // This must happen BEFORE setting weather and audio so time is correctly
    // paused/resumed before any time-dependent systems react.
    HandleDungeonTimePause(NewZoneData);

    // ── Step 4: Set zone weather ──────────────────────────────────────────
    // VWeatherSystem stores weather per ZoneID, so it persists across sessions
    // once set. On first visit we set it to the zone's default; on subsequent
    // visits the existing weather state is already stored in VWeatherSystem
    // (restored from save data). We always set default on entry here to match
    // the design intent of "this zone normally has this weather" for the
    // current visit, and weather events can override it via script afterwards.
    UVWeatherSystem* WeatherSystem =
        GetGameInstance()->GetSubsystem<UVWeatherSystem>();
    if (WeatherSystem)
    {
        WeatherSystem->SetZoneWeather(ZoneID, NewZoneData->DefaultWeather);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager: VWeatherSystem not found  -  zone weather not updated for '%s'."),
            *ZoneID.ToString());
    }

    // ── Step 5: Switch kingdom music ─────────────────────────────────────
    // VAudioManager::SetCurrentKingdom() is a no-op if the kingdom hasn't changed,
    // so calling it on every transition is safe  -  it only crossfades when needed.
    UVAudioManager* AudioManager =
        GetGameInstance()->GetSubsystem<UVAudioManager>();
    if (AudioManager)
    {
        const FName KingdomFName = KingdomEnumToFName(NewZoneData->Kingdom);
        if (!KingdomFName.IsNone())
        {
            // Switch to this kingdom's adaptive music layers.
            // VAudioManager handles the crossfade internally.
            AudioManager->SetCurrentKingdom(KingdomFName);
        }
        else
        {
            // EVKingdom::None zones (border territory) have no kingdom music.
            // Leave the current music playing  -  it will be set when the player
            // crosses into a proper kingdom.
            UE_LOG(LogTemp, Verbose,
                TEXT("VZoneManager: Zone '%s' has no kingdom (EVKingdom::None)  -  music not changed."),
                *ZoneID.ToString());
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager: VAudioManager not found  -  music not updated for zone '%s'."),
            *ZoneID.ToString());
    }

    // ── Step 6: Despawn old zone enemies ─────────────────────────────────
    // Clear any enemies that were active in the outgoing zone's level.
    // If the level is about to be unloaded, this prevents actors from
    // lingering after the level data is gone. If no level streaming is
    // happening (same-level zones), this clears the old spawn volume contents.
    UVSpawnManager* SpawnManager =
        GetGameInstance()->GetSubsystem<UVSpawnManager>();
    if (SpawnManager)
    {
        SpawnManager->DespawnAllVolumes();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager: VSpawnManager not found  -  enemies not despawned before zone transition."));
    }

    // ── Step 7: Set initial Nullrift level (first visit only) ─────────────
    // On first visit, seed the ley line subsystem with the zone's designed
    // starting corruption level. On subsequent visits the corruption level
    // has been altered by gameplay (anchors pulsing, purification) and is
    // managed by VLeyLineSubsystem  -  we do NOT reset it.
    if (bIsFirstVisit)
    {
        UVLeyLineSubsystem* LeyLineSystem =
            GetGameInstance()->GetSubsystem<UVLeyLineSubsystem>();
        if (LeyLineSystem)
        {
            LeyLineSystem->SetZoneNullriftLevel(ZoneID, NewZoneData->StartingNullriftLevel);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VZoneManager: VLeyLineSubsystem not found  -  Nullrift not seeded for first visit to '%s'."),
                *ZoneID.ToString());
        }
    }

    // ── Step 8: First-visit quest flag and auto-save mark ─────────────────
    if (bIsFirstVisit)
    {
        // Build the quest flag name: "FirstVisit_Firstaria", "FirstVisit_GlacierPass", etc.
        // VQuestManager stores this as a flag with value 1.
        const FName FirstVisitFlagName = FName(*(FString(TEXT("FirstVisit_")) + ZoneID.ToString()));

        UVQuestManager* QuestManager =
            GetGameInstance()->GetSubsystem<UVQuestManager>();
        if (QuestManager)
        {
            QuestManager->SetFlag(FirstVisitFlagName, 1);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VZoneManager: VQuestManager not found  -  first-visit flag not set for zone '%s'."),
                *ZoneID.ToString());
        }

        // Mark the save as dirty so the 15-minute auto-save captures this
        // first visit. VSaveManager::MarkDirty() is NOT a full save  -  it only
        // flags that a save is needed on the next auto-save interval.
        UVSaveManager* SaveManager =
            GetGameInstance()->GetSubsystem<UVSaveManager>();
        if (SaveManager)
        {
            SaveManager->MarkDirty();
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VZoneManager: VSaveManager not found  -  save not marked dirty for first visit to '%s'."),
                *ZoneID.ToString());
        }

        // Broadcast the first-visit delegate BEFORE OnZoneTransitioned so
        // quest systems have a chance to react before Blueprint opens the
        // transition widget.
        OnZoneFirstVisit.Broadcast(ZoneID);
    }

    // ── Step 9: Broadcast the main transition delegate ────────────────────
    // Blueprint binds here to:
    //   • Show the VZoneTransitionWidget fade-to-black animation.
    //   • Trigger level streaming (load new level, unload old one).
    //   • Call NotifyZoneLevelLoaded() when the new level's actors are ready.
    OnZoneTransitioned.Broadcast(PreviousZoneID, CurrentZoneID, NewZoneData);

    // The transition is no longer "in progress" from VZoneManager's perspective.
    // Level streaming and widget animation are now the responsibility of Blueprint.
    bTransitionInProgress = false;
}

void UVZoneManager::NotifyZoneLevelLoaded()
{
    // Guard against calls before any zone has been entered.
    if (CurrentZoneID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager: NotifyZoneLevelLoaded() called but no zone is active. "
                 "Call TransitionToZone() first."));
        return;
    }

    const UVZoneData* CurrentData = GetCurrentZoneData();

    // ── Step 10: Spawn enemies in the new zone ────────────────────────────
    // Only spawn if the zone is NOT a safe zone  -  cities and rest areas should
    // never have enemy spawn volumes activate on entry.
    // CurrentData being null is an edge case (zone ID no longer in registry after
    // a hot-reload), so fail-open and skip spawning rather than crash.
    UVSpawnManager* SpawnManager =
        GetGameInstance()->GetSubsystem<UVSpawnManager>();
    if (SpawnManager)
    {
        const bool bZoneIsSafe = (CurrentData && CurrentData->IsSafeZone());
        if (!bZoneIsSafe)
        {
            // All spawn volumes for the just-loaded level have now called
            // AVSpawnVolume::BeginPlay() → VSpawnManager::RegisterVolume().
            // This is the correct time to ask them to populate with enemies.
            SpawnManager->SpawnAllEligibleVolumes();
        }
        else
        {
            UE_LOG(LogTemp, Verbose,
                TEXT("VZoneManager: Zone '%s' is a safe zone  -  enemy spawn skipped."),
                *CurrentZoneID.ToString());
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager: VSpawnManager not found  -  enemies not spawned for zone '%s'."),
            *CurrentZoneID.ToString());
    }

    // ── Step 11: Signal the zone is fully ready ───────────────────────────
    // Blueprint binds here to start the VZoneTransitionWidget fade-in animation,
    // revealing the loaded zone to the player.
    OnZoneLevelReady.Broadcast(CurrentZoneID);

    UE_LOG(LogTemp, Log,
        TEXT("VZoneManager: Zone '%s' level loaded and ready."), *CurrentZoneID.ToString());
}


// =============================================================================
// QUERIES
// =============================================================================

UVZoneData* UVZoneManager::GetCurrentZoneData() const
{
    // Use GetZoneDataByID so we get consistent null-handling and logging.
    return GetZoneDataByID(CurrentZoneID);
}

UVZoneData* UVZoneManager::GetZoneDataByID(FName ZoneID) const
{
    if (ZoneID.IsNone())
    {
        return nullptr;
    }

    const TObjectPtr<UVZoneData>* FoundData = ZoneRegistry.Find(ZoneID);
    if (!FoundData || !(*FoundData))
    {
        // Not an error  -  callers often pass zones that may not be registered
        // (e.g. checking if a zone exists before transitioning).
        return nullptr;
    }

    return FoundData->Get();
}

bool UVZoneManager::IsCurrentZoneSafe() const
{
    const UVZoneData* Data = GetCurrentZoneData();
    return Data ? Data->IsSafeZone() : false;
}

bool UVZoneManager::IsCurrentZoneTimeless() const
{
    const UVZoneData* Data = GetCurrentZoneData();
    return Data ? Data->bIsDungeon : false;
}

bool UVZoneManager::HasVisitedZone(FName ZoneID) const
{
    return VisitedZones.Contains(ZoneID);
}

TArray<FName> UVZoneManager::GetAllVisitedZones() const
{
    // TSet → TArray for Blueprint-compatible return type.
    return VisitedZones.Array();
}

float UVZoneManager::GetCurrentZoneNullriftLevel() const
{
    if (CurrentZoneID.IsNone())
    {
        return 0.0f;
    }

    UVLeyLineSubsystem* LeyLineSystem =
        GetGameInstance()->GetSubsystem<UVLeyLineSubsystem>();
    if (!LeyLineSystem)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager: VLeyLineSubsystem not found  -  returning 0.0 for Nullrift level."));
        return 0.0f;
    }

    return LeyLineSystem->GetZoneNullriftLevel(CurrentZoneID);
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVZoneManager::RestoreFromSaveData(const TArray<FName>& SavedVisitedZones,
                                         FName SavedCurrentZoneID)
{
    // Rebuild the visited set from saved data.
    VisitedZones.Empty();
    for (const FName& ZoneID : SavedVisitedZones)
    {
        VisitedZones.Add(ZoneID);
    }

    // Restore previous zone ID so any code that reads PreviousZoneID immediately
    // after load sees a meaningful value rather than NAME_None.
    // CurrentZoneID will be set properly when TransitionToZone() is called
    // with SavedCurrentZoneID to actually load the level.
    PreviousZoneID = SavedCurrentZoneID;

    UE_LOG(LogTemp, Log,
        TEXT("VZoneManager: Restored %d visited zones from save. Previous zone: '%s'."),
        VisitedZones.Num(), *SavedCurrentZoneID.ToString());
}

TArray<FName> UVZoneManager::GetVisitedZonesForSave() const
{
    return VisitedZones.Array();
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

FName UVZoneManager::KingdomEnumToFName(EVKingdom Kingdom)
{
    // Map each EVKingdom enum value to the FName constant matching VKingdomIDs namespace.
    // This is the single location where the enum↔FName mapping lives  -  update here
    // when kingdoms are added or renamed.
    switch (Kingdom)
    {
        case EVKingdom::Selmyra:    return FName("Selmyra");
        case EVKingdom::Rimvael:    return FName("Rimvael");
        case EVKingdom::Aethori:    return FName("Aethori");
        case EVKingdom::MarenCourt: return FName("MarenCourt");
        case EVKingdom::Embral:     return FName("Embral");
        case EVKingdom::Durmghal:   return FName("Durmghal");
        case EVKingdom::Lumaveth:   return FName("Lumaveth");
        case EVKingdom::Noxvael:    return FName("Noxvael");
        case EVKingdom::Ferakhul:   return FName("Ferakhul");
        case EVKingdom::None:
        default:
            // None and unknown values → no kingdom music to switch to.
            return NAME_None;
    }
}

bool UVZoneManager::ValidateTransition(FName ZoneID, UVZoneData*& OutData) const
{
    // Check 1: ZoneID must not be empty.
    if (ZoneID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("VZoneManager::TransitionToZone called with NAME_None. "
                 "Provide a valid ZoneID from AllZoneDataAssets."));
        return false;
    }

    // Check 2: ZoneID must be in the registry.
    const TObjectPtr<UVZoneData>* FoundData = ZoneRegistry.Find(ZoneID);
    if (!FoundData || !(*FoundData))
    {
        UE_LOG(LogTemp, Error,
            TEXT("VZoneManager::TransitionToZone  -  ZoneID '%s' is not registered. "
                 "Add a DA_Zone_%s asset to AllZoneDataAssets in BP_VZoneManager."),
            *ZoneID.ToString(), *ZoneID.ToString());
        return false;
    }

    // Check 3: Not already in this zone (prevent no-op transitions that
    // would double-pause time in dungeons or double-set Nullrift levels).
    if (ZoneID == CurrentZoneID)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager::TransitionToZone  -  Already in zone '%s'. Transition skipped."),
            *ZoneID.ToString());
        return false;
    }

    // Check 4: Zone must be unlocked for the current chapter.
    const int32 CurrentChapter = GetCurrentChapter();
    const UVZoneData* ZoneData = FoundData->Get();
    if (ZoneData->RequiredChapter > CurrentChapter)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager::TransitionToZone  -  Zone '%s' requires Chapter %d "
                 "(currently Chapter %d). Transition blocked."),
            *ZoneID.ToString(), ZoneData->RequiredChapter, CurrentChapter);
        return false;
    }

    // Check 5: Guard against re-entrant transitions.
    if (bTransitionInProgress)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager::TransitionToZone  -  Transition to '%s' requested while "
                 "another transition is already in progress. Skipped."),
            *ZoneID.ToString());
        return false;
    }

    // All checks passed  -  pass the data back to the caller.
    OutData = FoundData->Get();
    return true;
}

void UVZoneManager::HandleDungeonTimePause(const UVZoneData* NewZoneData)
{
    UVTimeSubsystem* TimeSystem =
        GetGameInstance()->GetSubsystem<UVTimeSubsystem>();

    if (!TimeSystem)
    {
        // Not a hard error  -  time just won't pause in dungeons. Log so designers know.
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager: VTimeSubsystem not found  -  dungeon time pause not applied."));
        return;
    }

    // If we previously paused time for a dungeon, resume it now before entering the new zone.
    // This handles the dungeon→overworld transition (player leaves a dungeon).
    if (bTimePausedForDungeon)
    {
        TimeSystem->ResumeTime();
        bTimePausedForDungeon = false;

        UE_LOG(LogTemp, Verbose,
            TEXT("VZoneManager: Resumed time on exit from dungeon zone."));
    }

    // If the new zone is a dungeon, pause time now.
    // bIsDungeon is checked on the DATA ASSET (not ZoneType) to allow the edge
    // case of a SafeZone that is still timeless (e.g. a Ley Line sanctuary).
    if (NewZoneData && NewZoneData->bIsDungeon)
    {
        TimeSystem->PauseTime();
        bTimePausedForDungeon = true;

        UE_LOG(LogTemp, Verbose,
            TEXT("VZoneManager: Paused time on entry to dungeon zone '%s'."),
            *NewZoneData->ZoneID.ToString());
    }
}

int32 UVZoneManager::GetCurrentChapter() const
{
    // Read the chapter from VGameFlowManager. If it isn't available yet
    // (e.g. very early startup), fail open with chapter 0 so all zones with
    // RequiredChapter = 0 (starting zones) always pass the chapter gate.
    UVGameFlowManager* FlowManager =
        GetGameInstance()->GetSubsystem<UVGameFlowManager>();

    if (!FlowManager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VZoneManager: VGameFlowManager not found  -  assuming Chapter 0 for zone gate check."));
        return 0;
    }

    return FlowManager->GetCurrentChapter();
}
