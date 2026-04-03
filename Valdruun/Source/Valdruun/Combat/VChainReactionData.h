#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"     // EVElementType, EVClassType, EVStatusEffect, EVChainTargets
#include "VChainReactionData.generated.h"


/**
 * UVChainReactionData
 *
 * DataAsset that defines one element-sequence chain reaction.
 * Registered with UVChainReactionTracker at combat start via RegisterChainData().
 *
 * ASSET NAMING CONVENTION
 * ────────────────────────
 * DA_Chain_<ChainID>
 * Examples:
 *   DA_Chain_GlacialBurst   — Fire + Ice  = Glacial Burst
 *   DA_Chain_Stormtide      — Water + Air = Stormtide  (Air = storm/lightning)
 *   DA_Chain_NullPulse      — Light + Shadow = Null Pulse
 *   DA_Chain_ErosionGale    — Earth + Air = Erosion Gale
 *
 * THE FOUR LOOMCASTER WEAVE REACTIONS (bIsWeaveReaction = true)
 * ──────────────────────────────────────────────────────────────
 * 1. Glacial Burst  (Fire + Ice)
 *    AoE freeze explosion across all enemies.
 *    BonusDamageMultiplier = 2.5, AffectedTargets = All
 *    AppliedStatusEffect = Frozen (on survivors)
 *
 * 2. Stormtide  (Water + Air)
 *    Chain lightning bounces through all enemies. "Air" covers the Stormcaller
 *    element — design docs say "Lightning" but no Lightning element exists;
 *    Air is the correct mapping. See VGameConstants.h for documentation.
 *    BonusDamageMultiplier = 2.0, AffectedTargets = All
 *    AppliedStatusEffect = Slow (static interference)
 *
 * 3. Null Pulse  (Light + Shadow)
 *    True Damage burst that bypasses all elemental resistances and DEF.
 *    BonusDamageMultiplier = 1.8, AffectedTargets = All
 *    AppliedStatusEffect = Blind (light/shadow paradox)
 *
 * 4. Erosion Gale  (Earth + Air)
 *    Collapses terrain objects and scrambles enemy formation.
 *    BonusDamageMultiplier = 2.2, AffectedTargets = All
 *    AppliedStatusEffect = Brunt (armor shredded by erosion)
 *
 * HOW CHAIN DETECTION WORKS (UVChainReactionTracker)
 * ────────────────────────────────────────────────────
 * A chain fires when:
 *   - Any party member's LAST used element == TriggerElements[0]  (the "setup" element)
 *   - The CURRENT action by a DIFFERENT party member == TriggerElements[1]  (the "trigger" element)
 *
 * If TriggerSkills is non-empty, skill IDs must ALSO match (TriggerSkills[0] was used by the
 * setup character, TriggerSkills[1] is the current skill). Used for class-specific chains.
 *
 * GDD reference:   § 3.5 — Chain Reactions, Loomcaster Weave Reactions
 * Phase:           34 — Chain Reaction Tracker
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVChainReactionData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this chain reaction.
     * Used as the key in VChainReactionTracker's fire-set and in the delegate broadcast.
     * Examples: "GlacialBurst", "Stormtide", "NullPulse", "ErosionGale"
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FName ChainID;

    /**
     * Display name shown in the VChainReactionWidget banner.
     * Example: "GLACIAL BURST", "STORMTIDE"
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText ChainDisplayName;


    // ─────────────────────────────────────────────────────────────────────
    // TRIGGER CONDITIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The pair of skill IDs that trigger this chain when used in sequence by
     * two DIFFERENT party members.
     *
     * TriggerSkills[0] = the "setup" skill (must be the last skill the other party member used).
     * TriggerSkills[1] = the "trigger" skill (the current skill being executed NOW).
     *
     * Leave EMPTY to match by element only (TriggerElements).
     * If non-empty, BOTH skills AND elements must match.
     *
     * Use FName skill IDs that match UVSkillNode::SkillID (set in Phase 48 DataTable).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trigger")
    TArray<FName> TriggerSkills;

    /**
     * The element pair that triggers this chain.
     *
     * TriggerElements[0] = the "setup" element (must be the last element another party member used).
     * TriggerElements[1] = the "trigger" element (the current action's element).
     *
     * Must have exactly 2 entries for the chain to be eligible to fire.
     * If TriggerSkills is also set, both conditions must be satisfied.
     *
     * Weave Reaction element pairs:
     *   Glacial Burst  — [Fire,  Ice]
     *   Stormtide      — [Water, Air]     (Air = storm/lightning, no Lightning element exists)
     *   Null Pulse     — [Light, Shadow]
     *   Erosion Gale   — [Earth, Air]
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trigger")
    TArray<EVElementType> TriggerElements;

    /**
     * The class most associated with this chain reaction (for UI labeling and codex attribution).
     * All four Weave Reactions are attributed to Loomcaster — the cross-element weaving specialist.
     * This does NOT restrict which characters can participate in triggering the chain.
     * bIsCrossParty = true means any two party members can trigger it regardless of class.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trigger")
    EVClassType OwningClass = EVClassType::Loomcaster;

    /**
     * True if this chain requires two DIFFERENT party members (cross-skill combo).
     * False allows the same character to trigger both the setup and the trigger.
     *
     * All four Weave Reactions are cross-party (bIsCrossParty = true).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trigger")
    bool bIsCrossParty = true;

    /**
     * True for the four Loomcaster Weave Reactions.
     * VChainReactionTracker tracks how many distinct Weave Reactions have fired
     * in one battle — when all four fire, it notifies VAchievementManager
     * for the "The True Weave" achievement.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trigger")
    bool bIsWeaveReaction = false;


    // ─────────────────────────────────────────────────────────────────────
    // GAMEPLAY EFFECT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Human-readable description of what this chain does when it fires.
     * Shown in the VChainReactionWidget notification and the Codex.
     * Example: "Fire and Ice collide — all enemies take massive AoE damage and may be Frozen."
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect")
    FText EffectDescription;

    /**
     * Damage multiplier applied to the triggering hit when the chain fires.
     * 1.0 = no bonus. 2.5 = Glacial Burst's massive burst multiplier.
     * Applied by the battle manager Blueprint after receiving OnChainReactionFired.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect",
              meta = (ClampMin = "1.0", ClampMax = "10.0"))
    float BonusDamageMultiplier = 1.5f;

    /**
     * Optional status effect applied to affected targets when the chain fires.
     * EVStatusEffect::None = no additional status (damage only).
     * Example: Glacial Burst applies Frozen to surviving enemies.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect")
    EVStatusEffect AppliedStatusEffect = EVStatusEffect::None;

    /**
     * How many turns the AppliedStatusEffect lasts.
     * Ignored if AppliedStatusEffect == None.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect",
              meta = (EditCondition = "AppliedStatusEffect != EVStatusEffect::None", ClampMin = "1"))
    int32 StatusEffectDuration = 2;

    /**
     * Which enemies receive the chain's bonus damage and status effect.
     * Single = only the direct target. Row = all enemies in the target's row. All = every enemy.
     * AffectedTargets::All is typical for the Weave Reactions (they are AoE by nature).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect")
    EVChainTargets AffectedTargets = EVChainTargets::All;

    /**
     * Momentum points added to the team gauge when this chain fires.
     * Defaults to MomentumOnChain (10.0) from VGameConstants.h.
     * Weave Reactions award more momentum than standard chains — set to 20.0 or higher.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect",
              meta = (ClampMin = "0.0", ClampMax = "100.0"))
    float MomentumBonus = 10.0f;


    // ─────────────────────────────────────────────────────────────────────
    // VISUAL (for VChainReactionWidget)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Icon for the "setup" element (TriggerElements[0]).
     * Shown on the left side of the element-combo display in the notification.
     * Example: fire icon for Glacial Burst's Fire setup.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visual")
    TObjectPtr<UTexture2D> SetupElementIcon;

    /**
     * Icon for the "trigger" element (TriggerElements[1]).
     * Shown on the right side of the element-combo display in the notification.
     * Example: ice icon for Glacial Burst's Ice trigger.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visual")
    TObjectPtr<UTexture2D> TriggerElementIcon;

    /**
     * Background tint color for the notification banner.
     * Weave Reactions use distinctive colors to reinforce the element theme:
     *   Glacial Burst  — cold blue  (#4FC3F7)
     *   Stormtide      — electric cyan (#00E5FF)
     *   Null Pulse     — white-purple (#E1BEE7)
     *   Erosion Gale   — sandy amber (#FFCC80)
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visual")
    FLinearColor BannerColor = FLinearColor::White;
};
