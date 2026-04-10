#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VPersonalQuestData.h"
#include "VPersonalQuestTracker.generated.h"

// Forward declarations — full headers in .cpp only.
class UVApprovalSystem;
class UVCompanionManager;
class UVChapterStateMachine;
class UVQuestManager;

// Broadcast when a companion's personal quest becomes active for the first time,
// or when a new stage within the quest unlocks. The dialogue system binds here
// so companions can acknowledge their quest with context-appropriate lines.
// CompanionID: which companion. Stage: the stage that just became available.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPersonalQuestStageUnlocked,
    FName, CompanionID,
    FVPersonalQuestStage, Stage);

// Broadcast when a companion's entire personal quest is completed.
// CompanionID: which companion. RewardRecipeID: the Bond Item recipe now unlocked.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPersonalQuestCompleted,
    FName, CompanionID,
    FName, RewardRecipeID);


/**
 * UVPersonalQuestTracker
 *
 * A UGameInstanceSubsystem that monitors and advances all 8 companion personal quests.
 *
 * WHAT THIS MANAGES (GDD § 12)
 * ─────────────────────────────
 * Each of the 8 companions has one multi-stage personal quest. This subsystem:
 *   • Holds UVPersonalQuestData DataAssets registered by Blueprints at game start.
 *   • Monitors unlock conditions (approval + chapter + recruitment).
 *   • Advances stages automatically when a stage's ObjectiveFlag is set in VQuestManager.
 *   • Grants approval rewards and sets completion flags when stages complete.
 *   • Unlocks Bond Item recipes on full quest completion.
 *   • Broadcasts delegates so the dialogue system reacts immediately.
 *
 * THE 8 COMPANION PERSONAL QUESTS (GDD § 12)
 * ─────────────────────────────────────────────
 * Each quest has a unique narrative arc but follows the same stage-completion
 * pattern. Companion, chapter, and stage details:
 *
 *   Keth    (Ch.4) — Find the Foxfen clan elder in the deep Ferakhul jungle.
 *                     Confronts the clan's silence about Null convergence.
 *   Seriva  (Ch.2) — Thymerel tribunal investigation; access Maren intelligence archive.
 *                     Uncovers who authorized the archive redactions.
 *   Voss    (Ch.2) — Recover the Ring Seven seal in Durmghal; restore Resonance artifacts.
 *                     Faces the monks he once served before his exile.
 *   Sylara  (Ch.3) — Firstlight root-heart decision; expose the Radiant Queen's silence
 *                     or keep it hidden to protect the kingdom's stability.
 *   Cassin  (Ch.3) — Deliver the coalition dossier without routing it through a single
 *                     government. Navigate rival factions who each want exclusive control.
 *   Talvara (Ch.5) — Enter the Null Sanctum beneath Korratheum; confront her own
 *                     Veilbound history and decide whether to destroy or seal it.
 *   Essa    (Ch.3) — Board Driftfall sky island (secretly taken by the Seraphveil)
 *                     and defeat Archon Syreth in the hidden Veil Commander base.
 *   Davan   (Ch.1) — Expose the Veilbound nobles embedded in Fraterna's Royal Court;
 *                     clear his name and reclaim his position in Selmyran intelligence.
 *
 * UNLOCK CONDITIONS
 * ──────────────────
 * A personal quest unlocks when ALL are true:
 *   1. The companion is recruited (VCompanionManager::IsRecruited()).
 *   2. The companion's approval meets UVPersonalQuestData::MinApprovalToUnlock.
 *   3. The current chapter index >= UVPersonalQuestData::RequiredChapter.
 *
 * CheckUnlockConditions() runs on ApprovalTierChanged and ChapterChanged events
 * so the check is event-driven, not polled every frame.
 *
 * STAGE ADVANCEMENT
 * ──────────────────
 * Each stage has an ObjectiveFlag (FName). When VQuestManager::SetFlag() writes
 * that flag to a non-zero value, HandleDecisionFlagChanged() fires and advances
 * the companion's quest to the next stage. AdvanceStage() writes the stage's
 * NextStageFlag in VQuestManager and grants the approval reward.
 *
 * COMPLETION AND BOND ITEM
 * ─────────────────────────
 * When the last stage's ObjectiveFlag is set, VPersonalQuestTracker:
 *   1. Sets "CompanionID_PersonalQuestDone" → 1 in VQuestManager.
 *   2. Broadcasts OnPersonalQuestCompleted with the Bond Item recipe ID.
 *   3. The crafting system (listening to this delegate or checking the flag)
 *      makes the Bond Item recipe available in the crafting menu.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager serializes ActiveStages (TMap<FName, FName>) and CompletedPersonalQuests.
 *
 * GDD reference: § 12 — Companion Roster, § 19 — Bond Items
 * Phase 54
 */
UCLASS()
class VGAME_API UVPersonalQuestTracker : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Binds to VApprovalSystem::OnApprovalTierChanged and
     * VChapterStateMachine::OnChapterChanged so unlock checks are event-driven.
     * Also binds to VQuestManager::OnDecisionFlagChanged to detect stage completions.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Removes all dynamic delegate bindings before destruction.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // REGISTRATION — called at game start from Blueprint
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a companion's UVPersonalQuestData DataAsset with this tracker.
     * Called at game start from the game's Blueprint manager (or a BeginPlay
     * subsystem bootstrap). Must be called once per companion before any
     * unlock checks will work for that companion.
     *
     * Overwrites any previously registered data for the same CompanionID —
     * safe to call from BeginPlay without a prior-registration check.
     *
     * @param QuestData  The DataAsset for one companion's personal quest.
     *                   CompanionID must match VCompanionIDs namespace.
     */
    UFUNCTION(BlueprintCallable, Category = "Personal Quests")
    void RegisterPersonalQuestData(UVPersonalQuestData* QuestData);


    // ─────────────────────────────────────────────────────────────────────
    // UNLOCK CHECKING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Test all 8 companions and unlock any personal quests that are newly eligible.
     * A quest becomes eligible when the companion is recruited, their approval
     * meets MinApprovalToUnlock, and the current chapter meets RequiredChapter.
     *
     * Called automatically from OnApprovalTierChanged and OnChapterChanged.
     * Can also be called manually (e.g. after loading a save) to force-check.
     */
    UFUNCTION(BlueprintCallable, Category = "Personal Quests")
    void CheckUnlockConditions();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if a companion's personal quest is currently active
     * (unlocked and at least Stage 1 reached, not yet complete).
     *
     * @param CompanionID  The companion to check.
     */
    UFUNCTION(BlueprintPure, Category = "Personal Quests")
    bool IsPersonalQuestActive(FName CompanionID) const;

    /**
     * Returns true if a companion's personal quest has been fully completed.
     * (All stages done, Bond Item recipe unlocked.)
     *
     * @param CompanionID  The companion to check.
     */
    UFUNCTION(BlueprintPure, Category = "Personal Quests")
    bool IsPersonalQuestComplete(FName CompanionID) const;

    /**
     * Returns the current active stage for a companion's personal quest.
     * The returned struct is invalid (empty StageID = NAME_None) if the quest
     * is not yet active or is already completed.
     *
     * Use IsPersonalQuestActive() before calling this to avoid acting on an
     * invalid stage.
     *
     * @param CompanionID  The companion to query.
     */
    UFUNCTION(BlueprintPure, Category = "Personal Quests")
    FVPersonalQuestStage GetCurrentStage(FName CompanionID) const;

    /**
     * Returns all companion IDs whose personal quests are currently active.
     * Used by the Quest Journal UI to show a "Companion Quest" section.
     */
    UFUNCTION(BlueprintPure, Category = "Personal Quests")
    TArray<FName> GetActivePersonalQuestCompanionIDs() const;

    /**
     * Returns all companion IDs whose personal quests have been completed.
     * VSaveManager calls this to serialize CompletedPersonalQuests.
     */
    UFUNCTION(BlueprintPure, Category = "Personal Quests")
    TArray<FName> GetCompletedPersonalQuestCompanionIDs() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore personal quest progress from a save file.
     * Called by VSaveManager on load. Does NOT re-trigger delegates or
     * re-grant approval rewards — the save captured the settled state.
     *
     * @param SavedActiveStages   TMap of CompanionID → active StageID.
     *                            NAME_None value means the quest is unlocked
     *                            but the first stage is not yet started.
     * @param SavedCompleted      CompanionIDs whose quests were fully done.
     */
    UFUNCTION(BlueprintCallable, Category = "Personal Quests")
    void RestoreFromSaveData(const TMap<FName, FName>& SavedActiveStages,
                             const TArray<FName>& SavedCompleted);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a companion's personal quest stage becomes available.
     * Fires for the initial unlock (Stage 1) and for every subsequent stage.
     * The dialogue system binds here so companions comment on their quest status.
     */
    UPROPERTY(BlueprintAssignable, Category = "Personal Quests")
    FOnPersonalQuestStageUnlocked OnPersonalQuestStageUnlocked;

    /**
     * Broadcast when a companion's entire personal quest is complete.
     * The crafting system (or a dedicated Bond Item listener) binds here to
     * unlock the Bond Item recipe in the crafting menu.
     */
    UPROPERTY(BlueprintAssignable, Category = "Personal Quests")
    FOnPersonalQuestCompleted OnPersonalQuestCompleted;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * One DataAsset per companion, registered via RegisterPersonalQuestData().
     * Key = CompanionID. Value = the quest definition asset.
     * All 8 should be registered before any unlock checks are meaningful.
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVPersonalQuestData>> QuestDataMap;

    /**
     * Current active stage ID for each companion whose quest is in progress.
     * Key = CompanionID. Value = StageID of the active (uncompleted) stage.
     * A companion that has had their quest unlocked but not yet advanced has
     * their first stage ID stored here immediately at unlock.
     *
     * Serialized by VSaveManager via GetAllActiveStages().
     */
    UPROPERTY()
    TMap<FName, FName> ActiveStages;

    /**
     * Set of CompanionIDs whose personal quests are fully completed.
     * TSet for O(1) IsPersonalQuestComplete() lookups.
     */
    UPROPERTY()
    TSet<FName> CompletedPersonalQuests;

    /**
     * Set of CompanionIDs whose quests have been unlocked (stage 1 fired).
     * Used to prevent re-unlocking an already-active quest on repeated
     * CheckUnlockConditions() calls.
     */
    UPROPERTY()
    TSet<FName> UnlockedCompanions;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to unlock the personal quest for one companion.
     * Checks recruitment, approval, and chapter conditions. If all are met and
     * the quest has not already been unlocked, starts Stage 1 and broadcasts
     * OnPersonalQuestStageUnlocked.
     *
     * @param CompanionID  The companion to try to unlock.
     */
    void TryUnlockPersonalQuest(FName CompanionID);

    /**
     * Advance a companion's personal quest to the next stage after the current
     * stage's ObjectiveFlag was detected as set.
     *
     * If the current stage is the final one, calls FinalizePersonalQuest().
     * Otherwise: sets NextStageFlag in VQuestManager, updates ActiveStages,
     * grants approval reward, and broadcasts OnPersonalQuestStageUnlocked.
     *
     * @param CompanionID    The companion advancing.
     * @param CompletedStage The stage that just completed.
     * @param QuestData      The companion's quest DataAsset (for stage list access).
     */
    void AdvanceStage(FName CompanionID,
                      const FVPersonalQuestStage& CompletedStage,
                      UVPersonalQuestData* QuestData);

    /**
     * Called when the last stage of a companion's personal quest is completed.
     * Marks the quest complete, sets the "CompanionID_PersonalQuestDone" flag
     * in VQuestManager, and broadcasts OnPersonalQuestCompleted.
     *
     * @param CompanionID  The companion whose quest finished.
     * @param QuestData    The quest DataAsset (for CompletionReward).
     */
    void FinalizePersonalQuest(FName CompanionID, UVPersonalQuestData* QuestData);

    /**
     * Handler bound to UVApprovalSystem::OnApprovalTierChanged.
     * Calls CheckUnlockConditions() so quests unlock as soon as approval crosses
     * the required tier — no polling needed.
     *
     * @param CompanionID  The companion whose approval tier changed.
     * @param OldTier      Previous approval tier (unused).
     * @param NewTier      New approval tier (unused — CheckUnlockConditions re-reads).
     */
    UFUNCTION()
    void HandleApprovalTierChanged(FName CompanionID,
                                   EVApprovalTier OldTier,
                                   EVApprovalTier NewTier);

    /**
     * Handler bound to UVChapterStateMachine::OnChapterChanged.
     * Calls CheckUnlockConditions() so quests with RequiredChapter = NewChapterIndex
     * unlock immediately when the chapter advances.
     *
     * @param OldChapterIndex  Chapter before transition (unused).
     * @param NewChapterIndex  Chapter after transition (unused).
     */
    UFUNCTION()
    void HandleChapterChanged(int32 OldChapterIndex, int32 NewChapterIndex);

    /**
     * Handler bound to UVQuestManager::OnDecisionFlagChanged.
     * Checks whether the changed flag matches any active companion stage's
     * ObjectiveFlag. If it does, calls AdvanceStage() for that companion.
     *
     * @param FlagName  The flag that was set.
     * @param NewValue  The new flag value (only non-zero values trigger advancement).
     */
    UFUNCTION()
    void HandleDecisionFlagChanged(FName FlagName, int32 NewValue);

    // ─── Subsystem accessors ───────────────────────────────────────────

    /** Returns UVApprovalSystem or nullptr with error log. */
    UVApprovalSystem* GetApprovalSystem() const;

    /** Returns UVCompanionManager or nullptr with error log. */
    UVCompanionManager* GetCompanionManager() const;

    /** Returns UVChapterStateMachine or nullptr with error log. */
    UVChapterStateMachine* GetChapterStateMachine() const;

    /** Returns UVQuestManager or nullptr with error log. */
    UVQuestManager* GetQuestManager() const;
};
