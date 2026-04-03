#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VCompanionData.generated.h"

/**
 * EVApprovalTier
 *
 * The four invisible relationship stages for each companion.
 * The player NEVER sees these values or labels — they only observe the
 * behavioral changes they produce (new dialogue, willingness to share
 * secrets, campfire scenes unlocking, personal quest activation).
 *
 * Threshold values are defined in VGameConstants.h:
 *   Guarded → Open:   approval >= ApprovalThresholdOpen   (31)
 *   Open → Trusted:   approval >= ApprovalThresholdTrusted (61)
 *   Trusted → Bond:   approval >= ApprovalThresholdBond    (86)
 *
 * These map to GDD § 12: "approval system: invisible, behavioral indicators,
 * 4 threshold stages."
 */
UENUM(BlueprintType)
enum class EVApprovalTier : uint8
{
    Guarded     UMETA(DisplayName = "Guarded"),     // 0–30:  default state; companion cautious
    Open        UMETA(DisplayName = "Open"),         // 31–60: companion willing to talk
    Trusted     UMETA(DisplayName = "Trusted"),      // 61–85: shares secrets; personal quest available
    Bond        UMETA(DisplayName = "Bond")          // 86–100: full loyalty; Bond item craftable
};


/**
 * UVCompanionData
 *
 * A DataAsset defining one companion's static identity.
 * Create one DataAsset per companion in the Content Browser
 * (e.g. DA_Companion_Keth, DA_Companion_Seriva).
 *
 * This holds DESIGN-TIME data only — it never changes at runtime.
 * All runtime state (approval, whether recruited, active party status)
 * is managed by VCompanionManager and VApprovalSystem.
 *
 * THE 8 COMPANIONS (GDD § 12):
 *   Keth       — Firstaria (Tutorial)
 *   Seriva Thal — Tidegate (Ch. 2)
 *   Brother Voss — Irongate (Ch. 2)
 *   Sylara     — Dawnmere (Ch. 3)
 *   Cassin     — Duskfall (Ch. 3)
 *   Talvara Ash — Scorchwall (Ch. 4)
 *   Essa Windcall — Cloudfall (Ch. 4)
 *   Davan      — Fraterna (Ch. 5)
 *
 * GDD reference:  § 12 — Companion Roster
 * ARCHITECTURE.md ref: § 7 — Companion System
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVCompanionData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique companion identifier. Must match VCompanionIDs namespace.
     * Convention: exactly "Keth", "Seriva", "Voss", etc. (no spaces).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName CompanionID;

    /** The companion's displayed name (e.g., "Keth", "Seriva Thal"). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /**
     * Short biography shown on the party management screen.
     * One or two sentences max. Does not spoil their personal quest.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
              meta = (MultiLine = true))
    FText Biography;

    /**
     * Which story chapter this companion becomes recruitable.
     * 0 = Tutorial, 1 = Ch. 1, etc.
     * VCompanionManager uses this for validation.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
              meta = (ClampMin = "0", ClampMax = "8"))
    int32 RecruitChapter = 0;

    /**
     * The city where this companion is first encountered and can be recruited.
     * Matches an FName from VCityIDs namespace.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName RecruitCityID;


    // ─────────────────────────────────────────────────────────────────────
    // APPROVAL AXIS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * What this companion cares about — for designer reference only.
     * This text NEVER appears in the game UI (approval is invisible to players).
     * Used to guide writing of dialogue choices and quest rewards that
     * affect this companion's approval.
     *
     * Examples:
     *   Keth:    "Honesty, protecting the vulnerable, practical solutions"
     *   Seriva:  "Knowledge, patience, refusing to exploit the desperate"
     *   Voss:    "Mercy, redemption, non-violence when possible"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approval",
              meta = (MultiLine = true))
    FText ApprovalAxisDescription;


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT DEFAULTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The class this companion uses. Companions have fixed classes —
     * the player cannot change them (GDD § 12).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    EVClassType DefaultClass = EVClassType::Ruinedge;

    /**
     * Level this companion joins at. Scales with player level at
     * recruitment time if player is higher — VCompanionManager handles that logic.
     * This is the floor level if recruited early.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat",
              meta = (ClampMin = "1", ClampMax = "30"))
    int32 StartingLevel = 1;

    /**
     * Default battle row position for this companion's AI behavior.
     * Can be overridden by the player in party management.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    EVBattleRow DefaultBattleRow = EVBattleRow::Mid;


    // ─────────────────────────────────────────────────────────────────────
    // QUESTS & BOND
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The QuestID of this companion's personal quest.
     * Personal quests become available at Trusted approval tier.
     * Completing the personal quest enables the Bond Item recipe.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quests")
    FName PersonalQuestID;

    /**
     * The RecipeID of the craftable Bond Item for this companion.
     * Unlocked after the personal quest is completed.
     * Requires protagonist to be partied with this companion to use.
     * (GDD § 19: "Bond Items: 1 unique craftable item per companion")
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quests")
    FName BondItemRecipeID;

    /**
     * How many campfire scenes this companion has in the game (solo + pair scenes).
     * Out of TotalCampfireScenes (28) distributed across all 8 companions.
     * Designer reference — VCampfireSystem tracks actual scene IDs.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quests",
              meta = (ClampMin = "0"))
    int32 TotalCampfireSceneCount = 0;
};
