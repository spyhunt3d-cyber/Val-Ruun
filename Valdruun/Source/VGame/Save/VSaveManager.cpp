#include "VSaveManager.h"
#include "VValdruunSaveGame.h"
#include "VGameConstants.h"
#include "VDecisionFlag.h"
#include "Kismet/GameplayStatics.h"

// All subsystem headers  -  VSaveManager is the integration point for every system.
#include "Quests/VQuestManager.h"
#include "Quests/VCityStanding.h"
#include "VApprovalSystem.h"
#include "VCompanionManager.h"
#include "VCampfireSystem.h"
#include "VGuildPost.h"
#include "VCraftingSystem.h"
#include "VLeyLineSubsystem.h"
#include "VWaystoneSubsystem.h"
#include "VTimeSubsystem.h"
#include "VDifficultySubsystem.h"
#include "Pets/VPetFollowerSubsystem.h"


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
    World->GetTimerManager().SetTimer(
        PlaytimeTimerHandle,
        FTimerDelegate::CreateLambda([this]()
        {
            PlaytimeSeconds += 1.0f;
        }),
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

    // ── Protagonist & Companions ──────────────────────────────────────────────
    // These require the protagonist AVBaseCharacter and companion actors, which
    // are found via the world context. In this phase we log warnings if they
    // are not available  -  full wiring happens when character actors are set up.
    // The inventory is read from VInventoryComponent if it can be found.
    //
    // This is intentionally a stub  -  it prevents crashes when saving before
    // characters are fully wired up. Replace these warnings with real lookups
    // once VProtagonist and companion actors are spawned by the game mode.
    UE_LOG(LogTemp, Warning,
        TEXT("UVSaveManager::CollectSaveData  -  Protagonist and companion actor data "
             "not yet collected (requires VCharacterRegistry or GameMode reference). "
             "These will be empty in this save. Wire up in Phase 9."));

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

    // ── Protagonist & Companions ──────────────────────────────────────────────
    // Restoring protagonist/companion actor data (FVCharacterStats, skills,
    // inventory) requires finding the actor instances in the world.
    // This is left as a stub until Phase 9 (UI/GameMode wiring).
    UE_LOG(LogTemp, Warning,
        TEXT("UVSaveManager::DistributeLoadedData  -  Protagonist and companion actor "
             "restore is stubbed. Wire up VCharacterRegistry in Phase 9."));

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
