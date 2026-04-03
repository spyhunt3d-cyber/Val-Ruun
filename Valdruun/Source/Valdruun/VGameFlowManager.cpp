#include "VGameFlowManager.h"

// Our own subsystems and classes  -  we need these full definitions in the .cpp
// because the .h only forward-declared them (keeps compile times down).
#include "VValdruunGameState.h"
#include "UI/VValdruunGameInstance.h"
#include "Quests/VQuestManager.h"
#include "Save/VDecisionFlag.h"
#include "Save/VSaveManager.h"
#include "World/VDifficultySubsystem.h"
#include "World/VOverworldFollowSubsystem.h"
#include "Companions/VApprovalSystem.h"
#include "Pets/VPetFollowerSubsystem.h"
#include "VGameConstants.h"

// UE5 helpers for accessing the game world from a subsystem.
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"


// =============================================================================
// STATIC DATA
// =============================================================================

/**
 * Chapter display names  -  indexed 0 (Prologue) through 8 (Finale).
 *
 * NOTE TO BRENDEN: These are placeholder names inferred from the companion
 * recruitment chapters and story beats in the game bible (docs/game-bible/).
 * Update them with the confirmed final chapter titles from the GDD when ready.
 * The format is designed to match the slot-select screen's ChapterDisplayName field.
 */
const FString UVGameFlowManager::ChapterDisplayNames[9] =
{
    TEXT("Prologue  -  The Hearthpost"),               // 0: Firstaria, Shadow Protagonist
    TEXT("Chapter 1  -  The Unveiled"),                // 1: First Null Anchor discovered
    TEXT("Chapter 2  -  Tide and Iron"),               // 2: Tidegate + Irongate  -  Seriva, Voss
    TEXT("Chapter 3  -  The Silenced Reaches"),        // 3: Dawnmere + Duskfall  -  Sylara, Cassin
    TEXT("Chapter 4  -  Fire and Falling"),            // 4: Scorchwall + Cloudfall  -  Talvara, Essa
    TEXT("Chapter 5  -  The Fraterna Accords"),        // 5: Fraterna  -  Davan, Selmyra arc
    TEXT("Chapter 6  -  What the Silver Hid"),         // 6: Selmyran Royal Court reveal
    TEXT("Chapter 7  -  The Cascade"),                 // 7: Cascade Mechanism choice
    TEXT("Finale  -  The Waking Continent"),           // 8: Final Archon, True Ending check
};


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVGameFlowManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Start in Booting state  -  we haven't loaded any level yet.
    // The transition to MainMenu happens in OnLevelLoaded() when L_MainMenu
    // finishes its BeginPlay sequence via AVValdruunGameMode.
    CurrentFlowState = EVGameFlowState::Booting;
    CurrentChapter   = 0;
    LastDefeatedBossID = NAME_None;

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::Initialize  -  Flow manager ready. State: Booting."));
}


// =============================================================================
// LEVEL LOAD HOOK
// =============================================================================

void UVGameFlowManager::OnLevelLoaded()
{
    // Determine which level just loaded by inspecting the current map name.
    // UGameplayStatics::GetCurrentLevelName() returns the short asset name.
    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameFlowManager::OnLevelLoaded  -  GetWorld() returned null. "
                 "Cannot determine which level loaded."));
        return;
    }

    // Get the short level name (e.g., "L_MainMenu", "L_Firstaria") without path.
    FString LevelName = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString=*/ true);

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::OnLevelLoaded  -  Level loaded: %s"), *LevelName);

    // ── Determine the correct flow state for this level ───────────────────

    if (LevelName == TEXT("L_MainMenu"))
    {
        // Main menu level loaded  -  we are at the title screen.
        TransitionToState(EVGameFlowState::MainMenu);
    }
    else if (LevelName == TEXT("L_OpeningCinematic"))
    {
        // The 3m20s opening cinematic is about to play.
        // StartNewGame() already set this state, but we confirm it here in case
        // the level was loaded by some other path (e.g., debug shortcut).
        TransitionToState(EVGameFlowState::OpeningCinematic);
    }
    else
    {
        // All gameplay zones (Firstaria, Rimvael, etc.) enter Exploring state.
        // If a chapter transition was in progress, this call resolves it.
        // If we're continuing from a save, we also land here via ContinueFromSlot.
        TransitionToState(EVGameFlowState::Exploring);
    }

    // ── Sync the current chapter into level systems ────────────────────────
    // AVValdruunGameState is now valid (BeginPlay has run) so we can push
    // CurrentChapter into it for in-level actors to read.
    SyncChapterToLevelSystems();
}


// =============================================================================
// FLOW PATH 2: NEW GAME
// =============================================================================

void UVGameFlowManager::StartNewGame()
{
    // Guard: can only start a new game from the main menu.
    if (CurrentFlowState != EVGameFlowState::MainMenu)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameFlowManager::StartNewGame  -  Called from state %d (expected MainMenu). Ignoring."),
            static_cast<int32>(CurrentFlowState));
        return;
    }

    // Reset chapter tracking to Prologue for the new game.
    CurrentChapter = 0;
    bTrueEndingAchieved = false;

    // Tell VGameInstance to load the opening cinematic level.
    // VGameInstance::StartNewGame() also handles resetting all subsystem state
    // and starting playtime tracking.
    UVValdruunGameInstance* GI = GetValdruunGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::StartNewGame  -  UVValdruunGameInstance not found. Cannot start game."));
        return;
    }

    // Flow state update happens in OnLevelLoaded() when L_OpeningCinematic loads.
    // Set it speculatively now so any queries during the load are correct.
    TransitionToState(EVGameFlowState::OpeningCinematic);

    GI->StartNewGame();

    UE_LOG(LogTemp, Log, TEXT("UVGameFlowManager::StartNewGame  -  New game started. Loading opening cinematic."));
}

void UVGameFlowManager::BeginCharacterCreation()
{
    // The opening cinematic just ended  -  open the character creation screen.
    // The Shadow Protagonist begins resolving as this screen appears.
    TransitionToState(EVGameFlowState::CharacterCreation);

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::BeginCharacterCreation  -  "
             "Character creation screen opened (Quest 3  -  Elder Bram scene)."));
}

void UVGameFlowManager::OnCharacterCreationComplete()
{
    // Character creation is done. The protagonist sprite will now cross-fade
    // from shadow to full-color in VGameConstants::ShadowResolutionFrames (12 frames).
    // Exploration resumes in Firstaria.
    TransitionToState(EVGameFlowState::Exploring);

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::OnCharacterCreationComplete  -  "
             "Shadow resolved. Protagonist is now fully created. Resuming Firstaria."));
}


// =============================================================================
// FLOW PATH 3: CONTINUE / LOAD SAVE
// =============================================================================

void UVGameFlowManager::ContinueFromSlot(int32 SlotIndex)
{
    // Validate the slot index (0–2 = manual, 3 = auto-save).
    const int32 MaxSlotIndex = ValdruunConstants::ManualSaveSlots; // 3 manual + auto = index 3
    if (SlotIndex < 0 || SlotIndex > MaxSlotIndex)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::ContinueFromSlot  -  Invalid slot index %d. Valid range: 0–%d."),
            SlotIndex, MaxSlotIndex);
        return;
    }

    // Delegate the actual load + level transition to UVValdruunGameInstance.
    // GameInstance calls VSaveManager::LoadFromSlot() which restores all subsystems,
    // then opens the level appropriate for the loaded chapter.
    UVValdruunGameInstance* GI = GetValdruunGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::ContinueFromSlot  -  UVValdruunGameInstance not found. Cannot load."));
        return;
    }

    // After the load completes, VSaveManager will have restored CurrentChapter
    // into VDifficultySubsystem. We sync it into our own CurrentChapter by
    // reading from VDifficultySubsystem (which uses 1-based; we subtract 1).
    // This happens in OnLevelLoaded() after the new level is running.
    GI->LoadGameFromSlot(SlotIndex);

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::ContinueFromSlot  -  Loading save slot %d."), SlotIndex);
}


// =============================================================================
// FLOW PATH 4: CHAPTER TRANSITION
// =============================================================================

void UVGameFlowManager::BeginChapterTransition(int32 NewChapter, FName DestLevelName)
{
    // Validate new chapter is a forward step (can't go backward).
    if (NewChapter <= CurrentChapter)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameFlowManager::BeginChapterTransition  -  "
                 "NewChapter (%d) is not greater than CurrentChapter (%d). "
                 "Chapter transitions should always move forward."),
            NewChapter, CurrentChapter);
    }

    // Clamp to the valid chapter range (0–8).
    const int32 MaxChapter = 8; // 0=Prologue, 8=Finale
    NewChapter = FMath::Clamp(NewChapter, 0, MaxChapter);

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::BeginChapterTransition  -  Chapter %d → %d (%s). Level: %s"),
        CurrentChapter, NewChapter, *GetChapterDisplayName(NewChapter), *DestLevelName.ToString());

    // Step 1: Set flow state to ChapterTransition.
    // This signals the loading screen Blueprint to appear with the destination
    // kingdom illustration (Art Direction § 7  -  Loading Screen Kingdom Illustrations).
    TransitionToState(EVGameFlowState::ChapterTransition);

    // Step 2: Update the chapter number and propagate to VDifficultySubsystem
    // and AVValdruunGameState.
    SetChapter(NewChapter);

    // Step 3: Notify VSaveManager  -  this triggers the chapter auto-save.
    // The display name populates the slot-select screen's ChapterDisplayName field.
    UGameInstance* GI_Base = GetGameInstance();
    if (UVSaveManager* SaveMgr = GI_Base ? GI_Base->GetSubsystem<UVSaveManager>() : nullptr)
    {
        SaveMgr->NotifyChapterTransition(NewChapter, GetChapterDisplayName(NewChapter));
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameFlowManager::BeginChapterTransition  -  VSaveManager not found. Auto-save skipped."));
    }

    // Step 4: Broadcast the chapter transition delegate.
    // The chapter announcement overlay (Phase 57) uses this to display the title card.
    // Note: we broadcast AFTER saving so the save is complete before the screen appears.
    OnChapterTransition.Broadcast(CurrentChapter - 1, CurrentChapter);
    // (CurrentChapter was already incremented by SetChapter  -  use CurrentChapter-1 as old)
    // Actually SetChapter already fired AVValdruunGameState::SetCurrentChapter which
    // has its own OnChapterChanged delegate. The flow manager's OnChapterTransition
    // is a separate broadcast for chapter-specific UI (title cards, zone names).

    // Step 5: If this is the Finale (chapter 8), queue the True Ending check
    // instead of loading a new level. The Finale plays out in the current level
    // (or a dedicated Finale level  -  handled externally). No level load here.
    if (NewChapter == MaxChapter)
    {
        bPendingTrueEndingCheck = true;
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::BeginChapterTransition  -  Finale entered. True Ending check pending."));
        return;
    }

    // Step 6: For all non-Finale chapters, load the destination level.
    UVValdruunGameInstance* GI = GetValdruunGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::BeginChapterTransition  -  "
                 "UVValdruunGameInstance not found. Level load skipped."));
        return;
    }

    // UVValdruunGameInstance handles the OpenLevel call.
    // When the new level's BeginPlay fires, OnLevelLoaded() will set state to Exploring.
    UGameplayStatics::OpenLevel(GetWorld(), DestLevelName);
}


// =============================================================================
// FLOW PATH 5: BOSS DEFEAT
// =============================================================================

void UVGameFlowManager::NotifyBossDefeated(FName BossID)
{
    if (BossID == NAME_None)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameFlowManager::NotifyBossDefeated  -  Called with NAME_None BossID. "
                 "Each boss should have a unique FName identifier."));
    }

    // Record which boss was defeated so the reward screen can look up its content.
    LastDefeatedBossID = BossID;

    // If we're in the Finale chapter, the next reward dismissal should trigger the
    // True Ending check rather than returning to Exploring.
    if (CurrentChapter == 8)
    {
        bPendingTrueEndingCheck = true;
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::NotifyBossDefeated  -  Final chapter boss defeated: %s. "
                 "True Ending check will run on reward dismissal."), *BossID.ToString());
    }

    // Transition to BossReward  -  the reward screen Blueprint responds to this.
    TransitionToState(EVGameFlowState::BossReward);

    // Broadcast so the reward screen Blueprint knows which boss's loot to display.
    OnBossDefeated.Broadcast(BossID);

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::NotifyBossDefeated  -  Boss defeated: %s. Reward screen opening."),
        *BossID.ToString());
}

void UVGameFlowManager::NotifyBossRewardDismissed()
{
    // This is one of the four auto-save trigger points (ARCHITECTURE.md § 8).
    // The auto-save fires AFTER the reward screen is dismissed, not before,
    // so the saved state includes the boss loot being in the inventory.
    UGameInstance* GI_Base = GetGameInstance();
    if (UVSaveManager* SaveMgr = GI_Base ? GI_Base->GetSubsystem<UVSaveManager>() : nullptr)
    {
        SaveMgr->NotifyBossDefeated();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameFlowManager::NotifyBossRewardDismissed  -  VSaveManager not found. Auto-save skipped."));
    }

    // Check if this reward dismissal should trigger the True Ending check.
    if (bPendingTrueEndingCheck)
    {
        bPendingTrueEndingCheck = false;

        // Run the True Ending eligibility check. The result determines which
        // credits sequence to play.
        bool bEligible = CheckTrueEndingEligibility();

        // CheckTrueEndingEligibility() already calls StartCredits(bEligible)
        // internally, so we don't need to call it again here.
        return;
    }

    // Normal boss (not the Finale boss)  -  return to exploring the world.
    TransitionToState(EVGameFlowState::Exploring);

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::NotifyBossRewardDismissed  -  Reward screen dismissed. Returning to Exploring."));
}


// =============================================================================
// FLOW PATH 6: GAME OVER
// =============================================================================

void UVGameFlowManager::NotifyPartyDefeated()
{
    // Read the current difficulty directly from VDifficultySubsystem.
    // Never cache difficulty  -  it can change at runtime (GDD § 4.2 / CLAUDE.md).
    UGameInstance* GI_Base = GetGameInstance();
    UVDifficultySubsystem* DiffSys = GI_Base ? GI_Base->GetSubsystem<UVDifficultySubsystem>() : nullptr;

    if (!DiffSys)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::NotifyPartyDefeated  -  VDifficultySubsystem not found. "
                 "Defaulting to Normal difficulty game over behavior."));
    }

    EVDifficulty CurrentDifficulty = DiffSys ? DiffSys->GetCurrentDifficulty() : EVDifficulty::Unveiled;

    if (CurrentDifficulty == EVDifficulty::WovenPath)
    {
        // ── The Woven Path (Easy): auto-revive (GDD § 4.1) ──────────────────
        // The protagonist auto-revives at 1 HP. The battle continues without
        // interruption. We do NOT change the flow state  -  combat is still active.
        // Blueprint responds to the bAutoRevive=true broadcast to apply the
        // revive effect to the protagonist's HP.
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::NotifyPartyDefeated  -  Woven Path: auto-revive triggered."));

        OnGameOverTriggered.Broadcast(/*bAutoRevive=*/ true);
    }
    else
    {
        // ── The Unveiled (Normal) or The Nullborn (Hard): full Game Over ────
        // The Game Over screen ("The Unveiled Fall") is shown.
        // Player sees the Nullrift particle field and the two options.
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::NotifyPartyDefeated  -  Game Over triggered (difficulty: %d)."),
            static_cast<int32>(CurrentDifficulty));

        TransitionToState(EVGameFlowState::GameOver);
        OnGameOverTriggered.Broadcast(/*bAutoRevive=*/ false);
    }
}

void UVGameFlowManager::NotifyGameOverRetry()
{
    // "Try Again" pressed on the Game Over screen.
    // Load the most recent auto-save (slot 3 = VSaveSlots::AutoSave).
    // This respawns at the last checkpoint  -  most recently: last boss, chapter
    // transition, city visit, or 15-minute timer, whichever fired last.
    UVValdruunGameInstance* GI = GetValdruunGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::NotifyGameOverRetry  -  UVValdruunGameInstance not found."));
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::NotifyGameOverRetry  -  Loading auto-save (slot 3)."));

    // Loading will trigger OnLevelLoaded() which sets state back to Exploring.
    // The slot index 3 maps to VSaveSlots::AutoSave in VSaveManager.
    GI->LoadGameFromSlot(/*SlotIndex=*/ 3);
}

void UVGameFlowManager::NotifyGameOverReturnToInn()
{
    // "Return to Last Inn" pressed on the Game Over screen.
    //
    // On The Nullborn (Hard): load the auto-save AND set the spawn point to the
    // last inn the player rested at. The warp is handled by the level's spawn
    // logic reading AVValdruunGameState::GetLastInnName() after the level loads.
    //
    // On The Unveiled (Normal): identical to Retry  -  load the auto-save.
    // The distinction is only on Hard.

    UGameInstance* GI_Base = GetGameInstance();
    UVDifficultySubsystem* DiffSys = GI_Base ? GI_Base->GetSubsystem<UVDifficultySubsystem>() : nullptr;
    EVDifficulty CurrentDifficulty = DiffSys ? DiffSys->GetCurrentDifficulty() : EVDifficulty::Unveiled;

    if (CurrentDifficulty == EVDifficulty::Nullborn)
    {
        // Hard mode: the player is returned to the last inn they rested at.
        // AVValdruunGameState::GetLastInnName() holds the inn FName.
        // The spawn system in the level reads this after the load completes.
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::NotifyGameOverReturnToInn  -  Nullborn: loading auto-save and returning to last inn."));
    }
    else
    {
        // Normal mode: same as Try Again.
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::NotifyGameOverReturnToInn  -  Normal: loading auto-save (same as retry)."));
    }

    // Both paths load the auto-save. Hard mode's inn warp is handled by the
    // level's BeginPlay after the load completes.
    NotifyGameOverRetry();
}


// =============================================================================
// FLOW PATH 7: TRUE ENDING CHECK
// =============================================================================

bool UVGameFlowManager::CheckTrueEndingEligibility()
{
    // ── Step 1: Retrieve the required subsystems ───────────────────────────
    UGameInstance* GI_Base = GetGameInstance();

    UVQuestManager* QuestMgr = GI_Base ? GI_Base->GetSubsystem<UVQuestManager>() : nullptr;
    UVApprovalSystem* ApprovalSys = GI_Base ? GI_Base->GetSubsystem<UVApprovalSystem>() : nullptr;

    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  VQuestManager not found. "
                 "True Ending check cannot proceed. Defaulting to Standard Ending."));
        bTrueEndingAchieved = false;
        OnTrueEndingCheckResult.Broadcast(false);
        StartCredits(false);
        return false;
    }

    if (!ApprovalSys)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  VApprovalSystem not found. "
                 "Bond companion check cannot proceed. Defaulting to Standard Ending."));
        bTrueEndingAchieved = false;
        OnTrueEndingCheckResult.Broadcast(false);
        StartCredits(false);
        return false;
    }

    TransitionToState(EVGameFlowState::TrueEndingCheck);

    // ── Step 2: Evaluate all six True Ending conditions ────────────────────
    //
    // These conditions are from VDecisionFlag.h and the GDD (§ 22).
    // ALL six must be true. Log each failure so Brenden can debug from logs.

    bool bAllConditionsMet = true;

    // Condition 1: Kael boss fight  -  chose Path C ("I refuse to destroy you").
    // KaelBossFight_Path == 2 (VDecisionFlag.h  -  Path C is the story-correct choice).
    const int32 KaelPath = QuestMgr->GetFlag(VDecisionFlags::KaelBossFight_Path);
    if (KaelPath != 2)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  "
                 "FAIL: KaelBossFight_Path == %d (need 2 for Path C)."), KaelPath);
        bAllConditionsMet = false;
    }

    // Condition 2: Kael's Ember key item obtained and in inventory.
    // KaelsEmber_Obtained == 1 (set by the quest system when the item is picked up).
    const int32 KaelEmber = QuestMgr->GetFlag(VDecisionFlags::KaelsEmber_Obtained);
    if (KaelEmber != 1)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  "
                 "FAIL: KaelsEmber_Obtained == %d (need 1)."), KaelEmber);
        bAllConditionsMet = false;
    }

    // Condition 3: True Ending eligible narrative flag.
    // Set to 1 by a specific story scene  -  not by the player directly.
    const int32 TrueEndingFlag = QuestMgr->GetFlag(VDecisionFlags::TrueEnding_Eligible);
    if (TrueEndingFlag != 1)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  "
                 "FAIL: TrueEnding_Eligible == %d (need 1)."), TrueEndingFlag);
        bAllConditionsMet = false;
    }

    // Condition 4: Noxvael dossier delivered to the full 9-kingdom coalition.
    // NoxvaelDossier_Delivery == 1 means coalition delivery (GDD / VDecisionFlag.h).
    // Delivering to a single kingdom (value 2 or 3) does NOT satisfy this.
    const int32 DossierDelivery = QuestMgr->GetFlag(VDecisionFlags::NoxvaelDossier_Delivery);
    if (DossierDelivery != 1)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  "
                 "FAIL: NoxvaelDossier_Delivery == %d (need 1 = coalition delivery)."),
            DossierDelivery);
        bAllConditionsMet = false;
    }

    // Condition 5: The Cascade Mechanism activated at all 9 Null Anchors.
    // CascadeMechanism_Choice == 2 means the player chose to activate it
    // (VDecisionFlag.h: "Only value 2 is compatible with the True Ending sequence").
    const int32 CascadeChoice = QuestMgr->GetFlag(VDecisionFlags::CascadeMechanism_Choice);
    if (CascadeChoice != 2)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  "
                 "FAIL: CascadeMechanism_Choice == %d (need 2 = activate Cascade)."),
            CascadeChoice);
        bAllConditionsMet = false;
    }

    // Condition 6: At least 2 companions must have reached Bond tier (approval >= 86).
    // VApprovalSystem::IsAtLeastTier() with EVApprovalTier::Bond handles the threshold.
    // The threshold itself is ValdruunConstants::ApprovalThresholdBond = 86.
    //
    // We count across all approval values. The 8 companion IDs come from the
    // VCompanionIDs namespace in VTypes.h.
    {
        TMap<FName, int32> AllApprovals = ApprovalSys->GetAllApprovalValues();
        int32 BondCount = 0;

        for (const auto& Pair : AllApprovals)
        {
            // EVApprovalTier::Bond requires >= ApprovalThresholdBond (86).
            if (ApprovalSys->IsAtLeastTier(Pair.Key, EVApprovalTier::Bond))
            {
                BondCount++;
            }
        }

        // The True Ending requires at least 2 companions at Bond tier.
        const int32 RequiredBondCompanions = 2;
        if (BondCount < RequiredBondCompanions)
        {
            UE_LOG(LogTemp, Log,
                TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  "
                     "FAIL: Bond companion count = %d (need at least %d)."),
                BondCount, RequiredBondCompanions);
            bAllConditionsMet = false;
        }
        else
        {
            UE_LOG(LogTemp, Log,
                TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  "
                     "Bond companions: %d (PASS)."), BondCount);
        }
    }

    // ── Step 3: Log the overall result ────────────────────────────────────
    bTrueEndingAchieved = bAllConditionsMet;

    if (bAllConditionsMet)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  "
                 "TRUE ENDING ELIGIBLE. All 6 conditions satisfied."));
    }
    else
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGameFlowManager::CheckTrueEndingEligibility  -  "
                 "STANDARD ENDING. One or more conditions not satisfied (see above)."));
    }

    // ── Step 4: Broadcast the result and start the appropriate credits ─────
    OnTrueEndingCheckResult.Broadcast(bAllConditionsMet);
    StartCredits(bAllConditionsMet);

    return bAllConditionsMet;
}


// =============================================================================
// FLOW PATH 8: CREDITS
// =============================================================================

void UVGameFlowManager::StartCredits(bool bTrueEnding)
{
    // bTrueEnding controls which credit sequence the Blueprint plays:
    //   true  → Extended True Ending credits with full Sevenfold Motif resolution.
    //   false → Standard Ending credits with unresolved partial motif.
    //
    // The credits Blueprint reads WasTrueEndingAchieved() after this call to know
    // which music track and extended scenes to play.
    bTrueEndingAchieved = bTrueEnding;

    TransitionToState(EVGameFlowState::Credits);

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::StartCredits  -  Credits started. True Ending: %s."),
        bTrueEnding ? TEXT("YES") : TEXT("NO"));
}

void UVGameFlowManager::OnCreditsComplete()
{
    // Credits have finished rolling. Return to the main menu.
    // UVValdruunGameInstance handles the OpenLevel call.
    UVValdruunGameInstance* GI = GetValdruunGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::OnCreditsComplete  -  UVValdruunGameInstance not found. "
                 "Cannot return to main menu."));
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("UVGameFlowManager::OnCreditsComplete  -  Credits done. Returning to Main Menu."));

    // ReturnToMainMenu() pauses playtime tracking and loads L_MainMenu.
    // OnLevelLoaded() will transition flow state to MainMenu when it lands.
    GI->ReturnToMainMenu();
}


// =============================================================================
// STATE QUERIES
// =============================================================================

EVGameFlowState UVGameFlowManager::GetCurrentFlowState() const
{
    return CurrentFlowState;
}

int32 UVGameFlowManager::GetCurrentChapter() const
{
    return CurrentChapter;
}

FString UVGameFlowManager::GetChapterDisplayName(int32 ChapterIndex) const
{
    // Clamp to valid range [0, 8] and look up the static display name array.
    const int32 ClampedIndex = FMath::Clamp(ChapterIndex, 0, 8);
    return ChapterDisplayNames[ClampedIndex];
}

FName UVGameFlowManager::GetLastDefeatedBossID() const
{
    return LastDefeatedBossID;
}

bool UVGameFlowManager::WasTrueEndingAchieved() const
{
    return bTrueEndingAchieved;
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVGameFlowManager::TransitionToState(EVGameFlowState NewState)
{
    // Skip if the state isn't actually changing  -  avoid spurious delegate broadcasts
    // that could cause UI re-renders or logic re-evaluations unnecessarily.
    if (NewState == CurrentFlowState)
    {
        return;
    }

    EVGameFlowState OldState = CurrentFlowState;
    CurrentFlowState = NewState;

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::TransitionToState  -  %d → %d"),
        static_cast<int32>(OldState), static_cast<int32>(NewState));

    // Broadcast to all listeners (HUD, overlay stack, cutscene triggers).
    OnFlowStateChanged.Broadcast(OldState, NewState);

    // Push the new state into AVValdruunGameState so in-level actors can
    // query it via GetWorld()->GetGameState<AVValdruunGameState>().
    if (AVValdruunGameState* GS = GetGameState())
    {
        GS->SetFlowState(NewState);
    }

    // ── Pet follower and trail lifecycle (Phase 15 / 15B) ─────────────────────
    // Acquire the two subsystems that manage pet actors and trail history.
    UGameInstance* GI_PetTrail = GetGameInstance();
    UVPetFollowerSubsystem*    PetSub = GI_PetTrail
        ? GI_PetTrail->GetSubsystem<UVPetFollowerSubsystem>()    : nullptr;
    UVOverworldFollowSubsystem* Trail = GI_PetTrail
        ? GI_PetTrail->GetSubsystem<UVOverworldFollowSubsystem>() : nullptr;

    if (NewState == EVGameFlowState::Combat
     || NewState == EVGameFlowState::ChapterTransition)
    {
        // Pets should not exist in the battle scene or during a level load.
        // DespawnAllPets() also calls RefreshPetSlots() to clear the trail slots.
        if (PetSub)
        {
            PetSub->DespawnAllPets();
        }

        // Discard the breadcrumb history so followers don't jump to stale positions
        // from the previous zone when they re-enter the world post-combat.
        if (Trail)
        {
            Trail->ClearHistory();
        }
    }
    else if (NewState == EVGameFlowState::Exploring)
    {
        // Returning to overworld exploration  -  spawn active pets and sync all trail slots.
        // SpawnActivePets() calls RefreshPetSlots() after creating the pet actors.
        if (PetSub)
        {
            PetSub->SpawnActivePets();
        }

        // Sync companion slots too  -  companion actors may have been freshly spawned
        // by VCompanionManager after a level transition and need their trail assignments.
        if (Trail)
        {
            Trail->RefreshCompanionSlots();
        }
    }
}

void UVGameFlowManager::SetChapter(int32 NewChapter)
{
    const int32 OldChapter = CurrentChapter;
    CurrentChapter = NewChapter;

    // Notify VDifficultySubsystem so chapter-scaling multipliers update.
    // VDifficultySubsystem uses 1-based indexing  -  we add 1 to convert.
    // Clamped to [1, TotalGameChapters (10)] as VDifficultySubsystem expects.
    UGameInstance* GI_Base = GetGameInstance();
    if (UVDifficultySubsystem* DiffSys = GI_Base ? GI_Base->GetSubsystem<UVDifficultySubsystem>() : nullptr)
    {
        const int32 DifficultyChapter = FMath::Clamp(NewChapter + 1, 1, ValdruunConstants::TotalGameChapters);
        DiffSys->SetCurrentChapter(DifficultyChapter);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGameFlowManager::SetChapter  -  VDifficultySubsystem not found. "
                 "Chapter scaling will not update for chapter %d."), NewChapter);
    }

    // Also push to AVValdruunGameState for in-level actor access.
    // SyncChapterToLevelSystems() is the explicit full sync; here we just do
    // the GameState portion since DifficultySubsystem was handled above.
    if (AVValdruunGameState* GS = GetGameState())
    {
        GS->SetCurrentChapter(NewChapter);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVGameFlowManager::SetChapter  -  Chapter %d → %d (%s)."),
        OldChapter, NewChapter, *GetChapterDisplayName(NewChapter));
}

void UVGameFlowManager::SyncChapterToLevelSystems()
{
    // Called in OnLevelLoaded() to ensure a freshly loaded level has the
    // correct chapter values in both VDifficultySubsystem and AVValdruunGameState.
    // SetChapter() does this same propagation but is only called on transitions.
    // SyncChapterToLevelSystems() re-pushes the current value after a level loads.

    UGameInstance* GI_Base = GetGameInstance();

    // Sync to VDifficultySubsystem (1-based chapter).
    if (UVDifficultySubsystem* DiffSys = GI_Base ? GI_Base->GetSubsystem<UVDifficultySubsystem>() : nullptr)
    {
        const int32 DifficultyChapter = FMath::Clamp(CurrentChapter + 1, 1, ValdruunConstants::TotalGameChapters);
        DiffSys->SetCurrentChapter(DifficultyChapter);
    }

    // Sync to AVValdruunGameState (0-based, for in-level actors).
    if (AVValdruunGameState* GS = GetGameState())
    {
        GS->SetCurrentChapter(CurrentChapter);
        GS->SetFlowState(CurrentFlowState);
    }
}

AVValdruunGameState* UVGameFlowManager::GetGameState() const
{
    // GetWorld() is available on all UGameInstanceSubsystems via the owning
    // game instance's world context. Returns nullptr during startup/shutdown.
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    // AGameStateBase::StaticClass() cast is safe  -  if the game mode wasn't set
    // correctly, this returns nullptr rather than crashing.
    return Cast<AVValdruunGameState>(World->GetGameState());
}

UVValdruunGameInstance* UVGameFlowManager::GetValdruunGameInstance() const
{
    // GetGameInstance() is available on all subsystems via the subsystem collection.
    UGameInstance* GI_Base = GetGameInstance();
    if (!GI_Base)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::GetValdruunGameInstance  -  GetGameInstance() returned null. "
                 "Check that UVValdruunGameInstance is set in Project Settings → Game Instance Class."));
        return nullptr;
    }

    UVValdruunGameInstance* GI = Cast<UVValdruunGameInstance>(GI_Base);
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGameFlowManager::GetValdruunGameInstance  -  GameInstance is not UVValdruunGameInstance. "
                 "Check Project Settings → Maps & Modes → Game Instance Class."));
    }

    return GI;
}
