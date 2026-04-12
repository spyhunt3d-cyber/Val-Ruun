#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "VTypes.h"              // EVDifficulty, EVAIBehaviorMode
// Full include needed — TObjectPtr<UVEnemyAIDecisionTree> appears in a UPROPERTY.
#include "VEnemyAIDecisionTree.h"
#include "VEnemyAIController.generated.h"

// Forward declarations — full headers in the .cpp.
class AVBaseCharacter;
class AVEnemyCharacter;
class UVEnemySkillData;


// =============================================================================
// AI ACTION TYPE ENUM
// =============================================================================

/**
 * EVAIActionType
 *
 * The category of combat action the enemy AI has decided to take this turn.
 * Passed to the BlueprintImplementableEvent ExecuteAITurn() so Blueprint can
 * play the correct skill without C++ needing to know specific skill names.
 *
 * BasicAttack    — standard physical or minor elemental hit (always available)
 * ElementalSkill — primary element skill matching EnemyData->PrimaryElement
 * StatusSkill    — apply EnemyData->PreferredStatusEffect to the target
 * DefensiveSkill — guard or self-buff (elite/boss only, Blueprint-gated)
 * HealSelf       — HP recovery on self (only if EnemyData->bCanHealSelf is true)
 */
UENUM(BlueprintType)
enum class EVAIActionType : uint8
{
    BasicAttack     UMETA(DisplayName = "Basic Attack"),
    ElementalSkill  UMETA(DisplayName = "Elemental Skill"),
    StatusSkill     UMETA(DisplayName = "Status Skill"),
    DefensiveSkill  UMETA(DisplayName = "Defensive Skill"),
    HealSelf        UMETA(DisplayName = "Heal Self")
};


// =============================================================================
// CONTROLLER CLASS
// =============================================================================

/**
 * AVEnemyAIController
 *
 * The AI controller for all enemy actors in Valdruun.
 * All three enemy character classes (AVEnemyCharacter, AVBossCharacter,
 * AVRiftbornCharacter) use this controller. Assign it via the actor's
 * AIControllerClass property or in the Blueprint class defaults.
 *
 * WHAT THIS CONTROLLER DOES
 * ──────────────────────────
 * Valdruun uses turn-based combat — there is no pathfinding or behavior tree.
 * The entire AI decision lives in HandleTurnBegun(), which fires when the
 * VCombatComponent's OnTurnBegun delegate broadcasts at the start of this
 * enemy's turn.
 *
 * Turn flow:
 *   1. UE5 calls OnPossess() when the enemy spawns.
 *      This binds HandleTurnBegun to CombatComponent->OnTurnBegun.
 *   2. The battle manager calls VCombatComponent::BeginTurn() when this
 *      enemy's position in the TurnQueue is reached.
 *   3. BeginTurn() broadcasts OnTurnBegun. HandleTurnBegun() fires.
 *   4. HandleTurnBegun() selects a target and an action type.
 *   5. ExecuteAITurn(Target, ActionType) is called — a BlueprintImplementableEvent.
 *      Blueprint handles skill execution, damage application, and action economy.
 *   6. Blueprint calls VCombatComponent::UsePrimaryAction() and EndTurn().
 *
 * DIFFICULTY RULES  (GDD § 3.8 — Enemy AI Behavior)
 * ────────────────────────────────────────────────────
 * The Woven Path (Easy):
 *   • Random alive party member as target.
 *   • Random choice: BasicAttack or ElementalSkill (50/50).
 *   • Never applies status effects — Easy mode should feel manageable.
 *
 * The Unveiled (Normal):
 *   • Target the alive party member with the LOWEST current HP (focus-fire).
 *   • If PreferredStatusEffect is set AND the target doesn't already have it:
 *       → use StatusSkill.
 *   • If PrimaryElement is not None: → use ElementalSkill.
 *   • Otherwise: → BasicAttack.
 *
 * The Nullborn (Hard):
 *   • Target the alive party member with the LOWEST current HP.
 *   • If bCanHealSelf and HP ≤ HealSelfHPThreshold: → HealSelf (highest priority).
 *   • If PreferredStatusEffect is set AND target lacks it: → StatusSkill.
 *   • Otherwise: → ElementalSkill (Hard mode enemies never use BasicAttack).
 *
 * GDD reference:       § 3.8 — Enemy AI Behavior
 * ARCHITECTURE.md ref: § 5 — AI Module, AVEnemyAIController
 */
UCLASS()
class VGAME_API AVEnemyAIController : public AAIController
{
    GENERATED_BODY()

public:

    AVEnemyAIController();

protected:

    /**
     * Called by UE5 when this controller takes possession of an enemy pawn.
     * Binds HandleTurnBegun to the enemy's VCombatComponent->OnTurnBegun delegate
     * so the AI fires at the correct moment in the turn order.
     *
     * @param InPawn  The AVEnemyCharacter (or subclass) being possessed.
     */
    virtual void OnPossess(APawn* InPawn) override;

    /**
     * Called by UE5 when this controller releases the pawn.
     * Unbinds the OnTurnBegun delegate to prevent stale callbacks on a dead
     * or despawned character.
     *
     * @param InPawn  The pawn being released.
     */
    virtual void OnUnPossess() override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOK — IMPLEMENT THIS IN BLUEPRINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called at the start of this enemy's turn with the chosen target and action.
     *
     * IMPLEMENT IN BLUEPRINT to:
     *   1. Play the skill animation that matches ActionType.
     *   2. Apply damage or the status effect to Target.
     *   3. Call CombatComponent->UsePrimaryAction() on the enemy.
     *   4. Call CombatComponent->EndTurn() when the animation resolves.
     *
     * If Target is null (all party members are dead), call EndTurn immediately —
     * the battle manager should have ended the encounter before this fires, but
     * handle it defensively.
     *
     * @param Target      The party member selected as this enemy's target.
     *                    May be nullptr if the battle ended on the same frame.
     * @param ActionType  The category of action the AI decided to take.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "AI")
    void ExecuteAITurn(AVBaseCharacter* Target, EVAIActionType ActionType);

    // ─────────────────────────────────────────────────────────────────────
    // PHASE 73 — SKILL SYSTEM PATH
    // Used when EnemyData->SkillSet is assigned (new enemies and bosses).
    // The legacy ExecuteAITurn path remains active for enemies without a SkillSet.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * PHASE 73 — Called when the decision tree selects a specific skill DataAsset.
     * Fires INSTEAD of ExecuteAITurn when EnemyData->SkillSet is assigned.
     * Both events can coexist without breaking existing Blueprints.
     *
     * IMPLEMENT IN BLUEPRINT to:
     *   1. Play the animation matching SkillData->SkillType and SkillData->TargetType.
     *   2. Apply damage/status using SkillData->DamageMultiplier, SkillData->AppliedStatus, etc.
     *   3. Call NotifySkillExecuted(SkillData->SkillID) when the animation resolves.
     *   4. Call CombatComponent->UsePrimaryAction() and EndTurn().
     *
     * @param Target     Selected target (already resolved by C++ selection step).
     * @param SkillData  The full skill DataAsset — read all fields needed for execution.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "AI")
    void ExecuteAISkill(AVBaseCharacter* Target, UVEnemySkillData* SkillData);

    /**
     * PHASE 73 — Call from Blueprint after the skill animation resolves.
     * Triggers TickCooldowns() on the decision tree so subsequent turns
     * correctly see the reduced cooldown counters.
     *
     * @param SkillID  The FName ID of the skill that just executed.
     */
    UFUNCTION(BlueprintCallable, Category = "AI")
    void NotifySkillExecuted(FName SkillID);

    /**
     * PHASE 73 — Overrides the current AI behaviour mode.
     * Called by VBossCharacter::UpdatePhaseSkills() when a phase transition sets
     * a new BehaviorModeOnEnter from the SkillSet phase override.
     * Also used by VArchonSkillComponent for Erratic/Desperate states.
     *
     * @param NewMode  The behaviour mode to adopt for future turns.
     */
    UFUNCTION(BlueprintCallable, Category = "AI")
    void SetBehaviorMode(EVAIBehaviorMode NewMode) { CurrentBehaviorMode = NewMode; }

    /**
     * PHASE 73 — Returns the current AI behaviour mode.
     * Blueprint can read this to adjust the telegraph icon tinting.
     */
    UFUNCTION(BlueprintPure, Category = "AI")
    EVAIBehaviorMode GetBehaviorMode() const { return CurrentBehaviorMode; }


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the possessed pawn cast to AVEnemyCharacter.
     * Returns nullptr if the pawn is not an enemy character subclass —
     * this would indicate a configuration error (wrong AI class assigned).
     */
    UFUNCTION(BlueprintPure, Category = "AI")
    AVEnemyCharacter* GetEnemyCharacter() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // PHASE 73 — DECISION TREE STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The skill selection decision tree for this enemy.
     * Created in OnPossess() only when EnemyData->SkillSet is non-null.
     * Null = legacy AI path (SelectAction / ExecuteAITurn remains active).
     */
    UPROPERTY()
    TObjectPtr<UVEnemyAIDecisionTree> DecisionTree;

    /**
     * The current tactical posture of this AI.
     * Starts as Balanced. Updated by:
     *   - SetBehaviorMode() (called by VBossCharacter::UpdatePhaseSkills on phase transition)
     *   - HandleTurnBegun() (auto-set to Desperate/Defensive based on current HP %)
     */
    EVAIBehaviorMode CurrentBehaviorMode = EVAIBehaviorMode::Balanced;

    // ─────────────────────────────────────────────────────────────────────
    // TURN HANDLING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VCombatComponent::OnTurnBegun.
     * Fires at the start of this enemy's turn. Calls SelectTarget() and
     * SelectAction(), then calls ExecuteAITurn() with the results.
     *
     * Guards:
     *   • Checks that Character == GetPawn() (we only act on our own turn).
     *   • Returns early if the enemy is already dead (Die() was called this frame).
     *
     * @param Character  The character whose turn just began.
     */
    UFUNCTION()
    void HandleTurnBegun(AVBaseCharacter* InCharacter);

    /**
     * Select a target party member from the TurnQueue.
     *
     * Woven Path: random alive, non-enemy character from the queue.
     * Normal/Hard: the alive, non-enemy character with the lowest CurrentHP.
     *
     * Returns nullptr if no valid targets remain (battle should be ending).
     *
     * @param EnemyChar   The acting enemy — used to read its TurnQueue.
     * @param Difficulty  Current difficulty, determines selection strategy.
     * @return            Chosen target, or nullptr.
     */
    AVBaseCharacter* SelectTarget(AVEnemyCharacter* EnemyChar, EVDifficulty Difficulty) const;

    /**
     * Select the action type this enemy will use this turn.
     *
     * Woven Path:   random between BasicAttack and ElementalSkill.
     * Normal:       StatusSkill (if target lacks effect) → ElementalSkill → BasicAttack.
     * Hard:         HealSelf (if low HP) → StatusSkill (if target lacks) → ElementalSkill.
     *
     * @param EnemyChar   The acting enemy — reads EnemyData for ability flags.
     * @param Target      Selected target — checked for existing status effects.
     * @param Difficulty  Current difficulty, determines priority order.
     * @return            The chosen EVAIActionType.
     */
    EVAIActionType SelectAction(AVEnemyCharacter* EnemyChar,
                                AVBaseCharacter*  Target,
                                EVDifficulty      Difficulty) const;
};
