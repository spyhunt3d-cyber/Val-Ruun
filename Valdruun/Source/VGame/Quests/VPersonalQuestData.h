#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VPersonalQuestData.generated.h"

/**
 * FVPersonalQuestStage
 *
 * Defines one stage within a companion's personal quest.
 *
 * A personal quest is a sequence of stages. Each stage has an objective the player
 * must fulfill (tracked via a VQuestManager decision flag). When the objective flag
 * is set, VPersonalQuestTracker advances to the next stage and broadcasts the unlock
 * delegate so the companion can react in dialogue.
 *
 * Completing ALL stages marks the personal quest done and unlocks the Bond Item recipe.
 *
 * GDD § 12: "personal quests: Trusted tier activation, multi-stage, Bond Item reward."
 */
USTRUCT(BlueprintType)
struct FVPersonalQuestStage
{
    GENERATED_BODY()

    /**
     * Unique identifier for this stage within the companion's quest.
     * Convention: "CompanionID_StageN" (e.g. "Keth_Stage1", "Seriva_Stage3").
     * Used by VPersonalQuestTracker to identify which stage is active and
     * to broadcast to dialogue scripts so companions react correctly.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
    FName StageID;

    /**
     * Player-facing description of the stage's objective.
     * Shown in the Quest Journal under the companion's personal quest entry.
     * Keep it brief and evocative — not a walkthrough, a hint.
     *
     * Example: "Find the Foxfen clan's elder at the deep jungle ridge."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage",
              meta = (MultiLine = true))
    FText StageDescription;

    /**
     * The VQuestManager decision flag that must be set to consider this stage complete.
     * VPersonalQuestTracker listens to OnDecisionFlagChanged; when this flag is set
     * to any non-zero value, the stage is considered complete and the tracker advances.
     *
     * Example: "Keth_FoxfenElderFound" → 1 (set by the scene that completes the find).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
    FName ObjectiveFlag;

    /**
     * Flag written to VQuestManager when this stage completes and the next begins.
     * Permanent record that this stage ended — used to restore progress on load
     * and to gate dialogue reactions that only trigger after this stage.
     *
     * Example: "Keth_Stage1_Complete" → 1
     * Set to NAME_None for the final stage (completion is tracked separately).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
    FName NextStageFlag;

    /**
     * Approval points added to the companion when this stage is completed.
     * Added via VApprovalSystem::ModifyApproval() alongside the base reward
     * in VGameConstants::PersonalQuestStageBaseApprovalReward.
     *
     * Use 0 here to award only the base constant reward.
     * Use larger values (5–15) for emotionally significant stages like the final one.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage",
              meta = (ClampMin = "0"))
    int32 ApprovalReward = 0;
};


/**
 * UVPersonalQuestData
 *
 * A DataAsset defining a companion's complete personal quest.
 *
 * PERSONAL QUEST OVERVIEW (GDD § 12)
 * ─────────────────────────────────────
 * Each of the 8 companions has one personal quest. It unlocks when:
 *   • The companion is recruited.
 *   • The player's approval meets MinApprovalToUnlock (default: Open tier, 31).
 *   • The current chapter index meets RequiredChapter.
 *
 * The quest is a sequence of FVPersonalQuestStage entries. Each stage unlocks
 * and completes sequentially — the player cannot skip stages. Completing the
 * entire quest unlocks the CompletionReward Bond Item recipe.
 *
 * THE 8 COMPANION QUESTS (GDD § 12)
 * ────────────────────────────────────
 * Keth    — Find the Foxfen clan elder, deep Ferakhul jungle; confronts clan silence.
 * Seriva  — Thymerel tribunal investigation, Maren intelligence archive access.
 * Voss    — Ring Seven seal in Durmghal; recover Resonance artifacts for restitution.
 * Sylara  — Firstlight root-heart decision; expose the Radiant Queen's silence or keep it.
 * Cassin  — Deliver coalition dossier; navigate rival factions without compromise.
 * Talvara — Enter the Null Sanctum beneath Korratheum; face her own Veilbound history.
 * Essa    — Board Driftfall sky island (taken by Seraphveil); defeat Archon Syreth.
 * Davan   — Expose the Veilbound nobles in Fraterna's court; clear his name.
 *
 * COMPLETION REWARD
 * ──────────────────
 * CompletionReward is a RecipeID set in VGameConstants::BondItem_* or authored
 * in the crafting DataTable (Phase 48). VPersonalQuestTracker sets a decision flag
 * and calls the crafting system to unlock the recipe on quest completion.
 *
 * GDD reference: § 12 — Companion Roster, § 19 — Bond Items
 * Phase 54
 */
UCLASS(BlueprintType)
class VGAME_API UVPersonalQuestData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // COMPANION LINK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The companion this quest belongs to.
     * Must match a key in VCompanionIDs namespace (e.g. "Keth", "Seriva").
     * VPersonalQuestTracker uses this to map DataAssets to companions.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName CompanionID;


    // ─────────────────────────────────────────────────────────────────────
    // STAGES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Ordered sequence of quest stages. The player must complete them in order.
     * VPersonalQuestTracker tracks which stage is active via ActiveStages.
     *
     * Minimum 1 stage. Most companion quests use 3–4 stages.
     * The final stage's NextStageFlag should be set to NAME_None; completion
     * is detected when the last stage's ObjectiveFlag is set.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stages")
    TArray<FVPersonalQuestStage> QuestStages;


    // ─────────────────────────────────────────────────────────────────────
    // UNLOCK CONDITIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Minimum raw approval value (0–100) required to unlock this personal quest.
     * Default: 31 (ApprovalThresholdOpen / VGameConstants::PersonalQuestDefaultMinApproval).
     * GDD § 12 specifies Trusted (61+) for personal quest activation — set this to
     * VGameConstants::ApprovalThresholdTrusted (61) for most companions.
     * The field is per-asset so a designer can lower the threshold for prologue companions.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock",
              meta = (ClampMin = "0", ClampMax = "100"))
    int32 MinApprovalToUnlock = 31;  // Matches VGameConstants::PersonalQuestDefaultMinApproval

    /**
     * Minimum chapter index (0-based) the story must have reached before this
     * quest can unlock. Prevents companion quests from triggering before the
     * companion has been given enough story context.
     *
     * Examples: Keth = Chapter 4, Essa = Chapter 3, Talvara = Chapter 5.
     * 0 = available from the Prologue onward (not recommended for any companion).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock",
              meta = (ClampMin = "0", ClampMax = "9"))
    int32 RequiredChapter = 0;


    // ─────────────────────────────────────────────────────────────────────
    // REWARD
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The crafting RecipeID that is unlocked when all stages of this quest are complete.
     * This is the companion's Bond Item recipe (GDD § 19).
     *
     * The recipe must exist in the crafting DataTable (Phase 48 integration).
     * VPersonalQuestTracker calls the crafting system to unlock it and sets a
     * decision flag in VQuestManager ("CompanionID_PersonalQuestDone" → 1).
     *
     * Example: "BondItem_Keth_Recipe", "BondItem_Seriva_Recipe"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reward")
    FName CompletionReward;
};
