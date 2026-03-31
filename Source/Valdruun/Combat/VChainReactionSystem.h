#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VChainReactionSystem.generated.h"

// Forward declarations — full headers in the .cpp.
class AVBaseCharacter;


// =============================================================================
// CHAIN EVENT STRUCT
// =============================================================================

/**
 * FVChainEvent
 *
 * A record of a single action taken in the current combat round.
 * VChainReactionSystem stores a short history of these and scans for patterns.
 *
 * The chain system is triggered by element × status combinations:
 * a second hit with the right element against a target that has a specific
 * status (applied by the first hit) creates a chain reaction.
 *
 * Examples from GDD § 3.4 — Chain Reactions:
 *   Frozen + Fire hit  = Melt   — removes Frozen, deals burst elemental damage
 *   Burned + Water hit = Quench — removes Burn, applies Slow
 *   Slow   + any hit   = Break Surge — momentum chain, bonus Break on next Null
 */
USTRUCT(BlueprintType)
struct FVChainEvent
{
    GENERATED_BODY()

    /** The element the attacker used for this action. */
    UPROPERTY(BlueprintReadOnly, Category = "Chain")
    EVElementType ElementUsed = EVElementType::None;

    /**
     * The status effect the attacker's skill applied to the target this hit.
     * EVStatusEffect::None if the skill had no status component.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Chain")
    EVStatusEffect StatusApplied = EVStatusEffect::None;

    /** The character who acted (attacker). Weak pointer — character may die. */
    UPROPERTY(BlueprintReadOnly, Category = "Chain")
    TWeakObjectPtr<AVBaseCharacter> Attacker;

    /** The character who was targeted. Weak pointer. */
    UPROPERTY(BlueprintReadOnly, Category = "Chain")
    TWeakObjectPtr<AVBaseCharacter> Target;
};


// =============================================================================
// CHAIN PATTERN STRUCT
// =============================================================================

/**
 * FVChainPattern
 *
 * A registered pattern that defines when a chain reaction fires.
 *
 * A chain fires when:
 *   1. A target has RequiredStatus active (set by a PREVIOUS hit).
 *   2. A FOLLOW-UP hit on the same target uses TriggerElement.
 *   3. The follow-up is from a DIFFERENT character than the one who applied the status
 *      (cross-skill combo — same character skill chains are handled by skill trees).
 *
 * Patterns are registered by the battle manager at combat start via RegisterPattern().
 * Actual chain data (combo name, bonus effects) lives in Blueprint/DataTable —
 * the C++ system only detects the trigger condition and broadcasts the delegate.
 *
 * GDD reference: § 3.4 — Chain Reactions, Cross-Skill Combos
 */
USTRUCT(BlueprintType)
struct FVChainPattern
{
    GENERATED_BODY()

    /**
     * Unique ID for this chain pattern.
     * Must match the ID in the chain reaction DataTable (DT_Enemies row).
     * Example: "Melt", "Quench", "BreakSurge", "StunBlast"
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Pattern")
    FName ChainID;

    /**
     * Short display name shown in the combo banner (e.g., "MELT CHAIN").
     * Blueprint uses this to render the announcement.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Pattern")
    FText DisplayName;

    /**
     * The status effect that must be present on the target before the
     * follow-up hit arrives. Applied by the "setup" skill (first hit).
     * Example: Frozen, Burn, Slow, Brunt.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Pattern")
    EVStatusEffect RequiredStatus = EVStatusEffect::None;

    /**
     * The element the follow-up hit must use to trigger this chain.
     * Example: Fire (to trigger Melt against a Frozen target).
     * EVElementType::None = any element triggers this chain (status-only check).
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Pattern")
    EVElementType TriggerElement = EVElementType::None;

    /**
     * True if the follow-up hit must come from a DIFFERENT character than
     * the one who applied RequiredStatus. This is what makes it a "cross-skill"
     * combo rather than a solo chain. Most patterns require bRequireDifferentAttacker = true.
     *
     * Solo chains (same character triggering their own setup) are handled by
     * individual skill node effects in VSkillNode, not here.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain Pattern")
    bool bRequireDifferentAttacker = true;
};


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast when a chain reaction pattern is confirmed.
 *
 * @param ChainID    The ID of the matched pattern (look up in chain DataTable for effects).
 * @param Attacker   The character whose hit completed the chain (the follow-up attacker).
 * @param Target     The target the chain fired on.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnChainReactionDetected,
    FName,            ChainID,
    AVBaseCharacter*, Attacker,
    AVBaseCharacter*, Target);


// =============================================================================
// MAIN COMPONENT
// =============================================================================

/**
 * UVChainReactionSystem
 *
 * Actor component that detects cross-skill combo chains in combat.
 * Attach this to the BATTLE MANAGER actor (the same actor that owns VMomentumGauge).
 *
 * WHAT A CHAIN REACTION IS (GDD § 3.4)
 * ──────────────────────────────────────
 * A chain reaction fires when two different characters combine their actions in
 * sequence to exploit an element × status interaction on the same target.
 *
 * Classic examples:
 *   Character A applies Frozen → Character B hits with Fire → MELT CHAIN fires
 *   Character A applies Burn   → Character B hits with Water → QUENCH CHAIN fires
 *   Character A applies Slow   → any follow-up hit → BREAK SURGE fires
 *
 * The C++ system handles DETECTION only. All effects (bonus damage, momentum,
 * status removal) are implemented in Blueprint using the ChainID to look up
 * the correct effect row in the chain DataTable.
 *
 * HOW TO USE
 * ───────────
 * 1. Attach UVChainReactionSystem to the battle manager actor.
 * 2. At combat start, call RegisterPattern() for each chain recipe.
 *    (Blueprint and DataTable driven — read from DT_ChainReactions in Phase 48.)
 * 3. After each skill is resolved, call RecordSkillEvent() with the element
 *    used and any status applied.
 * 4. Bind OnChainReactionDetected to handle combo effects in Blueprint.
 * 5. Call ClearEventHistory() at the start of each new round.
 *
 * VCombatComponent::NotifyChainReaction() should be called by the battle manager
 * when OnChainReactionDetected fires (to award team Momentum via VMomentumGauge).
 *
 * GDD reference:       § 3.4 — Chain Reactions
 * ARCHITECTURE.md ref: § 2 — VChainReactionSystem
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVChainReactionSystem : public UActorComponent
{
    GENERATED_BODY()

public:

    UVChainReactionSystem();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when a registered chain pattern is confirmed.
     * The battle manager listens to this to apply combo effects and notify
     * VCombatComponent::NotifyChainReaction() for Momentum gain.
     *
     * @param ChainID   The matched pattern's FName ID.
     * @param Attacker  The character who completed the chain (follow-up attacker).
     * @param Target    The character who was the target.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat")
    FOnChainReactionDetected OnChainReactionDetected;


    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register a chain pattern at the start of combat.
     * Call this for every valid combo the current encounter supports.
     *
     * In Phase 48, this will be driven by reading DT_ChainReactions from the
     * VDataTableRegistry. For now, Blueprint or the battle manager registers patterns.
     *
     * @param Pattern  The chain pattern to register.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void RegisterPattern(const FVChainPattern& Pattern);

    /**
     * Clear all registered patterns. Call at combat end so the next battle
     * starts fresh. This also clears the event history.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ClearAllPatterns();


    // ─────────────────────────────────────────────────────────────────────
    // PER-SKILL RECORDING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Record that a skill was used and check for chain patterns.
     *
     * Call this AFTER a skill resolves (damage dealt, status applied) so
     * that the target's StatusEffectManager already has the new status.
     *
     * Steps:
     *   1. Add the event to RecentEvents (capped at MaxChainHistoryDepth).
     *   2. For each registered pattern, check if this event completes a chain:
     *      a. Target must have Pattern.RequiredStatus active.
     *      b. Event.ElementUsed must match Pattern.TriggerElement (or pattern accepts any).
     *      c. If bRequireDifferentAttacker: Attacker != whoever applied RequiredStatus.
     *   3. If a pattern matches: broadcast OnChainReactionDetected.
     *      Only ONE pattern fires per skill (the first match found).
     *
     * @param ElementUsed    The element the skill used (EVElementType::None = physical).
     * @param StatusApplied  The status effect this skill applied (None if no status).
     * @param Attacker       The character executing the skill.
     * @param Target         The character being targeted.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void RecordSkillEvent(EVElementType    ElementUsed,
                          EVStatusEffect   StatusApplied,
                          AVBaseCharacter* Attacker,
                          AVBaseCharacter* Target);

    /**
     * Clear the skill event history.
     * Call at the START of each combat round (all combatants have taken one turn).
     * This prevents stale setup hits from the previous round triggering chains.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat")
    void ClearEventHistory();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the number of registered chain patterns.
     * Useful for debugging and for editor validation at combat start.
     */
    UFUNCTION(BlueprintPure, Category = "Combat")
    int32 GetRegisteredPatternCount() const;

    /**
     * Returns the number of skill events recorded this round.
     * Used by the battle manager to log combo availability.
     */
    UFUNCTION(BlueprintPure, Category = "Combat")
    int32 GetEventHistoryCount() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All patterns registered for the current combat encounter.
     * Cleared by ClearAllPatterns() at combat end.
     */
    UPROPERTY()
    TArray<FVChainPattern> RegisteredPatterns;

    /**
     * Recent skill events in the current round, oldest first.
     * New events are appended. Capped at MaxChainHistoryDepth entries.
     * Cleared each round by ClearEventHistory().
     */
    TArray<FVChainEvent> RecentEvents;

    /**
     * Maximum number of skill events retained in history per round.
     * 16 is sufficient for a full round of 3-character party actions + all enemies.
     * Beyond this depth, old events are discarded (chains can't span many turns).
     */
    static constexpr int32 MaxChainHistoryDepth = 16;

    // ─────────────────────────────────────────────────────────────────────
    // PATTERN MATCHING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Check whether the newest event completes any registered chain pattern.
     * Called internally from RecordSkillEvent().
     *
     * For each pattern, scans RecentEvents (excluding the newest entry)
     * to find a prior event that applied RequiredStatus to the same target.
     * If found, checks the element and attacker constraints.
     *
     * Returns the ChainID of the first matched pattern, or NAME_None if none matched.
     *
     * @param NewEvent  The skill event that was just recorded.
     */
    FName FindMatchingPattern(const FVChainEvent& NewEvent) const;
};
