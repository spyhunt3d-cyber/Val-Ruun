#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"           // EVElementType
#include "VChainReactionData.h"
#include "VChainReactionTracker.generated.h"

// Forward declarations — full headers in the .cpp.
class AVBaseCharacter;
class UVMomentumGauge;
class UVAchievementManager;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when a registered element-sequence chain fires.
 *
 * @param ChainData   The DataAsset describing this chain (effects, visuals, etc.).
 * @param Attacker    The party member who triggered the chain (the "trigger" action).
 * @param Target      The enemy who was targeted (receives the chain's bonus effect).
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnChainReactionFired,
    UVChainReactionData*, ChainData,
    AVBaseCharacter*,     Attacker,
    AVBaseCharacter*,     Target);


// =============================================================================
// INTERNAL TRACKING STRUCT
// =============================================================================

/**
 * FVLastCharacterAction
 *
 * Stores the most recent skill action taken by one party member.
 * VChainReactionTracker maintains one of these per active party member.
 * Updated every time that character uses a skill in combat.
 *
 * Used to check whether a new action completes a registered chain pattern:
 *   "Did anyone else use TriggerElements[0] last? → Current action is TriggerElements[1] → Chain fires."
 */
USTRUCT()
struct FVLastCharacterAction
{
    GENERATED_BODY()

    /**
     * The character this record belongs to.
     * Weak pointer — safe if the character dies mid-battle.
     */
    TWeakObjectPtr<AVBaseCharacter> Character;

    /**
     * The element of the most recent skill this character used.
     * EVElementType::None = the character has not acted yet this battle,
     * OR their last action used no element (physical attack).
     */
    EVElementType LastElement = EVElementType::None;

    /**
     * The skill ID of the most recent skill this character used.
     * NAME_None = the character has not acted yet this battle.
     * Matched against UVChainReactionData::TriggerSkills[0] (setup skill check).
     */
    FName LastSkillID = NAME_None;
};


// =============================================================================
// MAIN COMPONENT
// =============================================================================

/**
 * UVChainReactionTracker
 *
 * Actor component that detects element-sequence chain reactions during combat.
 * Attach to the BATTLE MANAGER actor alongside UVChainReactionSystem and UVMomentumGauge.
 *
 * HOW IT DIFFERS FROM UVChainReactionSystem
 * ─────────────────────────────────────────
 * UVChainReactionSystem  — detects STATUS-based chains (Frozen + Fire hit = Melt).
 *                          Uses a short event history, clears each round.
 *
 * UVChainReactionTracker — detects ELEMENT-SEQUENCE chains (Fire used by A → Ice used by B = Glacial Burst).
 *                          Tracks the LAST element used by each party member (persistent, not round-based).
 *                          Intended for the four Loomcaster Weave Reactions and other cross-party combos.
 *
 * Both systems live on the battle manager. Both broadcast their own delegates.
 * The battle manager Blueprint binds to both to handle their different effects.
 *
 * THE FOUR WEAVE REACTIONS
 * ─────────────────────────
 * Registered at battle start via RegisterChainData(). Mark bIsWeaveReaction = true
 * in the DataAsset. When all four fire in one battle, VChainReactionTracker
 * notifies VAchievementManager for "The True Weave" (VAchievementIDs::TheTrueWeave).
 *
 * HOW TO USE
 * ───────────
 * 1. Attach UVChainReactionTracker to the battle manager actor.
 * 2. At combat start: call RegisterChainData() for each DA_Chain_* asset.
 *    Also call SetMomentumGauge() with the shared VMomentumGauge reference.
 * 3. After each skill resolves (damage dealt, status applied): call RecordCharacterAction().
 * 4. Bind OnChainReactionFired in Battle Manager Blueprint to apply bonus effects,
 *    create the VChainReactionWidget, and call VCombatComponent::NotifyChainReaction()
 *    if the DataAsset's MomentumBonus is not already handled here.
 * 5. At battle end: call ResetForNewBattle().
 *
 * MOMENTUM
 * ─────────
 * VChainReactionTracker awards MomentumBonus automatically via the shared VMomentumGauge
 * when a chain fires. The battle manager does NOT need to call NotifyChainReaction() —
 * this component handles it directly to avoid double-counting.
 *
 * GDD reference: § 3.5 — Chain Reactions, Loomcaster Weave Reactions
 * Phase:         34 — Chain Reaction Tracker
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVChainReactionTracker : public UActorComponent
{
    GENERATED_BODY()

public:

    UVChainReactionTracker();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when a registered chain pattern is completed.
     *
     * The Battle Manager Blueprint should bind this to:
     *   1. Create and show a VChainReactionWidget (AddToViewport at ChainReactionWidgetZOrder=30).
     *   2. Apply the chain's bonus damage (ChainData->BonusDamageMultiplier) and status effect.
     *   3. Call VCombatComponent::NotifyChainReaction() — actually NOT needed here; this
     *      component already calls VMomentumGauge::AddMomentum(ChainData->MomentumBonus).
     *
     * @param ChainData  The matched DataAsset — read effects, visuals, and MomentumBonus from it.
     * @param Attacker   The party member whose current action triggered the chain.
     * @param Target     The enemy who receives the chain's bonus effect.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Chain")
    FVOnChainReactionFired OnChainReactionFired;


    // ─────────────────────────────────────────────────────────────────────
    // SETUP — CALLED BY BATTLE MANAGER AT COMBAT START
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a chain reaction DataAsset so it can be detected this battle.
     * Call once per DA_Chain_* asset at combat start, before the first turn.
     *
     * Logs a warning if:
     *   - ChainData is null.
     *   - ChainData->ChainID is empty.
     *   - TriggerElements has fewer than 2 entries (chain can never fire).
     *   - A chain with the same ChainID is already registered (duplicate skipped).
     *
     * @param ChainData  The chain reaction DataAsset to register.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Chain")
    void RegisterChainData(UVChainReactionData* ChainData);

    /**
     * Unregister all chains and clear all character action history.
     * Call at combat end so the next battle starts completely fresh.
     * Also resets the Weave Reaction fire-set and the TheTrueWeave achievement flag.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Chain")
    void ResetForNewBattle();

    /**
     * Set the shared VMomentumGauge reference so this component can award
     * momentum automatically when a chain fires.
     * Call at combat start (same time as VCombatComponent::SetMomentumGauge).
     *
     * @param Gauge  The battle manager's shared VMomentumGauge component.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Chain")
    void SetMomentumGauge(UVMomentumGauge* Gauge);


    // ─────────────────────────────────────────────────────────────────────
    // PER-SKILL RECORDING — CALLED AFTER EACH SKILL RESOLVES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Record that a party member used a skill and check for chain patterns.
     *
     * Call this AFTER the skill's damage and status effects have fully resolved
     * (i.e., the target's HP has been reduced and any status applied).
     * ONLY call for party member actions — enemy actions do not trigger Weave Reactions.
     *
     * Steps (internal):
     *   1. Check all registered chain DataAssets:
     *      a. TriggerElements[1] must match ElementUsed (the current element).
     *      b. A DIFFERENT party member's LastElement must match TriggerElements[0].
     *      c. If TriggerSkills has 2 entries: SkillID must match TriggerSkills[1]
     *         AND the other character's LastSkillID must match TriggerSkills[0].
     *   2. If a match is found: fire the chain (one match per action — first match wins).
     *   3. Update this character's LastElement and LastSkillID record.
     *
     * @param Character    The party member who just used a skill. Must not be null.
     * @param SkillID      The skill node ID used (NAME_None for basic attacks).
     * @param ElementUsed  The element the skill used (EVElementType::None = physical).
     * @param Target       The enemy who was targeted. Used in the delegate broadcast.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Chain")
    void RecordCharacterAction(AVBaseCharacter* Character,
                               FName           SkillID,
                               EVElementType   ElementUsed,
                               AVBaseCharacter* Target);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the number of chain DataAssets registered for this battle.
     * Use at combat start to validate that the battle manager set up chains correctly.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Chain")
    int32 GetRegisteredChainCount() const;

    /**
     * Returns the IDs of all Weave Reactions that have fired in the current battle.
     * The battle manager can display this in a tracker UI if desired.
     * An empty array means no Weave Reactions have fired yet.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Chain")
    TArray<FName> GetWeaveReactionsThisBattle() const;

    /**
     * Returns true if all four Weave Reactions have fired in the current battle.
     * VChainReactionTracker auto-notifies VAchievementManager when this becomes true —
     * this query is provided for Battle Manager Blueprint to update any tracker UI.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Chain")
    bool AreAllWeaveReactionsFired() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All chain DataAssets registered for the current battle.
     * Populated by RegisterChainData() calls at combat start.
     * Cleared by ResetForNewBattle().
     */
    UPROPERTY()
    TArray<TObjectPtr<UVChainReactionData>> RegisteredChains;

    /**
     * The most recent skill action taken by each party member this battle.
     * Keyed implicitly by index in the array — we find a character's record
     * by scanning for Character pointer equality.
     *
     * Updated by RecordCharacterAction() after each skill resolves.
     * Never cleared mid-battle (unlike VChainReactionSystem's round-based history).
     */
    TArray<FVLastCharacterAction> LastActionPerCharacter;

    /**
     * ChainIDs of Weave Reactions that have fired during this battle.
     * Used to check AreAllWeaveReactionsFired() and to prevent the
     * achievement notification firing more than once.
     */
    TSet<FName> FiredWeaveReactionIDs;

    /**
     * Weak reference to the battle manager's shared VMomentumGauge.
     * Set by SetMomentumGauge() at combat start. Used to award MomentumBonus
     * automatically when a chain fires (so the battle manager doesn't need to).
     */
    TWeakObjectPtr<UVMomentumGauge> CachedMomentumGauge;

    /**
     * True once the TheTrueWeave achievement notification has been sent this battle.
     * Guards against sending the notification again if for some reason
     * AreAllWeaveReactionsFired() is re-evaluated after all 4 have fired.
     */
    bool bTrueWeaveAchievementFired = false;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempts to find a matching chain pattern for the given action.
     *
     * Scans all RegisteredChains and checks:
     *   - TriggerElements[1] matches ElementUsed.
     *   - A different party member's LastElement matches TriggerElements[0].
     *   - (If TriggerSkills defined) SkillID matches TriggerSkills[1]
     *     AND the other character's LastSkillID matches TriggerSkills[0].
     *
     * Returns the first matching DataAsset, or nullptr if no match.
     * Called by RecordCharacterAction() BEFORE updating this character's last action.
     *
     * @param Character    The acting party member (excluded from setup-character search).
     * @param SkillID      Skill used this action.
     * @param ElementUsed  Element used this action.
     */
    UVChainReactionData* FindMatchingChain(AVBaseCharacter* Character,
                                           FName           SkillID,
                                           EVElementType   ElementUsed) const;

    /**
     * Execute a confirmed chain reaction:
     *   1. Broadcasts OnChainReactionFired.
     *   2. Awards MomentumBonus via CachedMomentumGauge (if available).
     *   3. Tracks the ChainID in FiredWeaveReactionIDs (if bIsWeaveReaction).
     *   4. Notifies VAchievementManager when all 4 Weave Reactions have fired.
     *
     * @param ChainData  The DataAsset for the confirmed chain.
     * @param Attacker   The party member who triggered the chain.
     * @param Target     The target of the triggering action.
     */
    void ExecuteChain(UVChainReactionData* ChainData,
                      AVBaseCharacter*     Attacker,
                      AVBaseCharacter*     Target);

    /**
     * Find or create a FVLastCharacterAction record for the given character.
     * Returns a mutable reference so RecordCharacterAction() can update LastElement
     * and LastSkillID after the chain check completes.
     *
     * @param Character  The party member to look up.
     * @return           Reference to the character's last-action record.
     */
    FVLastCharacterAction& FindOrAddActionRecord(AVBaseCharacter* Character);

    /**
     * Remove entries in LastActionPerCharacter whose Character weak pointer
     * has gone stale (the actor was garbage collected).
     * Called at the start of RecordCharacterAction() to keep the array clean.
     */
    void PruneDeadCharacters();

    /**
     * Convenience getter for the VAchievementManager subsystem.
     * Returns nullptr if the game instance or subsystem is unavailable.
     * Used by ExecuteChain() to fire the TheTrueWeave achievement notification.
     */
    UVAchievementManager* GetAchievementManager() const;
};
