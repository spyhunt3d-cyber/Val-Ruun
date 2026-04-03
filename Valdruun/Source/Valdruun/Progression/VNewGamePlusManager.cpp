#include "VNewGamePlusManager.h"

#include "../World/VDifficultySubsystem.h"
#include "../VGameConstants.h"

#include "Engine/GameInstance.h"


// ---------------------------------------------------------------------------
// LIFECYCLE
// ---------------------------------------------------------------------------

void UVNewGamePlusManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Begin every session in the non-NG+ state.
    // VSaveManager will call LoadFromSaveGame() after loading a save,
    // which will flip bIsNewGamePlus to true if the loaded save is a NG+ run.
    bIsNewGamePlus = false;
    NGPlusRunNumber = 0;
    UnlockedExclusiveContent.Empty();

    UE_LOG(LogTemp, Verbose, TEXT("VNewGamePlusManager: initialized (non-NG+ state)."));
}


// ---------------------------------------------------------------------------
// NG+ ENTRY POINT
// ---------------------------------------------------------------------------

bool UVNewGamePlusManager::CanStartNewGamePlus(const UVValdruunSaveGame* CompletedSave) const
{
    // Guard against a null save (should never happen, but log clearly if it does).
    if (!CompletedSave)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNewGamePlusManager::CanStartNewGamePlus: "
            "CompletedSave is null  -  cannot start NG+."));
        return false;
    }

    // The save is complete when the Cascade Finale cinematic Blueprint sets
    // the "CascadeComplete" flag. Check it in the DecisionFlags map.
    // The const ptr on the TMap means we use Find() not FindRef() to avoid
    // adding a default entry.
    const int32* FlagValue = CompletedSave->DecisionFlags.Find(FName("CascadeComplete"));
    const bool bComplete = (FlagValue != nullptr && *FlagValue != 0);

    if (!bComplete)
    {
        UE_LOG(LogTemp, Verbose, TEXT("VNewGamePlusManager::CanStartNewGamePlus: "
            "CascadeComplete flag not set  -  game not finished."));
    }

    return bComplete;
}

void UVNewGamePlusManager::StartNewGamePlus(UVValdruunSaveGame* Save)
{
    // Safety checks  -  both conditions are programmer errors, not player errors.
    if (!Save)
    {
        UE_LOG(LogTemp, Error, TEXT("VNewGamePlusManager::StartNewGamePlus: "
            "Save is null  -  cannot transform."));
        return;
    }

    if (!CanStartNewGamePlus(Save))
    {
        UE_LOG(LogTemp, Warning, TEXT("VNewGamePlusManager::StartNewGamePlus: "
            "CanStartNewGamePlus returned false. Ensure the save has the "
            "CascadeComplete flag set before calling StartNewGamePlus."));
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("VNewGamePlusManager: Starting NG+ transformation "
        "on save (current run: %d → new run: %d)."),
        Save->NGPlusData.NGPlusRunNumber,
        Save->NGPlusData.NGPlusRunNumber + 1);

    // ── STEP 1: Determine the new run number ─────────────────────────────
    // If this save was already a NG+ save (multiple NG+ cycles), increment.
    // Otherwise this is the first NG+ (0 → 1).
    NGPlusRunNumber = Save->NGPlusData.NGPlusRunNumber + 1;
    bIsNewGamePlus = true;

    // ── STEP 2: Snapshot carry-over data BEFORE resetting the save ────────
    // We save copies of the fields we want to preserve. Once we reset the
    // save object we apply them back  -  this avoids complex "skip this field"
    // logic and makes the carry-over intention explicit.

    // Protagonist stat / skill snapshot.
    const FVProtagonistSaveData ProtagonistSnapshot = Save->ProtagonistData;

    // Companion stat / skill snapshot (recruitment list resets separately).
    const TArray<FVCompanionSaveData> CompanionDataSnapshot   = Save->CompanionData;
    const TMap<FName, int32>          ApprovalSnapshot        = Save->ApprovalValues;
    const TArray<FName>               PlayedCampfireSnapshot  = Save->PlayedCampfireSceneIDs;
    const TArray<FName>               UnlockedPetsSnapshot    = Save->UnlockedPetIDs;
    const TArray<FName>               ActivePetsSnapshot      = Save->ActivePetIDs;

    // Full inventory (items, gold, marks, NPC favor).
    const FVInventorySaveData InventorySnapshot = Save->InventoryData;

    // Crafting discipline levels and known recipes.
    const FVCraftingSaveData CraftingSnapshot = Save->CraftingData;

    // City standings and Guild rank.
    const TMap<FName, int32> CityStandingSnapshot = Save->CityStandingValues;
    const int32 UnveiledRankSnapshot              = Save->UnveiledRank;

    // World  -  only the fields that persist (beacons, max charges, stones, discs).
    const TArray<FName> BeaconSnapshot          = Save->WorldData.UnlockedBeaconIDs;
    const int32         MaxChargesSnapshot      = Save->WorldData.MaxWaystoneCharges;
    const TArray<FName> StonesCollectedSnapshot = Save->WorldData.MemoryStonesCollected;
    const TArray<FName> StonesPlayedSnapshot    = Save->WorldData.MemoryStonesPlayed;
    const int32         ResonanceDiscsSnapshot  = Save->WorldData.ResonanceDiscsFound;

    // Map fog-of-war reveals and Cartographer purchases.
    const FVMapRevealSaveData MapRevealSnapshot = Save->MapRevealData;

    // Bestiary and Codex carry over in full.
    const FVBestiarySaveData BestiarySnapshot = Save->BestiaryData;
    const FVCodexSaveData    CodexSnapshot    = Save->CodexData;

    // Achievements are account-wide and cannot be revoked.
    const TArray<FName> AchievementSnapshot = Save->UnlockedAchievementIDs;

    // Settings travel with the save (difficulty, accessibility, speed prefs).
    const FVSettingsSaveData SettingsSnapshot = Save->SettingsData;

    // Exclusive content eligibility check while the original flags are intact.
    // (We read "HasKaelsEmber" and anchor states before clearing DecisionFlags.)
    UnlockExclusiveContent(Save);

    // ── STEP 3: Reset story-critical fields on the save ───────────────────
    // These all start fresh so the narrative replays from the beginning.

    // Chapter metadata  -  back to Prologue (Chapter 0).
    Save->CurrentChapter        = 0;
    Save->ChapterDisplayName    = TEXT("Prologue");
    Save->PlaytimeSeconds       = 0.0f;
    Save->bTrueEndingEligible   = false;
    Save->bKaelsEmberObtained   = false;

    // Companion roster resets  -  companions must be re-recruited through story.
    // Their stat data (CompanionData array) will be re-applied below.
    Save->RecruitedCompanionIDs.Empty();
    Save->ActivePartyIDs.Empty();

    // Quests, decision flags, first-city-visits.
    Save->CompletedQuestIDs.Empty();
    Save->ActiveQuestData.Empty();
    Save->DecisionFlags.Empty();
    Save->FirstCityVisitIDs.Empty();

    // Active guild commissions (guild rank itself carries over).
    Save->ActiveCommissionIDs.Empty();

    // Dungeon progress  -  all rooms, chests, checkpoints, and bosses reset.
    Save->DungeonData = FVDungeonSaveData();

    // Null Anchors  -  reset all to Unknown (uint8 = 0).
    // The anchors reform at the start of each NG+ cycle.
    Save->NullAnchorData.AnchorStates.Empty();

    // World corruption and time state.
    Save->WorldData.ZoneNullriftLevels.Empty();
    Save->WorldData.TimeOfDay         = ValdruunConstants::DayStartTime;
    Save->WorldData.DayNumber         = 1;
    Save->WorldData.CurrentWaystoneCharges = ValdruunConstants::WaystoneChargesDefault;

    // ── STEP 4: Re-apply carry-over data ──────────────────────────────────

    // Protagonist stats and skills.
    ApplyProtagonistCarryOver(ProtagonistSnapshot, Save);

    // Companion stats and approval values.
    // Note: We first write the snapshots back, then call the helper so it
    // can finalize any fields that need separate treatment (XP reset, etc.).
    Save->CompanionData          = CompanionDataSnapshot;
    Save->ApprovalValues         = ApprovalSnapshot;
    Save->PlayedCampfireSceneIDs = PlayedCampfireSnapshot;
    Save->UnlockedPetIDs         = UnlockedPetsSnapshot;
    Save->ActivePetIDs           = ActivePetsSnapshot;
    ApplyCompanionCarryOver(Save, Save); // Adjusts XP fields in CompanionData in-place.

    // Inventory  -  everything carries over.
    Save->InventoryData = InventorySnapshot;

    // Crafting and economy.
    Save->CraftingData        = CraftingSnapshot;
    Save->CityStandingValues  = CityStandingSnapshot;
    Save->UnveiledRank        = UnveiledRankSnapshot;

    // World carry-over (beacons, stones, discs).
    ApplyWorldCarryOver(Save, Save); // Works on the same object after Beacon fields are reset.
    // Override with the snapshots directly  -  ApplyWorldCarryOver() reads
    // from the same object, so we set them explicitly here for clarity.
    Save->WorldData.UnlockedBeaconIDs   = BeaconSnapshot;
    Save->WorldData.MaxWaystoneCharges  = MaxChargesSnapshot;
    Save->WorldData.MemoryStonesCollected = StonesCollectedSnapshot;
    Save->WorldData.MemoryStonesPlayed    = StonesPlayedSnapshot;
    Save->WorldData.ResonanceDiscsFound   = ResonanceDiscsSnapshot;

    // Map, Bestiary, Codex.
    Save->MapRevealData        = MapRevealSnapshot;
    Save->BestiaryData         = BestiarySnapshot;
    Save->CodexData            = CodexSnapshot;

    // Achievements and settings.
    Save->UnlockedAchievementIDs = AchievementSnapshot;
    Save->SettingsData           = SettingsSnapshot;

    // ── STEP 5: Set NG+ flags and exclusive content flags ─────────────────
    // Written into DecisionFlags so every story Blueprint can query them
    // through VQuestManager::GetFlag() without needing a direct reference.
    SetNGPlusFlags(Save);

    // ── STEP 6: Write NG+ metadata back onto the save ─────────────────────
    Save->NGPlusData.bIsNewGamePlus  = true;
    Save->NGPlusData.NGPlusRunNumber = NGPlusRunNumber;

    Save->NGPlusData.UnlockedExclusiveContentIDs.Empty();
    for (const EVNGPlusExclusiveUnlock Content : UnlockedExclusiveContent)
    {
        // Cast enum to uint8 for save-game serialization compatibility.
        Save->NGPlusData.UnlockedExclusiveContentIDs.Add(static_cast<uint8>(Content));
    }

    UE_LOG(LogTemp, Log, TEXT("VNewGamePlusManager: NG+ transformation complete. "
        "Run number: %d. Exclusive content unlocked: %d item(s)."),
        NGPlusRunNumber,
        UnlockedExclusiveContent.Num());
}


// ---------------------------------------------------------------------------
// STATE QUERIES
// ---------------------------------------------------------------------------

bool UVNewGamePlusManager::IsNewGamePlus() const
{
    return bIsNewGamePlus;
}

int32 UVNewGamePlusManager::GetNGPlusRunNumber() const
{
    return NGPlusRunNumber;
}

bool UVNewGamePlusManager::IsExclusiveContentUnlocked(EVNGPlusExclusiveUnlock Content) const
{
    // Can't have exclusive content on a standard run.
    if (!bIsNewGamePlus)
    {
        return false;
    }

    return UnlockedExclusiveContent.Contains(Content);
}


// ---------------------------------------------------------------------------
// LEVEL CAP
// ---------------------------------------------------------------------------

int32 UVNewGamePlusManager::GetCurrentLevelCap() const
{
    // NG+ lifts the cap from 30 to 50. Standard runs stay at 30.
    // VExperienceManager should call this instead of using LevelCapStandard
    // directly. See the class comment for the Phase 59 hookup note.
    return bIsNewGamePlus
        ? ValdruunConstants::LevelCapNewGamePlus
        : ValdruunConstants::LevelCapStandard;
}


// ---------------------------------------------------------------------------
// ENEMY SCALING
// ---------------------------------------------------------------------------

float UVNewGamePlusManager::GetEnemyHPScaling() const
{
    // No extra scaling on standard runs or on Easy difficulty in NG+.
    // Easy stays easy  -  the NG+ scaling reward is for players who are
    // already confident in the game systems.
    if (!bIsNewGamePlus)
    {
        return 1.0f;
    }

    // Read the current difficulty from VDifficultySubsystem.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNewGamePlusManager::GetEnemyHPScaling: "
            "no GameInstance  -  returning 1.0 scaling as fallback."));
        return 1.0f;
    }

    UVDifficultySubsystem* DiffSys = GI->GetSubsystem<UVDifficultySubsystem>();
    if (!DiffSys)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNewGamePlusManager::GetEnemyHPScaling: "
            "VDifficultySubsystem not found  -  returning 1.0 scaling as fallback."));
        return 1.0f;
    }

    switch (DiffSys->GetCurrentDifficulty())
    {
    case EVDifficulty::WovenPath:
        // Easy difficulty intentionally keeps NG+ scaling at 1.0.
        return 1.0f;

    case EVDifficulty::Unveiled:
        // Normal difficulty in NG+ → 1.5x harder enemies.
        return ValdruunConstants::NGPlusEnemyScalingUnveiled;

    case EVDifficulty::Nullborn:
        // Hard difficulty in NG+ → 2.0x harder enemies.
        return ValdruunConstants::NGPlusEnemyScalingNullborn;

    default:
        UE_LOG(LogTemp, Warning, TEXT("VNewGamePlusManager::GetEnemyHPScaling: "
            "Unhandled EVDifficulty value  -  returning 1.0 scaling as fallback."));
        return 1.0f;
    }
}

float UVNewGamePlusManager::GetEnemyATKScaling() const
{
    // HP and ATK use identical scaling values. The separate function exists so
    // a future balance patch can give them different values without a refactor.
    return GetEnemyHPScaling();
}


// ---------------------------------------------------------------------------
// HUD / UI
// ---------------------------------------------------------------------------

FText UVNewGamePlusManager::GetNGPlusBadgeText() const
{
    if (!bIsNewGamePlus)
    {
        // No badge on a standard playthrough.
        return FText::GetEmpty();
    }

    if (NGPlusRunNumber == 1)
    {
        // First NG+ run uses the clean "NG+" label.
        return NSLOCTEXT("VNewGamePlusManager", "BadgeFirstRun", "NG+");
    }

    // Second run and above: "NG+2", "NG+3", etc.
    // FText::Format with an integer argument produces the correct locale-aware text.
    return FText::Format(
        NSLOCTEXT("VNewGamePlusManager", "BadgeRunN", "NG+{0}"),
        FText::AsNumber(NGPlusRunNumber));
}


// ---------------------------------------------------------------------------
// SAVE / LOAD
// ---------------------------------------------------------------------------

void UVNewGamePlusManager::SaveToSaveGame(UVValdruunSaveGame* SaveGame) const
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNewGamePlusManager::SaveToSaveGame: "
            "SaveGame is null  -  cannot write NG+ data."));
        return;
    }

    // Write the live manager state into the save struct.
    SaveGame->NGPlusData.bIsNewGamePlus  = bIsNewGamePlus;
    SaveGame->NGPlusData.NGPlusRunNumber = NGPlusRunNumber;

    SaveGame->NGPlusData.UnlockedExclusiveContentIDs.Empty();
    for (const EVNGPlusExclusiveUnlock Content : UnlockedExclusiveContent)
    {
        SaveGame->NGPlusData.UnlockedExclusiveContentIDs.Add(static_cast<uint8>(Content));
    }
}

void UVNewGamePlusManager::LoadFromSaveGame(const UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning, TEXT("VNewGamePlusManager::LoadFromSaveGame: "
            "SaveGame is null  -  resetting to non-NG+ state."));
        bIsNewGamePlus = false;
        NGPlusRunNumber = 0;
        UnlockedExclusiveContent.Empty();
        return;
    }

    // Restore the NG+ flags.
    bIsNewGamePlus  = SaveGame->NGPlusData.bIsNewGamePlus;
    NGPlusRunNumber = SaveGame->NGPlusData.NGPlusRunNumber;

    // Rebuild the UnlockedExclusiveContent set from the saved uint8 array.
    UnlockedExclusiveContent.Empty();
    for (const uint8 RawValue : SaveGame->NGPlusData.UnlockedExclusiveContentIDs)
    {
        // Cast uint8 back to the enum. There are 4 values (0–3); guard against
        // out-of-range values in case of a future enum expansion or save corruption.
        if (RawValue <= static_cast<uint8>(EVNGPlusExclusiveUnlock::TrueEndingRoute))
        {
            UnlockedExclusiveContent.Add(static_cast<EVNGPlusExclusiveUnlock>(RawValue));
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("VNewGamePlusManager::LoadFromSaveGame: "
                "Unrecognized exclusive content ID %d  -  skipping."), RawValue);
        }
    }

    UE_LOG(LogTemp, Verbose, TEXT("VNewGamePlusManager: loaded from save. "
        "bIsNewGamePlus=%s, RunNumber=%d, ExclusiveContent=%d item(s)."),
        bIsNewGamePlus ? TEXT("true") : TEXT("false"),
        NGPlusRunNumber,
        UnlockedExclusiveContent.Num());
}


// ---------------------------------------------------------------------------
// PRIVATE HELPERS
// ---------------------------------------------------------------------------

int32 UVNewGamePlusManager::CountDestroyedAnchors(const UVValdruunSaveGame* Save) const
{
    // EVAnchorState::Destroyed is value 4. The anchor states are stored as uint8
    // in a TMap<FName, uint8>. Count every entry where the value equals 4.
    constexpr uint8 DestroyedStateValue = 4;

    int32 Count = 0;
    for (const TPair<FName, uint8>& Pair : Save->NullAnchorData.AnchorStates)
    {
        if (Pair.Value == DestroyedStateValue)
        {
            ++Count;
        }
    }

    return Count;
}

void UVNewGamePlusManager::UnlockExclusiveContent(const UVValdruunSaveGame* CompletedSave)
{
    // This is called before the save is reset, so we can still read
    // DecisionFlags and meta fields from the completed run state.

    UnlockedExclusiveContent.Empty();

    // Archon Rematches  -  always granted in every NG+ run.
    // Gives returning players a fresh challenge on the bosses they already know.
    UnlockedExclusiveContent.Add(EVNGPlusExclusiveUnlock::ArchonRematches);

    // Vothris Herald Gauntlet  -  always granted in every NG+ run.
    // Provides the most challenging optional combat content in the game.
    UnlockedExclusiveContent.Add(EVNGPlusExclusiveUnlock::HeraldGauntlet);

    // Unveiled Archive  -  requires all 9 Null Anchors to have been destroyed.
    // This is the story reward for the most completionist players.
    const int32 DestroyedCount = CountDestroyedAnchors(CompletedSave);
    if (DestroyedCount >= ValdruunConstants::NGPlusRequiredDestroyedAnchors)
    {
        UnlockedExclusiveContent.Add(EVNGPlusExclusiveUnlock::UnveiledArchive);
        UE_LOG(LogTemp, Log, TEXT("VNewGamePlusManager: Unveiled Archive unlocked "
            "(all %d Null Anchors were destroyed)."), DestroyedCount);
    }
    else
    {
        UE_LOG(LogTemp, Verbose, TEXT("VNewGamePlusManager: Unveiled Archive NOT unlocked "
            "(%d/%d Null Anchors destroyed)."),
            DestroyedCount, ValdruunConstants::NGPlusRequiredDestroyedAnchors);
    }

    // True Ending Route  -  requires Kael's Ember to have been obtained.
    // Kael's Ember is a key item tracked via the bKaelsEmberObtained meta field
    // (set by the item pickup Blueprint alongside the "HasKaelsEmber" quest flag).
    if (CompletedSave->bKaelsEmberObtained)
    {
        UnlockedExclusiveContent.Add(EVNGPlusExclusiveUnlock::TrueEndingRoute);
        UE_LOG(LogTemp, Log, TEXT("VNewGamePlusManager: True Ending Route unlocked "
            "(Kael's Ember was obtained in the completed run)."));
    }
    else
    {
        UE_LOG(LogTemp, Verbose, TEXT("VNewGamePlusManager: True Ending Route NOT unlocked "
            "(Kael's Ember was not obtained)."));
    }
}

void UVNewGamePlusManager::ApplyProtagonistCarryOver(
    const FVProtagonistSaveData& Source, UVValdruunSaveGame* Target) const
{
    // The protagonist carries everything EXCEPT their current XP progress.
    // CurrentXP resets to 0 because they begin a fresh leveling arc toward
    // the new cap of 50. Their earned Level stays  -  they are still the
    // character they built in the previous run.
    FVProtagonistSaveData& Dest = Target->ProtagonistData;
    Dest = Source;

    // XP reset  -  begin the new run's XP arc from zero.
    Dest.CurrentXP = 0.0f;

    // HP and MP are intentionally NOT reset here.
    // The NG+ prologue typically includes a natural rest event (campfire,
    // inn, or story-forced heal) that restores the party to full HP/MP.
    // Resetting here would require computing MaxHP/MaxMP from class growth
    // tables, which this subsystem does not have access to.

    // bIsShadow stays false  -  the protagonist was already revealed.
    // (Source.bIsShadow should already be false from a completed save.)
}

void UVNewGamePlusManager::ApplyCompanionCarryOver(
    const UVValdruunSaveGame* Source, UVValdruunSaveGame* Target) const
{
    // This helper adjusts the CompanionData array that was already written
    // back onto Target before this function is called. It resets each
    // companion's XP to zero, mirroring the protagonist XP reset.
    //
    // NOTE: Source is intentionally unused in this implementation.
    // The data is adjusted in-place on Target->CompanionData, which was
    // already set from the snapshot in StartNewGamePlus() above.

    for (FVCompanionSaveData& Companion : Target->CompanionData)
    {
        // Same reasoning as the protagonist: Level carries over, XP resets.
        Companion.CurrentXP = 0.0f;

        // HP and MP: same as protagonist  -  let the story's natural healing
        // event handle full restoration at the start of the NG+ prologue.
    }

    // IMPORTANT  -  Phase 59 hookup:
    // When VCompanionManager::RecruitCompanion() is called during a NG+ run,
    // it should check whether an entry already exists in Target->CompanionData
    // for the companion being recruited. If it does, restore those stats
    // instead of initializing from defaults. Without this hookup, companions
    // will start at Level 1 even though their NG+ carry-over data is in the save.
}

void UVNewGamePlusManager::ApplyWorldCarryOver(
    const UVValdruunSaveGame* Source, UVValdruunSaveGame* Target) const
{
    // This helper is provided for clarity in StartNewGamePlus(), but the actual
    // world carry-over writes happen directly via the snapshot variables in
    // StartNewGamePlus() after this call. The snapshots replace any fields that
    // were zeroed during the reset step.
    //
    // Fields carried over (written explicitly in StartNewGamePlus after this call):
    //   WorldData.UnlockedBeaconIDs      -  fast-travel network persists
    //   WorldData.MaxWaystoneCharges     -  upgrade persists (current charges reset)
    //   WorldData.MemoryStonesCollected  -  lore collectibles persist
    //   WorldData.MemoryStonesPlayed     -  playback history persists
    //   WorldData.ResonanceDiscsFound    -  lore achievement count persists
    //
    // Fields that do NOT carry over (already reset to defaults before this runs):
    //   WorldData.ZoneNullriftLevels     -  world corruption resets each run
    //   WorldData.TimeOfDay              -  reset to morning (DayStartTime)
    //   WorldData.DayNumber              -  reset to 1
    //   WorldData.CurrentWaystoneCharges -  reset to WaystoneChargesDefault (6)
    //
    // No actual work to do here  -  the note serves as documentation that the
    // split between "carry" and "reset" was an intentional design decision.
    (void)Source;
    (void)Target;
}

void UVNewGamePlusManager::SetNGPlusFlags(UVValdruunSaveGame* Target) const
{
    // Write the NG+ activation flags into DecisionFlags so any Blueprint or
    // system can query them via VQuestManager::GetFlag() without needing a
    // direct reference to VNewGamePlusManager.
    //
    // DecisionFlags was emptied during the reset step, so we are writing
    // into a clean map  -  no stale flags from the old run remain.

    // Core activation flag  -  checked by the main menu and chapter prologue.
    Target->DecisionFlags.Add(FName("NGPlus_Active"), 1);

    // Run number as a flag  -  e.g. if a story beat wants to acknowledge
    // a third-run player differently ("You've done this before, haven't you?")
    Target->DecisionFlags.Add(FName("NGPlus_RunNumber"), NGPlusRunNumber);

    // Archon Rematch phase  -  always on in NG+.
    // VArchonBossController (Phase 12 area) reads this to add the second phase.
    Target->DecisionFlags.Add(FName("NGPlus_ArchonRematches_Active"), 1);

    // Herald Gauntlet access  -  always on in NG+.
    // The Fraterna catacombs gate checks this flag before showing the entrance.
    Target->DecisionFlags.Add(FName("NGPlus_HeraldGauntlet_Unlocked"), 1);

    // Unveiled Archive  -  conditional on all 9 anchors destroyed.
    if (UnlockedExclusiveContent.Contains(EVNGPlusExclusiveUnlock::UnveiledArchive))
    {
        Target->DecisionFlags.Add(FName("NGPlus_UnveiledArchive_Unlocked"), 1);
    }

    // True Ending Route  -  conditional on Kael's Ember from prior run.
    if (UnlockedExclusiveContent.Contains(EVNGPlusExclusiveUnlock::TrueEndingRoute))
    {
        // Pre-set the HasKaelsEmber flag so the True Ending prerequisites are
        // already satisfied from chapter 1. The player re-earns the actual item
        // through the story, but the route is open immediately.
        Target->DecisionFlags.Add(FName("NGPlus_TrueEndingRoute_Unlocked"), 1);
        Target->DecisionFlags.Add(FName("HasKaelsEmber"), 1);
    }

    UE_LOG(LogTemp, Verbose, TEXT("VNewGamePlusManager::SetNGPlusFlags: "
        "wrote %d NG+ flags into DecisionFlags."),
        Target->DecisionFlags.Num());
}
