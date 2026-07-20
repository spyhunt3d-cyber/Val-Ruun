#include "VSaveManager.h"
#include "VValdruunSaveGame.h"
#include "VGameConstants.h"
#include "VDecisionFlag.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"

// All subsystem headers  -  VSaveManager is the integration point for every system.
#include "Quests/VQuestManager.h"
#include "Quests/VPersonalQuestTracker.h"
#include "Quests/VRumorBoard.h"
#include "Quests/VCityStanding.h"
#include "Quests/VUnveiledRankManager.h"
#include "Companions/VApprovalSystem.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VCampfireSystem.h"
#include "Companions/VCompanionRelationshipManager.h"
#include "Companions/VCompanionObservationSystem.h"
#include "Quests/VGuildPost.h"
#include "Items/VCraftingSystem.h"
#include "World/VLeyLineSubsystem.h"
#include "World/VWaystoneSubsystem.h"
#include "World/VTimeSubsystem.h"
#include "World/VDifficultySubsystem.h"
#include "World/VZoneManager.h"
#include "World/VPostBossWorldState.h"
#include "World/VVeilboundDetectionSystem.h"
#include "World/VWeatherSystem.h"
#include "World/VDungeonManager.h"
#include "World/VMapRevealManager.h"
#include "World/VNullAnchorManager.h"
#include "Pets/VPetFollowerSubsystem.h"
#include "Codex/VMemoryStoneManager.h"
#include "Codex/VBestiaryManager.h"
#include "Codex/VCodexManager.h"
#include "Economy/VShopBuybackSystem.h"
#include "Items/VEquipmentEnhancementSystem.h"
#include "Items/VEnchantmentSystem.h"   // Phase 101 — Enchantment Slot System
#include "Progression/VNewGamePlusManager.h"
#include "UI/VTutorialManager.h"

// Actor lookups for protagonist save/restore (TActorIterator requires EngineUtils.h)
#include "Characters/VProtagonist.h"
#include "Characters/VCompanion.h"          // Phase 95: companion stats save/restore
#include "Characters/VHotbarComponent.h"    // Phase 95: hotbar save/restore
#include "Items/VInventoryComponent.h"      // Phase 95: inventory save/restore
#include "Achievements/VAchievementManager.h" // Phase 95: achievement IDs save/restore
#include "EngineUtils.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVSaveManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    bIsDirty          = false;
    bTrackingPlaytime = false;
    PlaytimeSeconds   = 0.0f;
    CurrentChapter    = 0;
    CurrentChapterName = TEXT("Prologue  -  The Hearthpost");

    // Start the 15-minute auto-save timer.
    // The timer calls OnAutoSaveTimerFired() repeatedly while the game runs.
    // It only writes if bIsDirty is true  -  so it won't spam saves during
    // title screen or between chapter transitions.
    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (World)
    {
        World->GetTimerManager().SetTimer(
            AutoSaveTimerHandle,
            this,
            &UVSaveManager::OnAutoSaveTimerFired,
            ValdruunConstants::AutoSaveIntervalSeconds,
            true);   // bLoop = true  -  fires every 15 minutes indefinitely.

        UE_LOG(LogTemp, Log,
            TEXT("UVSaveManager: Initialized. Auto-save timer set for every %.0f seconds "
                 "(%.1f minutes)."),
            ValdruunConstants::AutoSaveIntervalSeconds,
            ValdruunConstants::AutoSaveIntervalSeconds / 60.0f);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveManager: Could not get World in Initialize. "
                 "Auto-save timer NOT started. Call MarkDirty() to track changes manually."));
    }
}

void UVSaveManager::Deinitialize()
{
    // Clear the timers before the subsystem is destroyed.
    // Failing to do this can cause crashes if the timer fires after teardown.
    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (World)
    {
        World->GetTimerManager().ClearTimer(AutoSaveTimerHandle);
        World->GetTimerManager().ClearTimer(PlaytimeTimerHandle);
    }

    Super::Deinitialize();
}


// =============================================================================
// MANUAL SAVE
// =============================================================================

bool UVSaveManager::SaveToSlot(int32 SlotIndex)
{
    // Only manual slots 0, 1, 2 are valid here. Slot 3 = auto-save, use AutoSave().
    if (SlotIndex < 0 || SlotIndex > 2)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::SaveToSlot  -  SlotIndex %d is out of range [0, 2]. "
                 "Use AutoSave() for the auto slot."),
            SlotIndex);
        return false;
    }

    UVValdruunSaveGame* SaveData = CollectSaveData();
    if (!SaveData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::SaveToSlot  -  CollectSaveData() returned null. "
                 "Cannot save to slot %d."),
            SlotIndex);
        return false;
    }

    const FString SlotName = GetSlotName(SlotIndex);
    const bool bSuccess = UGameplayStatics::SaveGameToSlot(
        SaveData, SlotName, VSaveSlots::UserIndex);

    if (bSuccess)
    {
        // Clear dirty flag  -  the game state is now persisted.
        bIsDirty = false;

        UE_LOG(LogTemp, Log,
            TEXT("UVSaveManager: Manual save written to slot %d ('%s'). "
                 "Playtime: %.0fs, Chapter: %d."),
            SlotIndex, *SlotName, PlaytimeSeconds, CurrentChapter);

        OnSaveCompleted.Broadcast(SlotIndex);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager: SaveGameToSlot FAILED for slot %d ('%s'). "
                 "Disk full or permissions issue?"),
            SlotIndex, *SlotName);
    }

    return bSuccess;
}

void UVSaveManager::DeleteSlot(int32 SlotIndex)
{
    if (SlotIndex < 0 || SlotIndex > 2)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::DeleteSlot  -  SlotIndex %d is out of range [0, 2]. "
                 "Cannot delete auto-save slot this way."),
            SlotIndex);
        return;
    }

    const FString SlotName = GetSlotName(SlotIndex);

    if (!UGameplayStatics::DoesSaveGameExist(SlotName, VSaveSlots::UserIndex))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVSaveManager::DeleteSlot  -  Slot %d ('%s') is already empty."),
            SlotIndex, *SlotName);
        return;
    }

    UGameplayStatics::DeleteGameInSlot(SlotName, VSaveSlots::UserIndex);

    UE_LOG(LogTemp, Log,
        TEXT("UVSaveManager: Deleted save slot %d ('%s')."),
        SlotIndex, *SlotName);
}

bool UVSaveManager::DoesSaveExist(int32 SlotIndex) const
{
    return UGameplayStatics::DoesSaveGameExist(
        GetSlotName(SlotIndex), VSaveSlots::UserIndex);
}

UVValdruunSaveGame* UVSaveManager::GetSlotSaveData(int32 SlotIndex) const
{
    const FString SlotName = GetSlotName(SlotIndex);

    if (!UGameplayStatics::DoesSaveGameExist(SlotName, VSaveSlots::UserIndex))
    {
        return nullptr;
    }

    // Load the raw save object. The slot-select UI only reads the meta fields
    // (chapter, playtime, difficulty)  -  it does not call RestoreFromSaveData().
    return Cast<UVValdruunSaveGame>(
        UGameplayStatics::LoadGameFromSlot(SlotName, VSaveSlots::UserIndex));
}


// =============================================================================
// LOAD
// =============================================================================

bool UVSaveManager::LoadFromSlot(int32 SlotIndex)
{
    const FString SlotName = GetSlotName(SlotIndex);

    if (!UGameplayStatics::DoesSaveGameExist(SlotName, VSaveSlots::UserIndex))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveManager::LoadFromSlot  -  Slot %d ('%s') does not exist. "
                 "Nothing loaded."),
            SlotIndex, *SlotName);
        return false;
    }

    UVValdruunSaveGame* SaveGame = Cast<UVValdruunSaveGame>(
        UGameplayStatics::LoadGameFromSlot(SlotName, VSaveSlots::UserIndex));

    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::LoadFromSlot  -  LoadGameFromSlot returned null or wrong type "
                 "for slot %d ('%s'). Save may be corrupt."),
            SlotIndex, *SlotName);
        return false;
    }

    // Restore all subsystem state from the save data.
    DistributeLoadedData(SaveGame);

    // Sync our local chapter and name with what was saved.
    CurrentChapter     = SaveGame->CurrentChapter;
    CurrentChapterName = SaveGame->ChapterDisplayName;
    PlaytimeSeconds    = SaveGame->PlaytimeSeconds;

    // A freshly loaded game is not dirty.
    bIsDirty = false;

    UE_LOG(LogTemp, Log,
        TEXT("UVSaveManager: Loaded slot %d ('%s'). Chapter: %d, Playtime: %.0fs."),
        SlotIndex, *SlotName, CurrentChapter, PlaytimeSeconds);

    OnGameLoaded.Broadcast(SlotIndex);
    return true;
}


// =============================================================================
// AUTO-SAVE TRIGGERS
// =============================================================================

void UVSaveManager::NotifyChapterTransition(int32 NewChapter, const FString& NewChapterName)
{
    CurrentChapter     = NewChapter;
    CurrentChapterName = NewChapterName;

    UE_LOG(LogTemp, Log,
        TEXT("UVSaveManager: Chapter transition to %d ('%s'). Triggering auto-save."),
        NewChapter, *NewChapterName);

    // Chapter transitions always trigger an auto-save  -  no dirty check.
    AutoSave();
}

void UVSaveManager::NotifyBossDefeated()
{
    UE_LOG(LogTemp, Log,
        TEXT("UVSaveManager: Boss defeated. Triggering auto-save."));

    AutoSave();
}

void UVSaveManager::NotifyFirstCityVisit(FName CityID)
{
    UE_LOG(LogTemp, Log,
        TEXT("UVSaveManager: First visit to city '%s'. Triggering auto-save."),
        *CityID.ToString());

    AutoSave();
}

void UVSaveManager::MarkDirty()
{
    bIsDirty = true;
}

bool UVSaveManager::IsDirty() const
{
    return bIsDirty;
}


// =============================================================================
// PLAYTIME TRACKING
// =============================================================================

void UVSaveManager::StartPlaytimeTracking()
{
    if (bTrackingPlaytime)
    {
        // Already tracking  -  no-op.
        return;
    }

    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (!World)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveManager::StartPlaytimeTracking  -  No World. Cannot start timer."));
        return;
    }

    bTrackingPlaytime = true;

    // Tick once per second to accumulate playtime.
    // CreateUObject binds through the GC — the timer is automatically cleaned up
    // if the subsystem is destroyed, and the delegate doesn't capture a raw 'this'.
    World->GetTimerManager().SetTimer(
        PlaytimeTimerHandle,
        FTimerDelegate::CreateUObject(this, &UVSaveManager::TickPlaytime),
        1.0f,
        true);   // bLoop = true
}

void UVSaveManager::PausePlaytimeTracking()
{
    if (!bTrackingPlaytime)
    {
        return;
    }

    bTrackingPlaytime = false;

    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (World)
    {
        World->GetTimerManager().ClearTimer(PlaytimeTimerHandle);
    }
}

float UVSaveManager::GetPlaytimeSeconds() const
{
    return PlaytimeSeconds;
}

void UVSaveManager::TickPlaytime()
{
    // Called once per second by the playtime timer — GC-safe because it is bound
    // via CreateUObject rather than a lambda capturing a raw 'this' pointer.
    PlaytimeSeconds += 1.0f;
}

void UVSaveManager::UpdateSoundTestData(const FVSoundTestSaveData& Data)
{
    CachedSoundTestData = Data;
}

void UVSaveManager::UpdatePostGameStats(const FVPostGameStatsData& Data)
{
    CachedPostGameStats = Data;
}

FVSoundTestSaveData UVSaveManager::GetSoundTestData() const
{
    return CachedSoundTestData;
}

FVPostGameStatsData UVSaveManager::GetPostGameStats() const
{
    return CachedPostGameStats;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVSaveManager::AutoSave()
{
    UVValdruunSaveGame* SaveData = CollectSaveData();
    if (!SaveData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::AutoSave  -  CollectSaveData() returned null. "
                 "Auto-save aborted."));
        return;
    }

    const bool bSuccess = UGameplayStatics::SaveGameToSlot(
        SaveData, VSaveSlots::AutoSave, VSaveSlots::UserIndex);

    if (bSuccess)
    {
        bIsDirty = false;

        UE_LOG(LogTemp, Log,
            TEXT("UVSaveManager: Auto-save written to '%s'. Playtime: %.0fs."),
            *VSaveSlots::AutoSave, PlaytimeSeconds);

        OnAutoSaveCompleted.Broadcast();
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager: Auto-save FAILED. Disk full or permissions issue?"));
    }
}

FString UVSaveManager::GetSlotName(int32 SlotIndex) const
{
    switch (SlotIndex)
    {
    case 0:  return VSaveSlots::Manual0;
    case 1:  return VSaveSlots::Manual1;
    case 2:  return VSaveSlots::Manual2;
    case 3:  return VSaveSlots::AutoSave;
    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::GetSlotName  -  Invalid SlotIndex %d. "
                 "Returning Manual0 as fallback."),
            SlotIndex);
        return VSaveSlots::Manual0;
    }
}

UVValdruunSaveGame* UVSaveManager::CollectSaveData() const
{
    // Create a fresh save object  -  UE5 owns the memory via its GC system.
    UVValdruunSaveGame* SaveGame = Cast<UVValdruunSaveGame>(
        UGameplayStatics::CreateSaveGameObject(UVValdruunSaveGame::StaticClass()));

    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::CollectSaveData  -  CreateSaveGameObject failed."));
        return nullptr;
    }

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::CollectSaveData  -  GameInstance is null."));
        return nullptr;
    }

    // ── Metadata ──────────────────────────────────────────────────────────────
    SaveGame->CurrentChapter     = CurrentChapter;
    SaveGame->ChapterDisplayName = CurrentChapterName;
    SaveGame->PlaytimeSeconds    = PlaytimeSeconds;

    // ── Difficulty ────────────────────────────────────────────────────────────
    UVDifficultySubsystem* DifficultySystem = GI->GetSubsystem<UVDifficultySubsystem>();
    if (DifficultySystem)
    {
        SaveGame->Difficulty = DifficultySystem->GetCurrentDifficulty();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveManager::CollectSaveData  -  VDifficultySubsystem not found. "
                 "Saving default difficulty."));
    }

    // ── Quest Manager ─────────────────────────────────────────────────────────
    UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>();
    if (QuestMgr)
    {
        // Completed quests.
        SaveGame->CompletedQuestIDs = QuestMgr->GetAllCompletedQuestIDs();

        // Active quests  -  save QuestID + completed objectives.
        for (const FVQuestInstance& Instance : QuestMgr->GetAllActiveQuests())
        {
            if (Instance.IsValid())
            {
                FVActiveQuestSaveData ActiveEntry;
                ActiveEntry.QuestID               = Instance.QuestData->QuestID;
                ActiveEntry.CompletedObjectiveIDs = Instance.CompletedObjectiveIDs;
                SaveGame->ActiveQuestData.Add(ActiveEntry);
            }
        }

        // Decision flags  -  the most critical data.
        SaveGame->DecisionFlags = QuestMgr->GetAllDecisionFlags();

        // First city visits.
        SaveGame->FirstCityVisitIDs = QuestMgr->GetAllFirstCityVisitIDs();

        // True Ending eligibility  -  also stored as a quick-read meta bool.
        SaveGame->bTrueEndingEligible = QuestMgr->IsTrueEndingEligible();
        SaveGame->bKaelsEmberObtained =
            (QuestMgr->GetFlag(VDecisionFlags::KaelsEmber_Obtained) == 1);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::CollectSaveData  -  VQuestManager not found. "
                 "Quest data NOT saved."));
    }

    // ── Personal Quest Tracker ────────────────────────────────────────────────
    // Each companion has a multi-stage personal quest. We save both the active
    // stage per companion and the list of companions whose quests are fully done.
    UVPersonalQuestTracker* PQT = GI->GetSubsystem<UVPersonalQuestTracker>();
    if (PQT)
    {
        SaveGame->PersonalQuestActiveStages.Reset();
        for (const FName& CompID : PQT->GetActivePersonalQuestCompanionIDs())
        {
            SaveGame->PersonalQuestActiveStages.Add(CompID, PQT->GetCurrentStage(CompID).StageID);
        }
        SaveGame->PersonalQuestCompleted = PQT->GetCompletedPersonalQuestCompanionIDs();
    }

    // ── Rumor Board ───────────────────────────────────────────────────────────
    // Rumor read-history drives hidden quest chain unlock (3 same-topic reads).
    // Saving this prevents players from repeatedly triggering hidden quests.
    UVRumorBoard* RumorBoard = GI->GetSubsystem<UVRumorBoard>();
    if (RumorBoard)
    {
        SaveGame->ReadRumorIDs = RumorBoard->GetAllReadRumorIDs();
    }

    // ── City Standing ─────────────────────────────────────────────────────────
    UVCityStanding* CityStanding = GI->GetSubsystem<UVCityStanding>();
    if (CityStanding)
    {
        SaveGame->CityStandingValues = CityStanding->GetAllStandings();
    }

    // ── Approval System ───────────────────────────────────────────────────────
    UVApprovalSystem* ApprovalSystem = GI->GetSubsystem<UVApprovalSystem>();
    if (ApprovalSystem)
    {
        SaveGame->ApprovalValues = ApprovalSystem->GetAllApprovalValues();
    }

    // ── Companion Manager ─────────────────────────────────────────────────────
    UVCompanionManager* CompanionMgr = GI->GetSubsystem<UVCompanionManager>();
    if (CompanionMgr)
    {
        SaveGame->RecruitedCompanionIDs = CompanionMgr->GetAllRecruitedCompanions();
        SaveGame->ActivePartyIDs        = CompanionMgr->GetActiveParty();
    }

    // ── Campfire System ───────────────────────────────────────────────────────
    UVCampfireSystem* CampfireSystem = GI->GetSubsystem<UVCampfireSystem>();
    if (CampfireSystem)
    {
        SaveGame->PlayedCampfireSceneIDs = CampfireSystem->GetAllPlayedSceneIDs();
    }

    // ── Pet Follower Subsystem (Phase 15) ─────────────────────────────────────
    UVPetFollowerSubsystem* PetSub = GI->GetSubsystem<UVPetFollowerSubsystem>();
    if (PetSub)
    {
        PetSub->GetSaveData(SaveGame->UnlockedPetIDs, SaveGame->ActivePetIDs);
    }

    // ── Guild Post ────────────────────────────────────────────────────────────
    UVGuildPost* GuildPost = GI->GetSubsystem<UVGuildPost>();
    if (GuildPost)
    {
        SaveGame->UnveiledRank       = GuildPost->GetUnveiledRank();
        SaveGame->ActiveCommissionIDs = GuildPost->GetActiveCommissionIDs();   // TSet → TArray
    }

    // ── Crafting System ───────────────────────────────────────────────────────
    UVCraftingSystem* CraftingSystem = GI->GetSubsystem<UVCraftingSystem>();
    if (CraftingSystem)
    {
        // Recipe IDs only  -  DataAssets are resolved on load.
        TArray<UVRecipeData*> BlacksmithingRecipes =
            CraftingSystem->GetKnownRecipes(EVCraftingDiscipline::Blacksmithing);
        TArray<UVRecipeData*> AlchemyRecipes =
            CraftingSystem->GetKnownRecipes(EVCraftingDiscipline::AlchemicalBrewing);
        TArray<UVRecipeData*> EnchantingRecipes =
            CraftingSystem->GetKnownRecipes(EVCraftingDiscipline::Enchanting);

        // Combine all three discipline recipe lists into one flat ID array.
        for (const UVRecipeData* Recipe : BlacksmithingRecipes)
        {
            if (Recipe) { SaveGame->CraftingData.KnownRecipeIDs.Add(Recipe->RecipeID); }
        }
        for (const UVRecipeData* Recipe : AlchemyRecipes)
        {
            if (Recipe) { SaveGame->CraftingData.KnownRecipeIDs.Add(Recipe->RecipeID); }
        }
        for (const UVRecipeData* Recipe : EnchantingRecipes)
        {
            if (Recipe) { SaveGame->CraftingData.KnownRecipeIDs.Add(Recipe->RecipeID); }
        }

        SaveGame->CraftingData.BlacksmithingLevel =
            CraftingSystem->GetDisciplineLevel(EVCraftingDiscipline::Blacksmithing);
        SaveGame->CraftingData.AlchemyLevel =
            CraftingSystem->GetDisciplineLevel(EVCraftingDiscipline::AlchemicalBrewing);
        SaveGame->CraftingData.EnchantingLevel =
            CraftingSystem->GetDisciplineLevel(EVCraftingDiscipline::Enchanting);
    }

    // ── Ley Line Subsystem ────────────────────────────────────────────────────
    UVLeyLineSubsystem* LeyLine = GI->GetSubsystem<UVLeyLineSubsystem>();
    if (LeyLine)
    {
        SaveGame->WorldData.ZoneNullriftLevels = LeyLine->GetAllZoneLevels();
    }

    // ── Waystone Subsystem ────────────────────────────────────────────────────
    UVWaystoneSubsystem* Waystones = GI->GetSubsystem<UVWaystoneSubsystem>();
    if (Waystones)
    {
        SaveGame->WorldData.UnlockedBeaconIDs       = Waystones->GetAllUnlockedBeacons();
        SaveGame->WorldData.CurrentWaystoneCharges  = Waystones->GetCurrentCharges();
        SaveGame->WorldData.MaxWaystoneCharges       = Waystones->GetMaxCharges();
    }

    // ── Time Subsystem ────────────────────────────────────────────────────────
    UVTimeSubsystem* TimeSystem = GI->GetSubsystem<UVTimeSubsystem>();
    if (TimeSystem)
    {
        SaveGame->WorldData.TimeOfDay  = TimeSystem->GetTimeOfDay();
        SaveGame->WorldData.DayNumber  = TimeSystem->GetDayNumber();
    }

    // ── Zone Manager (Phase 91) ───────────────────────────────────────────────
    // Saves visited zone history and the zone the player was in at save time.
    UVZoneManager* ZoneMgr = GI->GetSubsystem<UVZoneManager>();
    if (ZoneMgr)
    {
        SaveGame->WorldData.VisitedZoneIDs = ZoneMgr->GetVisitedZonesForSave();
        SaveGame->WorldData.CurrentZoneID  = ZoneMgr->GetCurrentZoneID();
    }

    // ── Post-Boss World State (Phase 91) ──────────────────────────────────────
    // Saves which bosses have been defeated and the zone-to-boss mapping that
    // drives world-state changes (NPC dialogue, zone events, etc.).
    UVPostBossWorldState* PostBoss = GI->GetSubsystem<UVPostBossWorldState>();
    if (PostBoss)
    {
        PostBoss->SaveToSaveData(
            SaveGame->WorldData.DefeatedBossIDs,
            SaveGame->WorldData.ZoneBossMap);
    }

    // ── Veilbound Detection System (Phase 91) ─────────────────────────────────
    // Saves which Veilbound NPCs the player has exposed this playthrough.
    // The NoxvaelDossier_Delivered flag is already captured above in DecisionFlags.
    UVVeilboundDetectionSystem* VeilboundSys = GI->GetSubsystem<UVVeilboundDetectionSystem>();
    if (VeilboundSys)
    {
        SaveGame->WorldData.ExposedVeilboundIDs = VeilboundSys->GetExposedNPCIDs();
    }

    // ── Weather System (Phase 91) ─────────────────────────────────────────────
    // Saves per-zone weather as uint8 casts of EVWeatherType.
    // TMap<FName, EVWeatherType> cannot be serialized by USaveGame directly;
    // casting to uint8 keeps the map serializable. VWeatherSystem casts back on restore.
    UVWeatherSystem* WeatherSystem = GI->GetSubsystem<UVWeatherSystem>();
    if (WeatherSystem)
    {
        const TMap<FName, EVWeatherType> LiveWeather = WeatherSystem->GetAllZoneWeather();
        for (const TPair<FName, EVWeatherType>& Pair : LiveWeather)
        {
            SaveGame->WorldData.ZoneWeather.Add(Pair.Key, static_cast<uint8>(Pair.Value));
        }
    }

    // ── Memory Stone Manager (Phase 91) ───────────────────────────────────────
    UVMemoryStoneManager* StoneMgr = GI->GetSubsystem<UVMemoryStoneManager>();
    if (StoneMgr)
    {
        StoneMgr->SaveToSaveGame(SaveGame);
    }

    // ── Dungeon Manager (Phase 91) ────────────────────────────────────────────
    UVDungeonManager* DungeonMgr = GI->GetSubsystem<UVDungeonManager>();
    if (DungeonMgr)
    {
        DungeonMgr->SaveToSaveGame(SaveGame);
    }

    // ── Map Reveal Manager (Phase 91) ─────────────────────────────────────────
    UVMapRevealManager* MapReveal = GI->GetSubsystem<UVMapRevealManager>();
    if (MapReveal)
    {
        MapReveal->GetRevealDataForSave(
            SaveGame->MapRevealData.RegionRevealStates,
            SaveGame->MapRevealData.PurchasedRegions);
    }

    // ── Null Anchor Manager (Phase 91) ────────────────────────────────────────
    UVNullAnchorManager* AnchorMgr = GI->GetSubsystem<UVNullAnchorManager>();
    if (AnchorMgr)
    {
        AnchorMgr->SaveToSaveGame(SaveGame);
    }

    // ── Bestiary Manager (Phase 91) ───────────────────────────────────────────
    UVBestiaryManager* BestiaryMgr = GI->GetSubsystem<UVBestiaryManager>();
    if (BestiaryMgr)
    {
        BestiaryMgr->SaveToSaveGame(SaveGame);
    }

    // ── Codex Manager (Phase 91) ──────────────────────────────────────────────
    UVCodexManager* CodexMgr = GI->GetSubsystem<UVCodexManager>();
    if (CodexMgr)
    {
        CodexMgr->SaveToSaveGame(SaveGame);
    }

    // ── New Game Plus Manager (Phase 91) ──────────────────────────────────────
    UVNewGamePlusManager* NGPlusMgr = GI->GetSubsystem<UVNewGamePlusManager>();
    if (NGPlusMgr)
    {
        NGPlusMgr->SaveToSaveGame(SaveGame);
    }

    // ── Tutorial Manager (Phase 91) ───────────────────────────────────────────
    UVTutorialManager* TutorialMgr = GI->GetSubsystem<UVTutorialManager>();
    if (TutorialMgr)
    {
        TutorialMgr->SaveToSaveGame(SaveGame);
    }

    // ── Unveiled Rank Manager (Phase 91) ──────────────────────────────────────
    // Saves cumulative marks and per-tier quest counts for rank-advancement math.
    // The UnveiledRank int itself is already saved from VGuildPost above.
    UVUnveiledRankManager* RankMgr = GI->GetSubsystem<UVUnveiledRankManager>();
    if (RankMgr)
    {
        SaveGame->CumulativeUnveiledMarks = RankMgr->GetCumulativeMarksForSave();
        SaveGame->QuestCountsPerTier      = RankMgr->GetQuestCountsForSave();
    }

    // ── Companion Relationship Manager (Phase 91) ─────────────────────────────
    // Saves directional companion relationship values and one-shot event flags.
    // Stored on FVProtagonistSaveData because relationships are per-playthrough.
    UVCompanionRelationshipManager* RelMgr =
        GI->GetSubsystem<UVCompanionRelationshipManager>();
    if (RelMgr)
    {
        RelMgr->SaveToSaveData(
            SaveGame->ProtagonistData.CompanionRelationshipValues,
            SaveGame->ProtagonistData.CompanionRelationshipEventFlags);
    }

    // ── Companion Observation System (Phase 91) ───────────────────────────────
    // Saves which zones the party has visited for the first time, gating
    // ZoneFirstVisit observation lines from companions.
    UVCompanionObservationSystem* ObsSys =
        GI->GetSubsystem<UVCompanionObservationSystem>();
    if (ObsSys)
    {
        ObsSys->SaveFirstVisitedZones(SaveGame->ProtagonistData.FirstTimeZonesVisited);
    }

    // ── Shop Buyback System (Phase 91) ────────────────────────────────────────
    // SaveToSaveData writes a TMap<FName, TArray<FVBuybackEntry>>.
    // We serialize that map to a TArray<uint8> via FMemoryWriter so
    // FVProtagonistSaveData stays circular-include-free (no VShopBuybackSystem.h).
    UVShopBuybackSystem* BuybackSys = GI->GetSubsystem<UVShopBuybackSystem>();
    if (BuybackSys)
    {
        TMap<FName, TArray<FVBuybackEntry>> BuybackMap;
        BuybackSys->SaveToSaveData(BuybackMap);
        SaveGame->ProtagonistData.BuybackDataBlob.Reset();
        FMemoryWriter MemWriter(SaveGame->ProtagonistData.BuybackDataBlob, /*bIsPersistent=*/true);
        MemWriter << BuybackMap;
    }

    // ── Equipment Enhancement System (Phase 91) ───────────────────────────────
    // Saves per-DataAsset enhancement levels (1–5) for weapons and armor.
    UVEquipmentEnhancementSystem* EnhSys =
        GI->GetSubsystem<UVEquipmentEnhancementSystem>();
    if (EnhSys)
    {
        EnhSys->SaveToSaveData(SaveGame->ProtagonistData.EquipmentEnhancementLevels);
    }

    // ── Enchantment System (Phase 101) ────────────────────────────────────────
    // Saves applied enchantment IDs per item key (weapon FName or armor ItemID).
    UVEnchantmentSystem* EncSys = GI->GetSubsystem<UVEnchantmentSystem>();
    if (EncSys)
    {
        EncSys->SaveToSaveData(SaveGame->EnchantmentData.EnchantedItems);
    }

    // ── Protagonist actor data ────────────────────────────────────────────────
    // Collect Level, XP, and shadow state from the live protagonist actor.
    // TActorIterator finds the actor in the current world. There is always exactly
    // one AVProtagonist; break after the first match to avoid unnecessary iteration.
    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<AVProtagonist> It(World); It; ++It)
        {
            AVProtagonist* Proto = *It;

            // ── Core stats (Level, XP, shadow state) ────────────────────────
            // Level and XP live in FVCharacterStats BaseStats on AVBaseCharacter.
            SaveGame->ProtagonistData.Level     = Proto->BaseStats.Level;
            SaveGame->ProtagonistData.CurrentXP = Proto->BaseStats.CurrentXP;
            SaveGame->ProtagonistData.bIsShadow = Proto->bIsShadow;

            // ── Phase 95: Additional protagonist stats ───────────────────────
            // CurrentHP, CurrentMP, and SkillPointsAvailable were defined in the
            // struct (FVProtagonistSaveData) but never populated until now.
            SaveGame->ProtagonistData.CurrentHP           = Proto->BaseStats.CurrentHP;
            SaveGame->ProtagonistData.CurrentMP           = Proto->BaseStats.CurrentMP;
            SaveGame->ProtagonistData.SkillPointsAvailable = Proto->BaseStats.SkillPointsAvailable;

            // ── Phase 96: Character creation fields ──────────────────────────
            // CharacterName, race, class, and origin choice are set once during
            // CompleteCharacterCreation() and must survive a save/load cycle.
            // Previously only bIsShadow and stats were wired; these identity fields
            // existed in both AVProtagonist and FVProtagonistSaveData but were
            // silently dropped on every save — meaning every load reset the player
            // to "unnamed Rimvael Ruinedge with origin 0".
            SaveGame->ProtagonistData.CharacterName  = Proto->CharacterName;
            SaveGame->ProtagonistData.ChosenRace     = Proto->PrimaryRace;
            SaveGame->ProtagonistData.ChosenHalfRace = Proto->SecondaryRace;
            SaveGame->ProtagonistData.ChosenClass    = Proto->ChosenClass;
            SaveGame->ProtagonistData.OriginChoice   = Proto->OriginChoice;

            // ── Phase 95: Lv30 Mastery stat choice ──────────────────────────
            SaveGame->ProtagonistData.SelectedMasteryBonus = Proto->GetMasteryStatChoice();

            // ── Phase 95: Hotbar ─────────────────────────────────────────────
            // HotbarData field exists on ProtagonistData but was never populated.
            // VHotbarComponent has a dedicated SaveToSaveData() API.
            if (UVHotbarComponent* Hotbar = Proto->FindComponentByClass<UVHotbarComponent>())
            {
                Hotbar->SaveToSaveData(SaveGame->ProtagonistData.HotbarData);
            }

            // ── Phase 95: Inventory ──────────────────────────────────────────
            // FVInventorySaveData was defined but VSaveManager never wrote to it.
            if (UVInventoryComponent* Inv = Proto->FindComponentByClass<UVInventoryComponent>())
            {
                SaveGame->InventoryData.ItemStacks    = Inv->GetAllItems();
                SaveGame->InventoryData.Gold          = Inv->GetGold();
                SaveGame->InventoryData.UnveiledMarks = Inv->GetUnveiledMarks();
                SaveGame->InventoryData.FavorValues   = Inv->GetAllFavorValues();
            }

            break; // Only one protagonist
        }

        // ── Phase 95: Companion stats ────────────────────────────────────────
        // FVCompanionSaveData (Level/XP/HP/MP/SkillPoints) was defined but never
        // collected. Iterate spawned companion actors; use CompanionID as key.
        SaveGame->CompanionData.Reset();
        for (TActorIterator<AVCompanion> It(World); It; ++It)
        {
            AVCompanion* Comp = *It;
            if (!Comp)
            {
                continue;
            }
            FVCompanionSaveData Entry;
            Entry.CompanionID            = Comp->CompanionID;
            Entry.Level                  = Comp->BaseStats.Level;
            Entry.CurrentXP              = Comp->BaseStats.CurrentXP;
            Entry.CurrentHP              = Comp->BaseStats.CurrentHP;
            Entry.CurrentMP              = Comp->BaseStats.CurrentMP;
            Entry.SkillPointsAvailable   = Comp->BaseStats.SkillPointsAvailable;
            SaveGame->CompanionData.Add(Entry);
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveManager::CollectSaveData  -  GetWorld() null; "
                 "protagonist actor data not collected."));
    }

    // ── Phase 95: Achievement Manager ────────────────────────────────────────
    // UnlockedAchievementIDs field was defined on SaveGame but never populated.
    if (UVAchievementManager* AchMgr = GI->GetSubsystem<UVAchievementManager>())
    {
        AchMgr->SaveToSaveGame(SaveGame);
    }

    // ── Phase 85: Sound Test + Post-Game Stats (Blueprint-managed caches) ────
    // These fields are populated by Blueprint widgets/systems via UpdateSoundTestData()
    // and UpdatePostGameStats(). VSaveManager acts as the C++ cache here.
    SaveGame->ProtagonistData.SoundTestData  = CachedSoundTestData;
    SaveGame->ProtagonistData.PostGameStats  = CachedPostGameStats;

    return SaveGame;
}

void UVSaveManager::DistributeLoadedData(UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::DistributeLoadedData  -  SaveGame is null."));
        return;
    }

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSaveManager::DistributeLoadedData  -  GameInstance is null."));
        return;
    }

    // Restore each subsystem from its slice of the save data.
    // Order matters  -  VQuestManager should be first since other systems
    // may query flags on load.

    // ── Quest Manager ─────────────────────────────────────────────────────────
    UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>();
    if (QuestMgr)
    {
        QuestMgr->RestoreFromSaveData(
            SaveGame->CompletedQuestIDs,
            SaveGame->DecisionFlags,
            SaveGame->FirstCityVisitIDs);
    }

    // ── Personal Quest Tracker ────────────────────────────────────────────────
    UVPersonalQuestTracker* PQT = GI->GetSubsystem<UVPersonalQuestTracker>();
    if (PQT)
    {
        PQT->RestoreFromSaveData(SaveGame->PersonalQuestActiveStages,
                                 SaveGame->PersonalQuestCompleted);
    }

    // ── Rumor Board ───────────────────────────────────────────────────────────
    UVRumorBoard* RumorBoard = GI->GetSubsystem<UVRumorBoard>();
    if (RumorBoard)
    {
        RumorBoard->RestoreFromSaveData(SaveGame->ReadRumorIDs);
    }

    // ── City Standing ─────────────────────────────────────────────────────────
    UVCityStanding* CityStanding = GI->GetSubsystem<UVCityStanding>();
    if (CityStanding)
    {
        CityStanding->RestoreFromSaveData(SaveGame->CityStandingValues);
    }

    // ── Approval System ───────────────────────────────────────────────────────
    UVApprovalSystem* ApprovalSystem = GI->GetSubsystem<UVApprovalSystem>();
    if (ApprovalSystem)
    {
        ApprovalSystem->RestoreFromSaveData(SaveGame->ApprovalValues);
    }

    // ── Companion Manager ─────────────────────────────────────────────────────
    UVCompanionManager* CompanionMgr = GI->GetSubsystem<UVCompanionManager>();
    if (CompanionMgr)
    {
        CompanionMgr->RestoreFromSaveData(
            SaveGame->RecruitedCompanionIDs,
            SaveGame->ActivePartyIDs);
    }

    // ── Campfire System ───────────────────────────────────────────────────────
    UVCampfireSystem* CampfireSystem = GI->GetSubsystem<UVCampfireSystem>();
    if (CampfireSystem)
    {
        CampfireSystem->RestoreFromSaveData(SaveGame->PlayedCampfireSceneIDs);
    }

    // ── Pet Follower Subsystem (Phase 15) ─────────────────────────────────────
    UVPetFollowerSubsystem* PetSub = GI->GetSubsystem<UVPetFollowerSubsystem>();
    if (PetSub)
    {
        // ApplySaveData restores unlock and active state silently  - 
        // no OnPetUnlocked event fires and no dialogue timer starts.
        PetSub->ApplySaveData(SaveGame->UnlockedPetIDs, SaveGame->ActivePetIDs);
    }

    // ── Guild Post ────────────────────────────────────────────────────────────
    UVGuildPost* GuildPost = GI->GetSubsystem<UVGuildPost>();
    if (GuildPost)
    {
        GuildPost->RestoreFromSaveData(
            SaveGame->UnveiledRank,
            SaveGame->ActiveCommissionIDs);
    }

    // ── Crafting System ───────────────────────────────────────────────────────
    UVCraftingSystem* CraftingSystem = GI->GetSubsystem<UVCraftingSystem>();
    if (CraftingSystem)
    {
        CraftingSystem->RestoreFromSaveData(
            SaveGame->CraftingData.KnownRecipeIDs,
            SaveGame->CraftingData.BlacksmithingLevel,
            SaveGame->CraftingData.AlchemyLevel,
            SaveGame->CraftingData.EnchantingLevel);
    }

    // ── Ley Line Subsystem ────────────────────────────────────────────────────
    UVLeyLineSubsystem* LeyLine = GI->GetSubsystem<UVLeyLineSubsystem>();
    if (LeyLine)
    {
        LeyLine->RestoreFromSaveData(SaveGame->WorldData.ZoneNullriftLevels);
    }

    // ── Waystone Subsystem ────────────────────────────────────────────────────
    UVWaystoneSubsystem* Waystones = GI->GetSubsystem<UVWaystoneSubsystem>();
    if (Waystones)
    {
        Waystones->RestoreFromSaveData(
            SaveGame->WorldData.UnlockedBeaconIDs,
            SaveGame->WorldData.CurrentWaystoneCharges,
            SaveGame->WorldData.MaxWaystoneCharges);
    }

    // ── Time Subsystem ────────────────────────────────────────────────────────
    UVTimeSubsystem* TimeSystem = GI->GetSubsystem<UVTimeSubsystem>();
    if (TimeSystem)
    {
        TimeSystem->SetTimeOfDay(SaveGame->WorldData.TimeOfDay);
        TimeSystem->SetDayNumber(SaveGame->WorldData.DayNumber);
    }

    // ── Difficulty ────────────────────────────────────────────────────────────
    UVDifficultySubsystem* DifficultySystem = GI->GetSubsystem<UVDifficultySubsystem>();
    if (DifficultySystem)
    {
        DifficultySystem->SetDifficulty(SaveGame->Difficulty);
    }

    // ── Zone Manager (Phase 91) ───────────────────────────────────────────────
    // Restores visited zone history and teleports back to the saved zone.
    // VZoneManager::RestoreFromSaveData handles both visited set + zone transition.
    UVZoneManager* ZoneMgr = GI->GetSubsystem<UVZoneManager>();
    if (ZoneMgr)
    {
        ZoneMgr->RestoreFromSaveData(
            SaveGame->WorldData.VisitedZoneIDs,
            SaveGame->WorldData.CurrentZoneID);
    }

    // ── Post-Boss World State (Phase 91) ──────────────────────────────────────
    UVPostBossWorldState* PostBoss = GI->GetSubsystem<UVPostBossWorldState>();
    if (PostBoss)
    {
        PostBoss->RestoreFromSaveData(
            SaveGame->WorldData.DefeatedBossIDs,
            SaveGame->WorldData.ZoneBossMap);
    }

    // ── Veilbound Detection System (Phase 91) ─────────────────────────────────
    // Read the dossier flag directly from the save data (DecisionFlags were
    // already restored into QuestMgr above, but reading from SaveGame is safer
    // since the subsystem restore order may vary).
    UVVeilboundDetectionSystem* VeilboundSys =
        GI->GetSubsystem<UVVeilboundDetectionSystem>();
    if (VeilboundSys)
    {
        const int32* DossierVal =
            SaveGame->DecisionFlags.Find(FName("NoxvaelDossier_Delivered"));
        const bool bDossier = DossierVal && (*DossierVal == 1);
        VeilboundSys->RestoreFromSaveData(SaveGame->WorldData.ExposedVeilboundIDs, bDossier);
    }

    // ── Weather System (Phase 91) ─────────────────────────────────────────────
    // ZoneWeather is stored as uint8 casts; convert back to EVWeatherType on restore.
    UVWeatherSystem* WeatherSystem = GI->GetSubsystem<UVWeatherSystem>();
    if (WeatherSystem)
    {
        TMap<FName, EVWeatherType> WeatherMap;
        for (const TPair<FName, uint8>& Pair : SaveGame->WorldData.ZoneWeather)
        {
            WeatherMap.Add(Pair.Key, static_cast<EVWeatherType>(Pair.Value));
        }
        WeatherSystem->RestoreFromSaveData(WeatherMap);
    }

    // ── Memory Stone Manager (Phase 91) ───────────────────────────────────────
    UVMemoryStoneManager* StoneMgr = GI->GetSubsystem<UVMemoryStoneManager>();
    if (StoneMgr)
    {
        StoneMgr->LoadFromSaveGame(SaveGame);
    }

    // ── Dungeon Manager (Phase 91) ────────────────────────────────────────────
    UVDungeonManager* DungeonMgr = GI->GetSubsystem<UVDungeonManager>();
    if (DungeonMgr)
    {
        DungeonMgr->LoadFromSaveGame(SaveGame);
    }

    // ── Map Reveal Manager (Phase 91) ─────────────────────────────────────────
    UVMapRevealManager* MapReveal = GI->GetSubsystem<UVMapRevealManager>();
    if (MapReveal)
    {
        MapReveal->RestoreFromSaveData(
            SaveGame->MapRevealData.RegionRevealStates,
            SaveGame->MapRevealData.PurchasedRegions);
    }

    // ── Null Anchor Manager (Phase 91) ────────────────────────────────────────
    UVNullAnchorManager* AnchorMgr = GI->GetSubsystem<UVNullAnchorManager>();
    if (AnchorMgr)
    {
        AnchorMgr->LoadFromSaveGame(SaveGame);
    }

    // ── Bestiary Manager (Phase 91) ───────────────────────────────────────────
    UVBestiaryManager* BestiaryMgr = GI->GetSubsystem<UVBestiaryManager>();
    if (BestiaryMgr)
    {
        BestiaryMgr->LoadFromSaveGame(SaveGame);
    }

    // ── Codex Manager (Phase 91) ──────────────────────────────────────────────
    UVCodexManager* CodexMgr = GI->GetSubsystem<UVCodexManager>();
    if (CodexMgr)
    {
        CodexMgr->LoadFromSaveGame(SaveGame);
    }

    // ── New Game Plus Manager (Phase 91) ──────────────────────────────────────
    UVNewGamePlusManager* NGPlusMgr = GI->GetSubsystem<UVNewGamePlusManager>();
    if (NGPlusMgr)
    {
        NGPlusMgr->LoadFromSaveGame(SaveGame);
    }

    // ── Tutorial Manager (Phase 91) ───────────────────────────────────────────
    UVTutorialManager* TutorialMgr = GI->GetSubsystem<UVTutorialManager>();
    if (TutorialMgr)
    {
        TutorialMgr->LoadFromSaveGame(SaveGame);
    }

    // ── Unveiled Rank Manager (Phase 91) ──────────────────────────────────────
    // Restores rank, cumulative marks, and per-tier quest counts for rank gating.
    // EVUnveiledRank cast from the int32 stored on the main save game object.
    UVUnveiledRankManager* RankMgr = GI->GetSubsystem<UVUnveiledRankManager>();
    if (RankMgr)
    {
        RankMgr->RestoreFromSaveData(
            static_cast<EVUnveiledRank>(SaveGame->UnveiledRank),
            SaveGame->CumulativeUnveiledMarks,
            SaveGame->QuestCountsPerTier);
    }

    // ── Companion Relationship Manager (Phase 91) ─────────────────────────────
    UVCompanionRelationshipManager* RelMgr =
        GI->GetSubsystem<UVCompanionRelationshipManager>();
    if (RelMgr)
    {
        RelMgr->RestoreFromSaveData(
            SaveGame->ProtagonistData.CompanionRelationshipValues,
            SaveGame->ProtagonistData.CompanionRelationshipEventFlags);
    }

    // ── Companion Observation System (Phase 91) ───────────────────────────────
    UVCompanionObservationSystem* ObsSys =
        GI->GetSubsystem<UVCompanionObservationSystem>();
    if (ObsSys)
    {
        ObsSys->RestoreFirstVisitedZones(SaveGame->ProtagonistData.FirstTimeZonesVisited);
    }

    // ── Shop Buyback System (Phase 91) ────────────────────────────────────────
    // BuybackDataBlob is the FMemoryWriter-serialized form of
    // TMap<FName, TArray<FVBuybackEntry>>. Deserialize via FMemoryReader.
    UVShopBuybackSystem* BuybackSys = GI->GetSubsystem<UVShopBuybackSystem>();
    if (BuybackSys && SaveGame->ProtagonistData.BuybackDataBlob.Num() > 0)
    {
        TMap<FName, TArray<FVBuybackEntry>> BuybackMap;
        FMemoryReader MemReader(SaveGame->ProtagonistData.BuybackDataBlob, /*bIsPersistent=*/true);
        MemReader << BuybackMap;
        BuybackSys->RestoreFromSaveData(BuybackMap);
    }

    // ── Equipment Enhancement System (Phase 91) ───────────────────────────────
    UVEquipmentEnhancementSystem* EnhSys =
        GI->GetSubsystem<UVEquipmentEnhancementSystem>();
    if (EnhSys)
    {
        EnhSys->RestoreFromSaveData(SaveGame->ProtagonistData.EquipmentEnhancementLevels);
    }

    // ── Enchantment System (Phase 101) ────────────────────────────────────────
    // Restore applied enchantment state. DataAsset registry must be populated by
    // BP_DataRegistry::BeginPlay() before this is called (registration is idempotent
    // and happens at game start, before save loading triggers DistributeLoadedData).
    UVEnchantmentSystem* EncSysLoad = GI->GetSubsystem<UVEnchantmentSystem>();
    if (EncSysLoad)
    {
        EncSysLoad->LoadFromSaveData(SaveGame->EnchantmentData.EnchantedItems);
    }

    // ── Protagonist actor data ────────────────────────────────────────────────
    // Push saved Level, XP, and shadow state back onto the live protagonist actor.
    // BeginPlay has already run at this point; we call ResolveFromShadow() if
    // the save says the shadow was resolved, which drives the MPC transition and
    // fires OnShadowResolved() for Blueprint to show the character creation screen.
    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<AVProtagonist> It(World); It; ++It)
        {
            AVProtagonist* Proto = *It;

            // ── Core stats ────────────────────────────────────────────────
            // Level and XP live in FVCharacterStats BaseStats on AVBaseCharacter.
            Proto->BaseStats.Level     = SaveGame->ProtagonistData.Level;
            Proto->BaseStats.CurrentXP = SaveGame->ProtagonistData.CurrentXP;
            Proto->bIsShadow           = SaveGame->ProtagonistData.bIsShadow;

            // ── Phase 95: Additional stats ─────────────────────────────────
            Proto->BaseStats.CurrentHP            = SaveGame->ProtagonistData.CurrentHP;
            Proto->BaseStats.CurrentMP            = SaveGame->ProtagonistData.CurrentMP;
            Proto->BaseStats.SkillPointsAvailable = SaveGame->ProtagonistData.SkillPointsAvailable;

            // ── Phase 96: Character creation fields restore ──────────────────
            // Assign directly — these are identity fields, not derived values.
            // No side-effects (CompleteCharacterCreation is NOT called here; that
            // path is for first-time creation only and would fire delegates again).
            Proto->CharacterName  = SaveGame->ProtagonistData.CharacterName;
            Proto->PrimaryRace    = SaveGame->ProtagonistData.ChosenRace;
            Proto->SecondaryRace  = SaveGame->ProtagonistData.ChosenHalfRace;
            Proto->ChosenClass    = SaveGame->ProtagonistData.ChosenClass;
            Proto->OriginChoice   = SaveGame->ProtagonistData.OriginChoice;

            // ── Phase 95: Lv30 Mastery choice ──────────────────────────────
            // Restore the stored choice directly onto the member variable.
            // We do NOT call SetMasteryStatChoice() here because that would
            // re-apply the stat bonus on top of already-restored stat values.
            // The stats themselves were serialized post-bonus, so they're already correct.
            Proto->SelectedMasteryBonus = SaveGame->ProtagonistData.SelectedMasteryBonus;

            // ── Phase 95: Hotbar ───────────────────────────────────────────
            if (UVHotbarComponent* Hotbar = Proto->FindComponentByClass<UVHotbarComponent>())
            {
                Hotbar->LoadFromSaveData(SaveGame->ProtagonistData.HotbarData);
            }

            // ── Phase 95: Inventory ────────────────────────────────────────
            if (UVInventoryComponent* Inv = Proto->FindComponentByClass<UVInventoryComponent>())
            {
                Inv->RestoreFromSaveData(
                    SaveGame->InventoryData.ItemStacks,
                    SaveGame->InventoryData.Gold,
                    SaveGame->InventoryData.UnveiledMarks,
                    SaveGame->InventoryData.FavorValues);
            }

            // ── Shadow resolution ──────────────────────────────────────────
            // If shadow was already resolved, trigger the resolution again so the
            // MPC and character-creation flag state match the loaded save.
            // ResolveFromShadow() is idempotent — safe to call even if already resolved.
            if (!Proto->bIsShadow)
            {
                Proto->ResolveFromShadow();
            }
            break; // Only one protagonist
        }

        // ── Phase 95: Companion stats ────────────────────────────────────────
        // Restore per-companion Level/XP/HP/MP/SkillPoints from CompanionData array.
        // Match by CompanionID — ordering may differ between save and current world.
        for (TActorIterator<AVCompanion> It(World); It; ++It)
        {
            AVCompanion* Comp = *It;
            if (!Comp)
            {
                continue;
            }
            // Find the saved entry for this companion.
            for (const FVCompanionSaveData& Entry : SaveGame->CompanionData)
            {
                if (Entry.CompanionID == Comp->CompanionID)
                {
                    Comp->BaseStats.Level                  = Entry.Level;
                    Comp->BaseStats.CurrentXP              = Entry.CurrentXP;
                    Comp->BaseStats.CurrentHP              = Entry.CurrentHP;
                    Comp->BaseStats.CurrentMP              = Entry.CurrentMP;
                    Comp->BaseStats.SkillPointsAvailable   = Entry.SkillPointsAvailable;
                    break;
                }
            }
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSaveManager::DistributeLoadedData  -  GetWorld() null; "
                 "protagonist actor data not restored."));
    }

    // ── Phase 95: Achievement Manager ────────────────────────────────────────
    if (UVAchievementManager* AchMgr = GI->GetSubsystem<UVAchievementManager>())
    {
        AchMgr->LoadFromSaveGame(SaveGame);
    }

    // ── Phase 85: Sound Test + Post-Game Stats ────────────────────────────────
    // Restore into the in-memory caches so GetSoundTestData()/GetPostGameStats()
    // immediately return correct values when Blueprint widgets query them after load.
    CachedSoundTestData = SaveGame->ProtagonistData.SoundTestData;
    CachedPostGameStats = SaveGame->ProtagonistData.PostGameStats;

    UE_LOG(LogTemp, Log,
        TEXT("UVSaveManager: Loaded data distributed to all subsystems. "
             "Chapter: %d, Difficulty: %d, True Ending eligible: %s."),
        SaveGame->CurrentChapter,
        static_cast<int32>(SaveGame->Difficulty),
        SaveGame->bTrueEndingEligible ? TEXT("YES") : TEXT("NO"));
}

void UVSaveManager::OnAutoSaveTimerFired()
{
    // The 15-minute timer only writes if there are unsaved changes.
    // This prevents pointless disk writes during title screen or paused states.
    if (!bIsDirty)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVSaveManager: Auto-save timer fired but no changes since last save. "
                 "Skipping."));
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVSaveManager: 15-minute auto-save timer fired. Writing auto-save."));

    AutoSave();
}
