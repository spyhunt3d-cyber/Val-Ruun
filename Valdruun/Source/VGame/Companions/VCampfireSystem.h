#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VCompanionData.h"
#include "VCampfireSystem.generated.h"

/**
 * FVCampfireScene
 *
 * Defines one campfire scene — a short narrative vignette that plays
 * after an inn rest when all conditions are met.
 *
 * SCENE TYPES:
 *   Solo scenes:  One specific companion speaks with the protagonist.
 *   Pair scenes:  Two companions interact together (protagonist watches/joins).
 *
 * Pair scenes use CompanionID_A as the primary speaker and CompanionID_B
 * as the secondary. Leave CompanionID_B as None for a solo scene.
 *
 * CONDITION CHECKS (evaluated by VCampfireSystem::GetEligibleScene()):
 *   1. Scene has not been played already (HasScenePlayed == false)
 *   2. CompanionID_A is in the active party or on the bench (recruited)
 *   3. CompanionID_B is also recruited (for pair scenes)
 *   4. Protagonist's approval with CompanionID_A meets MinApprovalTier
 *   5. Any prerequisite quest flag (PrerequisiteQuestID) is completed
 */
USTRUCT(BlueprintType)
struct FVCampfireScene
{
    GENERATED_BODY()

    /** Unique identifier for this scene. Convention: "CompanionName_Scene_NN" */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scene")
    FName SceneID;

    /**
     * Primary companion in this scene (always required).
     * For pair scenes, this companion is the "speaker" or scene initiator.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scene")
    FName CompanionID_A;

    /**
     * Secondary companion for pair scenes. None = solo scene.
     * Both companions must be recruited for a pair scene to trigger.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scene")
    FName CompanionID_B;

    /**
     * Minimum approval tier with CompanionID_A required to unlock this scene.
     * Most early scenes require Guarded (0), later ones require Open or Trusted.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scene")
    EVApprovalTier MinApprovalTier = EVApprovalTier::Guarded;

    /**
     * Optional: a quest that must be completed before this scene can trigger.
     * None = no prerequisite quest. Used for scenes that follow story events.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scene")
    FName PrerequisiteQuestID;

    /**
     * Optional: a quest that must NOT be completed (scene closes after this quest).
     * Used for scenes that become irrelevant after a story point.
     * None = no expiry quest.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scene")
    FName ExpiryQuestID;
};


// Broadcast when a campfire scene is selected to play.
// The scene renderer (Blueprint, Sequencer, dialogue system) listens and plays the scene.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCampfireSceneTriggered, FName, SceneID);

/**
 * UVCampfireSystem
 *
 * A UGameInstanceSubsystem that manages all campfire/inn-rest narrative scenes.
 *
 * 28 TOTAL SCENES (GDD § 12)
 * ───────────────────────────
 * Each scene is a short vignette that plays after an inn rest.
 * Scenes are distributed across all 8 companions — some are solo
 * (companion + protagonist), others are pair scenes (two companions interact).
 *
 * HOW SCENES TRIGGER
 * ───────────────────
 * When the player rests at an inn, the game calls TriggerInnRest().
 * VCampfireSystem evaluates all registered scenes and selects the highest-
 * priority eligible one. Priority is:
 *   1. Scenes with a PrerequisiteQuestID (story-triggered) — these are urgent
 *   2. Earlier-registered scenes (designers list them in priority order)
 * Only ONE scene plays per inn rest. The rest wait for the next inn visit.
 *
 * SCENE REGISTRATION
 * ───────────────────
 * All 28 scenes are registered in order via RegisterScene() — called by
 * the game's initialization Blueprint or a data table in the Content Browser.
 * The order of registration = priority order (first eligible scene wins).
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager stores PlayedScenes (TSet<FName>) to prevent replaying scenes.
 *
 * GDD reference:       § 12 — "Campfire scenes: 28 total across all companion pairs"
 * ARCHITECTURE.md ref: § 7 — VCampfireSystem
 */
UCLASS()
class VGAME_API UVCampfireSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Clears played scene history and registered scene list.
     * The game initialization Blueprint re-registers all 28 scenes after this.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // SCENE REGISTRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a campfire scene definition with the system.
     * Call this once per scene during game initialization, in priority order.
     * All 28 scenes must be registered before any inn rest can trigger them.
     *
     * Registration order determines priority — when multiple scenes are eligible
     * on the same inn rest, the first registered eligible scene wins.
     *
     * @param Scene  The campfire scene definition to register.
     */
    UFUNCTION(BlueprintCallable, Category = "Campfire")
    void RegisterScene(const FVCampfireScene& Scene);

    /**
     * Returns how many scenes have been registered so far.
     * Used for validation — should equal TotalCampfireScenes (28) at game start.
     */
    UFUNCTION(BlueprintPure, Category = "Campfire")
    int32 GetRegisteredSceneCount() const;


    // ─────────────────────────────────────────────────────────────────────
    // INN REST TRIGGER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by the inn rest system when the player sleeps at an inn.
     * Evaluates all registered scenes and triggers the first eligible one.
     * Broadcasts OnCampfireSceneTriggered if any scene qualifies.
     *
     * Returns true if a scene was triggered (so the inn system knows to
     * show the campfire cutscene UI before the rest transition).
     *
     * @param RecruitedCompanions  All recruited companion IDs (for eligibility check).
     * @param ActiveParty          Companions currently in the active party.
     * @return                     True if a campfire scene was triggered.
     */
    UFUNCTION(BlueprintCallable, Category = "Campfire")
    bool TriggerInnRest(const TArray<FName>& RecruitedCompanions,
                        const TArray<FName>& ActiveParty);

    /**
     * Convenience overload — gathers recruited and active party IDs from
     * VCompanionManager automatically, then calls TriggerInnRest().
     *
     * Use this from the inn rest Blueprint so you don't need to manually
     * query VCompanionManager first. Identical behaviour to TriggerInnRest()
     * with the data fetched from the live party state.
     *
     * Returns true if a campfire scene was triggered (same as TriggerInnRest).
     */
    UFUNCTION(BlueprintCallable, Category = "Campfire")
    bool TriggerInnRestFromCurrentParty();


    // ─────────────────────────────────────────────────────────────────────
    // SCENE STATE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the given scene has already been played.
     * Played scenes are never shown again.
     *
     * @param SceneID  The scene to check.
     */
    UFUNCTION(BlueprintPure, Category = "Campfire")
    bool HasScenePlayed(FName SceneID) const;

    /**
     * Returns how many campfire scenes have been played in total.
     * Used for the save file summary and achievement tracking.
     */
    UFUNCTION(BlueprintPure, Category = "Campfire")
    int32 GetPlayedSceneCount() const;

    /**
     * Returns how many campfire scenes for a specific companion have been played.
     * "Family" achievement (Bond with all 8) uses this indirectly.
     *
     * @param CompanionID  The companion to count played scenes for.
     */
    UFUNCTION(BlueprintPure, Category = "Campfire")
    int32 GetPlayedSceneCountForCompanion(FName CompanionID) const;

    /**
     * Returns the IDs of all scenes that have been played.
     * VSaveManager uses this to serialize scene history.
     */
    UFUNCTION(BlueprintPure, Category = "Campfire")
    TArray<FName> GetAllPlayedSceneIDs() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Restore played scene history from a save file.
     * The registered scene list is rebuilt at game start (not saved),
     * so only the played set needs to be restored.
     *
     * @param SavedPlayedScenes  IDs of all scenes already played at save time.
     */
    UFUNCTION(BlueprintCallable, Category = "Campfire")
    void RestoreFromSaveData(const TArray<FName>& SavedPlayedScenes);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a campfire scene is selected to trigger.
     * The scene renderer (Sequencer, dialogue Blueprint) listens and plays it.
     * The scene is marked played BEFORE broadcasting, so listeners see accurate state.
     */
    UPROPERTY(BlueprintAssignable, Category = "Campfire")
    FOnCampfireSceneTriggered OnCampfireSceneTriggered;


private:

    /**
     * All registered campfire scenes, in priority order.
     * Populated at game start via RegisterScene(). Not persisted in saves.
     */
    TArray<FVCampfireScene> RegisteredScenes;

    /**
     * All scene IDs that have been played.
     * TSet for O(1) HasScenePlayed() lookups.
     * This IS persisted in saves.
     */
    UPROPERTY()
    TSet<FName> PlayedScenes;

    /**
     * Evaluate whether a single scene is currently eligible to play.
     * Checks: not played, CompanionID_A recruited, CompanionID_B recruited (pair),
     * approval tier met, prerequisite quest done, expiry quest not done.
     *
     * @param Scene                The scene to evaluate.
     * @param RecruitedCompanions  All recruited companion IDs.
     * @param ActiveParty          Active party companion IDs (not used for gating
     *                             but passed for future in-party-only scenes).
     * @return                     True if this scene should be triggered now.
     */
    bool IsSceneEligible(const FVCampfireScene& Scene,
                         const TArray<FName>& RecruitedCompanions,
                         const TArray<FName>& ActiveParty);

    /**
     * Mark a scene as played and broadcast the trigger delegate.
     *
     * @param Scene  The scene that is playing.
     */
    void MarkAndBroadcastScene(const FVCampfireScene& Scene);
};
