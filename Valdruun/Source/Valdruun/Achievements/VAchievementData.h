#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "VTypes.h"
#include "VAchievementData.generated.h"


// =============================================================================
// ACHIEVEMENT ID NAMESPACE
//
// Use these constants when referencing achievements from C++.
// Never use raw string literals — typos create silent failures.
// The matching DataAsset instances are named DA_Ach_FirstLight, etc.
// =============================================================================

namespace VAchievementIDs
{
    // Story — completing the main narrative milestones.
    const FName FirstLight          = FName("Ach_FirstLight");
    const FName TheUnveiled         = FName("Ach_TheUnveiled");

    // Choice — major decision outcomes.
    const FName CleanHands          = FName("Ach_CleanHands");
    const FName TheHardWay          = FName("Ach_TheHardWay");

    // Relationship — companion approval milestones.
    const FName AKitNamedKeth       = FName("Ach_AKitNamedKeth");
    const FName FullHouse           = FName("Ach_FullHouse");
    const FName Trusted             = FName("Ach_Trusted");
    const FName Family              = FName("Ach_Family");

    // Combat — battle-specific feats.
    const FName TheSeven            = FName("Ach_TheSeven");
    const FName MercyBreak          = FName("Ach_MercyBreak");
    const FName VorynsBlindSpot     = FName("Ach_VorynsBlindSpot");

    // Exploration — world discovery and collection.
    const FName ResonanceScholar    = FName("Ach_ResonanceScholar");
    const FName MemoryKeeper        = FName("Ach_MemoryKeeper");
    const FName TheLongWay          = FName("Ach_TheLongWay");

    // Guild — Unveiled Network progression.
    const FName FullyUnveiled       = FName("Ach_FullyUnveiled");
    const FName Revered             = FName("Ach_Revered");
    const FName CitizenOfTheWorld   = FName("Ach_CitizenOfTheWorld");
    const FName FettlewicksFavorite = FName("Ach_FettlewicksFavorite");

    // Challenge — difficult optional condition.
    const FName NoShieldRequired    = FName("Ach_NoShieldRequired");

    // Endgame — finale and NG+ milestones.
    const FName TrueEnding          = FName("Ach_TrueEnding");
    const FName TheTrueWeave        = FName("Ach_TheTrueWeave");
    const FName ValdruunsChosen     = FName("Ach_ValdruunsChosen");
}


/**
 * UVAchievementData
 *
 * A DataAsset that defines a single achievement.
 * Create one instance per achievement (22 total): DA_Ach_FirstLight, etc.
 *
 * ACHIEVEMENT CATEGORIES (EVAchievementCategory in VTypes.h)
 * ────────────────────────────────────────────────────────────
 *   Story        — Completing the main narrative milestones
 *   Choice       — Major decision outcomes (Clean Hands, The Hard Way)
 *   Relationship — Companion approval milestones (Trusted, Family)
 *   Combat       — Battle-specific feats (Mercy Break, Voryn's Blind Spot)
 *   Exploration  — World discovery and collection
 *   Guild        — Unveiled Network progression
 *   Challenge    — Difficult optional conditions (No Shield Required)
 *   Secret       — Hidden until unlocked; shows ??? in the menu
 *   Endgame      — Finale and NG+ milestones
 *
 * UNLOCK CONDITION CONVENTION
 * ────────────────────────────
 * UnlockCondition is an FName used by VAchievementManager to identify
 * which trigger unlocks this achievement. Conventions per trigger type:
 *
 *   Quest completion:   "Quest_<QuestID>"         e.g. "Quest_Q_PrologueComplete"
 *   Decision flag:      "Flag_<FlagName>_<Value>"  e.g. "Flag_MissingMiller_Choice_1"
 *   Approval event:     "Approval_<Who>_<Tier>"    e.g. "Approval_Keth_Open"
 *   Combat notify:      "Notify_<ConditionID>"     e.g. "Notify_MercyBreak"
 *   Recruitment:        "Notify_<ConditionID>"     e.g. "Notify_AllCompanionsRecruited"
 *   Guild/Standing:     "Notify_<ConditionID>"     e.g. "Notify_GuildRank5"
 *
 * This field is informational for designers. The actual check logic lives in
 * VAchievementManager — each achievement type has a dedicated handler.
 *
 * SECRET ACHIEVEMENTS
 * ────────────────────
 * When bIsSecret == true:
 *   • The achievement menu shows "???" for DisplayName
 *   • Description is hidden until unlocked
 *   • SecretHintText is shown instead — a vague clue ("Find every voice of the dead")
 *   • UnlockAnimation = Secret (dissolve-reveal animation)
 *
 * GDD reference:   § 23 — Achievement System (22 achievements)
 * Phase:           21 (Achievement System)
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVAchievementData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this achievement.
     * Must match a constant in the VAchievementIDs namespace.
     * Used as the key in VAchievementManager's unlocked set and in save data.
     * e.g. "Ach_FirstLight"
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FName AchievementID;

    /**
     * Player-facing achievement name, shown in the notification popup and menu.
     * For secret achievements this is hidden with "???" until unlocked.
     * e.g. "First Light", "Mercy Break", "Valdruun's Chosen"
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /**
     * Full description of how to earn this achievement.
     * Shown in the achievement menu. Hidden for secrets until unlocked.
     * Write in second person, past tense: "Completed the Prologue chapter."
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText Description;

    /**
     * Vague hint shown BEFORE unlock for secret achievements only.
     * Should hint at the mechanic without spoiling the exact condition.
     * Examples: "Remember a soldier's name." / "Find every voice of the dead."
     * Leave empty for non-secret achievements (bIsSecret == false).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText SecretHintText;


    // ─────────────────────────────────────────────────────────────────────
    // CLASSIFICATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The category group this achievement belongs to.
     * Used by the achievement menu filter tabs.
     * Must match one of the nine EVAchievementCategory values.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Classification")
    EVAchievementCategory Category = EVAchievementCategory::Story;

    /**
     * Rarity tier — determines the prestige of the unlock notification.
     * Common = Story milestones and basics.
     * Rare    = Requires effort or care.
     * Epic    = Challenging or missable feats.
     * Secret  = Always used for hidden achievements (bIsSecret should also be true).
     *
     * Rarity does NOT affect gameplay or progress (GDD § 4.1 — all difficulties equal).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Classification")
    EVAchievementRarity RarityLevel = EVAchievementRarity::Common;

    /**
     * True if this achievement is hidden in the menu until it is unlocked.
     * Hidden achievements show "???" for name and SecretHintText in place of Description.
     * Should be paired with RarityLevel = Secret and UnlockAnimation = Secret.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Classification")
    bool bIsSecret = false;

    /**
     * The trigger condition identifier read by VAchievementManager.
     * Follow the naming convention documented in the class comment above.
     * This field is informational for designers; the manager has the actual logic.
     * e.g. "Quest_Q_PrologueComplete", "Flag_KaelBossFight_Path_2"
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Classification")
    FName UnlockCondition;


    // ─────────────────────────────────────────────────────────────────────
    // VISUALS (Patch E)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The achievement-specific icon shown in the notification popup and menu.
     * Square texture, power-of-two (recommended 64×64 or 128×128).
     * Art direction: stone-and-light style, matches HUD aesthetic (§ 4).
     * Secret achievements should have a distinct "locked" icon variant.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UTexture2D> AchievementIcon;

    /**
     * Small category badge icon overlaid on the notification popup.
     * If null, falls back to the matching UVAchievementCategoryData::CategoryIcon.
     * Per-achievement override for cases where the default category icon doesn't fit.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UTexture2D> CategoryIcon;

    /**
     * Accent color for the notification popup border and glow.
     * Set per achievement to match the mood of the unlock moment.
     * Defaults to the UI accent gold (#C4960A) — override for special milestones.
     * e.g. True Weave uses silver-white to match the Resonance aesthetic.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    FLinearColor NotificationColor = FLinearColor(0.769f, 0.588f, 0.039f, 1.0f); // #C4960A

    /**
     * Which notification animation plays when this achievement is unlocked.
     * Standard  — Simple slide-in, good for most achievements.
     * Dramatic  — Full-screen flash for a beat (e.g. True Ending, Family).
     *             Suppressed when bReducedVisualEffects is on in settings.
     * Secret    — The popup first shows "???" then dissolves to the real name.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    EVUnlockAnimation UnlockAnimationType = EVUnlockAnimation::Standard;
};
