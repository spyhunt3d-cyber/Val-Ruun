#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VQuestData.generated.h"


// =============================================================================
// PHASE 107 — Quest Waypoint Data
// =============================================================================

/**
 * FVQuestObjectiveLocation
 *
 * Per-objective location hint for the quest waypoint system.
 * One entry per objective in VQuestData::ObjectiveIDs.
 *
 * This struct is data-only — the waypoint actor is a separate level-placed
 * AVQuestWaypointActor. This struct tells VQuestWaypointSubsystem WHICH actor
 * to show for a given objective by matching WaypointActorID (a tag set on the
 * level actor in the editor).
 *
 * ZONE HINT
 * ──────────
 * WaypointZoneID indicates which zone the objective is in. If the player is in
 * a different zone, the HUD shows a zone-name hint ("Head to Fraterna") instead
 * of a directional arrow. When the zones match, the arrow is shown.
 *
 * NONE-CASE
 * ──────────
 * If WaypointActorID is NAME_None, the objective has no waypoint (e.g. open-ended
 * "explore" objectives). VQuestWaypointSubsystem hides the arrow entirely.
 *
 * Phase 107 — Quest Waypoint System
 */
USTRUCT(BlueprintType)
struct FVQuestObjectiveLocation
{
    GENERATED_BODY()

    /**
     * Matches the WaypointID tag set on an AVQuestWaypointActor in the level.
     * VQuestWaypointSubsystem iterates actors with tag "QuestWaypoint" and shows
     * the one whose WaypointID == this value.
     * NAME_None = no waypoint for this objective.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
    FName WaypointActorID;

    /**
     * Zone the objective is located in (from VZoneIDs namespace).
     * Compared to the player's current zone:
     *   • Same zone → show the directional arrow in the HUD compass.
     *   • Different zone → show the ZoneHintName text instead of the arrow.
     * Empty = always show the arrow (objective is accessible from any zone).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
    FName WaypointZoneID;

    /**
     * Human-readable zone hint shown when the player is in the wrong zone.
     * e.g. "Head to Fraterna" or "Travel to the Rimvael Highlands".
     * Shown in the quest tracker widget and compass HUD.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
    FText ZoneHintName;
};

/**
 * Quest / commission tier — determines XP reward range, gold reward range,
 * and the minimum Unveiled Rank required to accept it from the Guild Post.
 *
 * GDD § 5.1 XP by tier:
 *   Iron       = 200 XP (fixed)
 *   Bronze     = 350–600 XP
 *   Silver     = 800–1,200 XP
 *   Gold       = 2,000–3,500 XP
 *   Black Mark = 4,000–6,000 XP (highest-risk, guild-exclusive)
 */
UENUM(BlueprintType)
enum class EVQuestTier : uint8
{
    Iron        UMETA(DisplayName = "Iron"),        // Rank 1 — beginner commissions
    Bronze      UMETA(DisplayName = "Bronze"),      // Rank 2
    Silver      UMETA(DisplayName = "Silver"),      // Rank 3
    Gold        UMETA(DisplayName = "Gold"),        // Rank 4
    BlackMark   UMETA(DisplayName = "Black Mark")  // Rank 5 — Black Market access
};

/**
 * UVQuestData
 *
 * A DataAsset that defines one quest or guild commission.
 * Create one instance per quest in the Content Browser
 * (e.g. DA_Quest_TheMissingMiller, DA_Quest_SealRingSeven).
 *
 * QUEST vs COMMISSION
 * ─────────────────────
 * Story quests and side quests are both UVQuestData assets.
 * bIsGuildCommission = true marks commissions the player takes from VGuildPost.
 * Story quests are started by VQuestManager::StartQuest() from event callbacks,
 * not by player selection.
 *
 * FLAG SYSTEM
 * ────────────
 * PrerequisiteFlags: All listed flag conditions must be satisfied before
 *   this quest can start (checked by VQuestManager::CanStartQuest()).
 * FlagsSetOnComplete: These flags are written to VQuestManager::DecisionFlags
 *   when the quest is marked complete. Include True Ending progression flags here.
 *
 * OBJECTIVES
 * ───────────
 * ObjectiveIDs is a flat list of FNames (e.g. "TalkToBram", "FindMiller").
 * VQuestManager::CompleteObjective() marks each one done.
 * The quest completes automatically once all objectives are done
 * (handled in VQuestManager, not here — this is pure data).
 *
 * GDD reference:       §§ 5.1, 8.2 — Quest XP, Economy
 * ARCHITECTURE.md ref: § 6 — VQuestData
 */
UCLASS(BlueprintType)
class VGAME_API UVQuestData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this quest. Matches the FName key used in
     * VQuestManager's ActiveQuests and CompletedQuests sets.
     * Convention: "QuestName_PascalCase" (e.g. "TheMissingMiller")
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName QuestID;

    /** Display name shown in the quest journal UI. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /** Flavor description shown in the quest journal below the title. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
              meta = (MultiLine = true))
    FText Description;

    /**
     * Quest tier — controls XP rewards and, for guild commissions, the
     * minimum Unveiled Rank needed to accept it.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVQuestTier Tier = EVQuestTier::Iron;

    /**
     * True if this quest is a guild commission that appears on the Guild Post
     * board and can be accepted/declined by the player.
     * False = story quest or side quest, started by script events.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    bool bIsGuildCommission = false;


    // ─────────────────────────────────────────────────────────────────────
    // OBJECTIVES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Ordered list of objective FNames that must be completed to finish the quest.
     * VQuestManager::CompleteObjective() checks these one by one.
     * e.g. { "TalkToBram", "FindMiller", "ReturnToPost" }
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objectives")
    TArray<FName> ObjectiveIDs;

    /**
     * User-readable descriptions for each objective, indexed to ObjectiveIDs.
     * Used by the quest journal widget to display "what to do next."
     * Must have the same count as ObjectiveIDs.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objectives")
    TArray<FText> ObjectiveDescriptions;


    // ─────────────────────────────────────────────────────────────────────
    // FLAG SYSTEM
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Prerequisite flags that must ALL be satisfied before this quest can start.
     * Map of FlagName -> RequiredValue (e.g. "KaelsEmber_Obtained" -> 1).
     * VQuestManager::CanStartQuest() checks all entries against DecisionFlags.
     * Empty map means no prerequisites (quest can start immediately when triggered).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flags")
    TMap<FName, int32> PrerequisiteFlags;

    /**
     * Flags written to VQuestManager::DecisionFlags when this quest completes.
     * Map of FlagName -> ValueToSet.
     * Use this to set True Ending progression flags (e.g. "KaelBossFight_Path" -> 2).
     * VQuestManager::MarkQuestComplete() applies all entries in this map.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flags")
    TMap<FName, int32> FlagsSetOnComplete;


    // ─────────────────────────────────────────────────────────────────────
    // REWARDS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * XP granted to all active party members on completion.
     * Should match the GDD tier ranges (VGameConstants.h: QuestXP_*).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards",
              meta = (ClampMin = "0"))
    int32 XPReward = 0;

    /** Gold rewarded on completion. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards",
              meta = (ClampMin = "0"))
    int32 GoldReward = 0;

    /**
     * Unveiled Marks rewarded on completion (0 for non-guild quests).
     * Unveiled Marks are the guild-exclusive currency (GDD § 8.1).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards",
              meta = (ClampMin = "0"))
    int32 UnveiledMarksReward = 0;

    /**
     * City standing delta applied to the given city on completion.
     * Map of CityID (from VCityIDs namespace) -> standing points delta.
     * e.g. { "Fraterna" -> +5 } increases Fraterna standing by 5 points.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards")
    TMap<FName, int32> StandingRewards;


    // ─────────────────────────────────────────────────────────────────────
    // GUILD COMMISSION SETTINGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Minimum Unveiled Rank required to accept this commission from the Guild Post.
     * 0 = accessible to all | 1 = Iron rank | 5 = Black Mark rank.
     * Only meaningful when bIsGuildCommission == true.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guild",
              meta = (ClampMin = "0", ClampMax = "5", EditCondition = "bIsGuildCommission"))
    int32 MinUnveiledRank = 0;

    /**
     * True if this commission requires access to the Unveiled's Black Market
     * (Unveiled Rank 5 only). Only meaningful when bIsGuildCommission == true.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guild",
              meta = (EditCondition = "bIsGuildCommission"))
    bool bRequiresBlackMarketAccess = false;


    // ─────────────────────────────────────────────────────────────────────
    // WAYPOINTS (Phase 107)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Per-objective location hints for the quest waypoint system.
     * Indexed in parallel with ObjectiveIDs — entry [i] belongs to ObjectiveIDs[i].
     * Empty or mismatched entries (shorter than ObjectiveIDs) are treated as
     * NAME_None (no waypoint for that objective).
     *
     * VQuestWaypointSubsystem reads this array when an objective advances to
     * determine which AVQuestWaypointActor to show and whether to display a
     * zone-change hint instead of the directional arrow.
     *
     * Fill these in the editor on each DA_Quest_* DataAsset. Leave
     * WaypointActorID as NAME_None for objectives with no map marker
     * (e.g. "Wait until nightfall", open exploration objectives).
     *
     * Phase 107 — Quest Waypoint System
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoints")
    TArray<FVQuestObjectiveLocation> ObjectiveLocations;
};
