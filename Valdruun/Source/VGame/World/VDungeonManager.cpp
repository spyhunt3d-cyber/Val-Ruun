#include "World/VDungeonManager.h"
#include "World/VDungeonData.h"          // UVDungeonData  -  boss data, puzzle flag, etc.
#include "World/VZoneManager.h"           // UVZoneManager  -  find dungeon data via zone registry
#include "World/VZoneData.h"              // UVZoneData  -  read DungeonData field (Patch K)
#include "World/VWaystoneSubsystem.h"     // UVWaystoneSubsystem  -  UnlockBeacon on checkpoint
#include "Quests/VQuestManager.h"         // UVQuestManager  -  SetFlag for boss defeated + checkpoints
#include "Save/VSaveManager.h"            // UVSaveManager  -  MarkDirty + NotifyBossDefeated
#include "Save/VValdruunSaveGame.h"        // UVValdruunSaveGame  -  save struct read/write


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVDungeonManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache subsystem references for use on the hot notification path.
    // TWeakObjectPtr is used because GameInstanceSubsystems can technically be
    // unregistered in unexpected orders  -  using a weak reference prevents crashes.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedWaystoneSubsystem = GI->GetSubsystem<UVWaystoneSubsystem>();
        CachedQuestManager      = GI->GetSubsystem<UVQuestManager>();
        CachedSaveManager       = GI->GetSubsystem<UVSaveManager>();
    }

    if (!CachedWaystoneSubsystem.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: VWaystoneSubsystem not found at Initialize. "
                 "Checkpoint beacons will not register fast travel points."));
    }
    if (!CachedQuestManager.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: VQuestManager not found at Initialize. "
                 "Boss-defeated and checkpoint flags will not be set."));
    }
    if (!CachedSaveManager.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: VSaveManager not found at Initialize. "
                 "Dungeon progress will not trigger save-dirty marking."));
    }

    UE_LOG(LogTemp, Log,
        TEXT("VDungeonManager: Initialized. Subsystem cache ready."));
}

void UVDungeonManager::Deinitialize()
{
    // Null the cached weak pointers. DungeonRunStates is left intact  -  the save
    // system should have already called SaveToSaveGame() before we reach this point.
    CachedWaystoneSubsystem.Reset();
    CachedQuestManager.Reset();
    CachedSaveManager.Reset();

    Super::Deinitialize();
}


// =============================================================================
// NOTIFICATION API
// =============================================================================

void UVDungeonManager::NotifyCheckpointActivated(FName DungeonID, FName BeaconID)
{
    // Validate inputs before doing any work.
    if (DungeonID.IsNone() || BeaconID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: NotifyCheckpointActivated called with empty DungeonID ('%s') "
                 "or BeaconID ('%s'). Ignored."),
            *DungeonID.ToString(), *BeaconID.ToString());
        return;
    }

    // Get (or create) the run state for this dungeon.
    FVDungeonRunState& State = GetOrCreateRunState(DungeonID);

    // Guard against double-activation  -  the player may bump the checkpoint actor
    // multiple times or return to a checkpoint they already activated this session.
    if (State.ActivatedCheckpoints.Contains(BeaconID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VDungeonManager: Checkpoint '%s' in dungeon '%s' already activated. No-op."),
            *BeaconID.ToString(), *DungeonID.ToString());
        return;
    }

    // Add to the ordered list  -  the last entry is always the most recent checkpoint.
    State.ActivatedCheckpoints.Add(BeaconID);

    // Register the beacon with VWaystoneSubsystem for fast travel.
    // IsBeaconUnlocked() guards against redundant registry calls on the waystone side.
    if (CachedWaystoneSubsystem.IsValid())
    {
        CachedWaystoneSubsystem->UnlockBeacon(BeaconID);
    }

    // Set a quest flag so story logic and future systems can query checkpoint state.
    // Format: "Checkpoint_VethkarrUnderice_Beacon_MidPoint" etc.
    if (CachedQuestManager.IsValid())
    {
        const FName FlagKey = FName(*(FString("Checkpoint_") + DungeonID.ToString()
                                    + FString("_") + BeaconID.ToString()));
        CachedQuestManager->SetFlag(FlagKey, 1);
    }

    // Mark the save as dirty so checkpoint progress is not lost on exit.
    if (CachedSaveManager.IsValid())
    {
        CachedSaveManager->MarkDirty();
    }

    // Notify listeners (Blueprint plays pillar glow animation, shows toast).
    OnCheckpointActivated.Broadcast(DungeonID, BeaconID);

    UE_LOG(LogTemp, Log,
        TEXT("VDungeonManager: Checkpoint '%s' activated in dungeon '%s'. "
             "Total checkpoints this dungeon: %d."),
        *BeaconID.ToString(), *DungeonID.ToString(),
        State.ActivatedCheckpoints.Num());
}

void UVDungeonManager::NotifyEnemyGroupCleared(FName DungeonID, FName EncounterID)
{
    if (DungeonID.IsNone() || EncounterID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: NotifyEnemyGroupCleared called with empty DungeonID ('%s') "
                 "or EncounterID ('%s'). Ignored."),
            *DungeonID.ToString(), *EncounterID.ToString());
        return;
    }

    FVDungeonRunState& State = GetOrCreateRunState(DungeonID);

    // Avoid duplicate entries  -  multiple defeat notifications for the same encounter
    // can arrive if the battle manager fires more than once.
    if (State.ClearedEnemyGroups.Contains(EncounterID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VDungeonManager: EncounterID '%s' in dungeon '%s' already cleared. No-op."),
            *EncounterID.ToString(), *DungeonID.ToString());
        return;
    }

    State.ClearedEnemyGroups.Add(EncounterID);

    if (CachedSaveManager.IsValid())
    {
        CachedSaveManager->MarkDirty();
    }

    UE_LOG(LogTemp, Verbose,
        TEXT("VDungeonManager: Enemy group '%s' cleared in dungeon '%s'."),
        *EncounterID.ToString(), *DungeonID.ToString());
}

void UVDungeonManager::NotifyChestOpened(FName DungeonID, FName ChestID)
{
    if (DungeonID.IsNone() || ChestID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: NotifyChestOpened called with empty DungeonID ('%s') "
                 "or ChestID ('%s'). Ignored."),
            *DungeonID.ToString(), *ChestID.ToString());
        return;
    }

    FVDungeonRunState& State = GetOrCreateRunState(DungeonID);

    if (State.OpenedChests.Contains(ChestID))
    {
        // This is expected if Blueprint calls NotifyChestOpened on a chest that
        // was opened in a previous session  -  the check below prevents duplicate entries.
        UE_LOG(LogTemp, Verbose,
            TEXT("VDungeonManager: Chest '%s' in dungeon '%s' already marked open. No-op."),
            *ChestID.ToString(), *DungeonID.ToString());
        return;
    }

    State.OpenedChests.Add(ChestID);

    if (CachedSaveManager.IsValid())
    {
        CachedSaveManager->MarkDirty();
    }

    UE_LOG(LogTemp, Verbose,
        TEXT("VDungeonManager: Chest '%s' opened in dungeon '%s'."),
        *ChestID.ToString(), *DungeonID.ToString());
}

void UVDungeonManager::NotifyPuzzleSolved(FName DungeonID, FName PuzzleID)
{
    if (DungeonID.IsNone() || PuzzleID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: NotifyPuzzleSolved called with empty DungeonID ('%s') "
                 "or PuzzleID ('%s'). Ignored."),
            *DungeonID.ToString(), *PuzzleID.ToString());
        return;
    }

    FVDungeonRunState& State = GetOrCreateRunState(DungeonID);

    if (State.PuzzlesSolved.Contains(PuzzleID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VDungeonManager: Puzzle '%s' in dungeon '%s' already solved. No-op."),
            *PuzzleID.ToString(), *DungeonID.ToString());
        return;
    }

    State.PuzzlesSolved.Add(PuzzleID);

    if (CachedSaveManager.IsValid())
    {
        CachedSaveManager->MarkDirty();
    }

    UE_LOG(LogTemp, Verbose,
        TEXT("VDungeonManager: Puzzle '%s' solved in dungeon '%s'."),
        *PuzzleID.ToString(), *DungeonID.ToString());
}

void UVDungeonManager::NotifyBossDefeated(FName DungeonID)
{
    if (DungeonID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: NotifyBossDefeated called with empty DungeonID. Ignored."));
        return;
    }

    FVDungeonRunState& State = GetOrCreateRunState(DungeonID);

    // Guard  -  boss defeat should only fire once per dungeon per playthrough.
    if (State.bBossDefeated)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VDungeonManager: Boss in dungeon '%s' already marked as defeated. No-op."),
            *DungeonID.ToString());
        return;
    }

    State.bBossDefeated = true;

    // Set the authoritative quest flag so all future story checks can use it.
    // Format: "DungeonBossDefeated_VethkarrUnderice" etc.
    if (CachedQuestManager.IsValid())
    {
        const FName BossFlag = FName(*(FString("DungeonBossDefeated_") + DungeonID.ToString()));
        CachedQuestManager->SetFlag(BossFlag, 1);

        // If this dungeon requires a Nullrift puzzle and the boss is now down,
        // set the Null Anchor exposed flag so future story systems know the
        // anchor is accessible. GDD § 14  -  boss defeat = Null Anchor exposed.
        const UVDungeonData* DungeonData = FindDungeonData(DungeonID);
        if (DungeonData && DungeonData->bNullriftPuzzleRequired)
        {
            const FName AnchorFlag = FName(*(FString("NullAnchorExposed_") + DungeonID.ToString()));
            CachedQuestManager->SetFlag(AnchorFlag, 1);

            UE_LOG(LogTemp, Log,
                TEXT("VDungeonManager: Set NullAnchorExposed_%s flag (dungeon has Nullrift puzzle)."),
                *DungeonID.ToString());
        }
    }

    // Boss defeat always triggers an auto-save (GDD § 11.1: "Post-boss fights" are
    // auto-save triggers). This is the most significant checkpoint in the dungeon.
    if (CachedSaveManager.IsValid())
    {
        CachedSaveManager->NotifyBossDefeated();
    }

    // Notify Blueprint to play the post-boss story beat (GDD § 9.2: every boss
    // must have a 30+ second post-fight story beat).
    OnDungeonBossDefeated.Broadcast(DungeonID);

    UE_LOG(LogTemp, Log,
        TEXT("VDungeonManager: Boss defeated in dungeon '%s'. Auto-save triggered. "
             "Total bosses defeated this session: %d."),
        *DungeonID.ToString(), GetDefeatedBossCount());
}


// =============================================================================
// QUERY API
// =============================================================================

bool UVDungeonManager::IsCheckpointActivated(FName DungeonID, FName BeaconID) const
{
    // FindRunState returns nullptr if this dungeon has never been entered  - 
    // in that case, no checkpoint could have been activated.
    const FVDungeonRunState* State = FindRunState(DungeonID);
    return State ? State->ActivatedCheckpoints.Contains(BeaconID) : false;
}

bool UVDungeonManager::IsEnemyGroupCleared(FName DungeonID, FName EncounterID) const
{
    const FVDungeonRunState* State = FindRunState(DungeonID);
    return State ? State->ClearedEnemyGroups.Contains(EncounterID) : false;
}

bool UVDungeonManager::IsChestOpened(FName DungeonID, FName ChestID) const
{
    const FVDungeonRunState* State = FindRunState(DungeonID);
    return State ? State->OpenedChests.Contains(ChestID) : false;
}

bool UVDungeonManager::IsPuzzleSolved(FName DungeonID, FName PuzzleID) const
{
    const FVDungeonRunState* State = FindRunState(DungeonID);
    return State ? State->PuzzlesSolved.Contains(PuzzleID) : false;
}

bool UVDungeonManager::IsBossDefeated(FName DungeonID) const
{
    const FVDungeonRunState* State = FindRunState(DungeonID);
    return State ? State->bBossDefeated : false;
}

FName UVDungeonManager::GetLastActivatedCheckpoint(FName DungeonID) const
{
    const FVDungeonRunState* State = FindRunState(DungeonID);
    if (!State || State->ActivatedCheckpoints.IsEmpty())
    {
        return NAME_None;
    }
    // The list is ordered (checkpoints added in sequence), so the last element
    // is always the most recently activated checkpoint.
    return State->ActivatedCheckpoints.Last();
}

FVDungeonRunState UVDungeonManager::GetDungeonRunState(FName DungeonID) const
{
    const FVDungeonRunState* State = FindRunState(DungeonID);
    // Return a copy. If no state exists yet, return an empty default-constructed state.
    return State ? *State : FVDungeonRunState();
}

bool UVDungeonManager::HasEnteredDungeon(FName DungeonID) const
{
    return DungeonRunStates.Contains(DungeonID);
}

int32 UVDungeonManager::GetDefeatedBossCount() const
{
    int32 Count = 0;
    for (const TPair<FName, FVDungeonRunState>& Pair : DungeonRunStates)
    {
        if (Pair.Value.bBossDefeated)
        {
            ++Count;
        }
    }
    return Count;
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVDungeonManager::SaveToSaveGame(UVValdruunSaveGame* SaveGame) const
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: SaveToSaveGame called with null SaveGame. No-op."));
        return;
    }

    // Clear any previously written dungeon progress so we start fresh.
    SaveGame->DungeonData.DungeonProgress.Reset();
    SaveGame->DungeonData.DungeonProgress.Reserve(DungeonRunStates.Num());

    for (const TPair<FName, FVDungeonRunState>& Pair : DungeonRunStates)
    {
        FVDungeonProgressEntry Entry;
        Entry.DungeonID          = Pair.Key;
        Entry.ActivatedCheckpoints = Pair.Value.ActivatedCheckpoints;
        Entry.ClearedEnemyGroups   = Pair.Value.ClearedEnemyGroups;
        Entry.OpenedChests         = Pair.Value.OpenedChests;
        Entry.PuzzlesSolved        = Pair.Value.PuzzlesSolved;
        Entry.bBossDefeated        = Pair.Value.bBossDefeated;

        SaveGame->DungeonData.DungeonProgress.Add(MoveTemp(Entry));
    }

    UE_LOG(LogTemp, Log,
        TEXT("VDungeonManager: Saved progress for %d dungeon(s) to SaveGame."),
        SaveGame->DungeonData.DungeonProgress.Num());
}

void UVDungeonManager::LoadFromSaveGame(const UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonManager: LoadFromSaveGame called with null SaveGame. No-op."));
        return;
    }

    // Clear all current runtime state  -  the save file is the authority.
    DungeonRunStates.Reset();

    for (const FVDungeonProgressEntry& Entry : SaveGame->DungeonData.DungeonProgress)
    {
        if (Entry.DungeonID.IsNone())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VDungeonManager: LoadFromSaveGame  -  skipping entry with empty DungeonID."));
            continue;
        }

        // Build the runtime state from the serialized entry.
        FVDungeonRunState State;
        State.ActivatedCheckpoints = Entry.ActivatedCheckpoints;
        State.ClearedEnemyGroups   = Entry.ClearedEnemyGroups;
        State.OpenedChests         = Entry.OpenedChests;
        State.PuzzlesSolved        = Entry.PuzzlesSolved;
        State.bBossDefeated        = Entry.bBossDefeated;

        DungeonRunStates.Add(Entry.DungeonID, MoveTemp(State));
    }

    UE_LOG(LogTemp, Log,
        TEXT("VDungeonManager: Loaded progress for %d dungeon(s) from SaveGame."),
        DungeonRunStates.Num());
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

FVDungeonRunState& UVDungeonManager::GetOrCreateRunState(FName DungeonID)
{
    // FindOrAdd inserts an empty FVDungeonRunState if DungeonID is not present,
    // then returns a reference to (the new or existing) value. This means the
    // first call for any dungeon automatically creates its tracking record.
    return DungeonRunStates.FindOrAdd(DungeonID);
}

const FVDungeonRunState* UVDungeonManager::FindRunState(FName DungeonID) const
{
    // Returns a pointer to the existing state, or nullptr if not found.
    // Callers check the pointer before dereferencing.
    return DungeonRunStates.Find(DungeonID);
}

UVDungeonData* UVDungeonManager::FindDungeonData(FName DungeonID) const
{
    // To find the VDungeonData asset, we go through VZoneManager's registry.
    // Each dungeon zone has a UVZoneData asset; Patch K added a DungeonData
    // reference field to UVZoneData that the level designer populates in the editor.
    // This avoids VDungeonManager needing its own AllDungeonDataAssets array  - 
    // VZoneManager is already the registry for all zone data.
    const UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return nullptr;
    }

    const UVZoneManager* ZoneMgr = GI->GetSubsystem<UVZoneManager>();
    if (!ZoneMgr)
    {
        return nullptr;
    }

    // Look up the zone data by DungeonID  -  dungeons use their DungeonID as their ZoneID.
    const UVZoneData* ZoneData = ZoneMgr->GetZoneDataByID(DungeonID);
    if (!ZoneData)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VDungeonManager: FindDungeonData  -  no zone data found for DungeonID '%s'. "
                 "NullAnchorExposed flag will not be set."),
            *DungeonID.ToString());
        return nullptr;
    }

    // UVZoneData::DungeonData is the UVDungeonData asset reference (Patch K / Phase 37).
    // Returns null if the designer left it unassigned, which is fine  -  we log Verbose only.
    if (!ZoneData->DungeonData)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VDungeonManager: FindDungeonData  -  VZoneData for '%s' has no DungeonData assigned. "
                 "Set DA_Dungeon_* on the zone asset in the editor."),
            *DungeonID.ToString());
    }

    return ZoneData->DungeonData;
}
