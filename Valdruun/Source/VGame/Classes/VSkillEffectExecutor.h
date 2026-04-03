#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VSkillEffect.h"
#include "VSkillEffectBuff.h"
#include "VSkillEffectExecutor.generated.h"

// Forward declarations — full includes in .cpp.
class UVSkillNode;
class AVBaseCharacter;
class UVCombatComponent;
class UVStatusEffectManager;
class UVChainReactionTracker;
class UVMomentumGauge;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Fires when a Forbidden Technique is used in battle.
 * VCombatComponent listens to block further Forbidden Technique use this battle.
 * VHUDWidget listens to show the "Forbidden Technique used" warning.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnForbiddenTechniqueUsed,
    AVBaseCharacter*, Caster);

/**
 * Fires when Spiritcaller activates Spirit Confluence.
 * All targeting rules are overridden for the duration.
 * VCombatComponent starts the 30-second countdown on receiving this.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnConfluenceActivated);

/**
 * Fires when Mirrorclad activates Perfect Mirror.
 * Reports which enemy's skill set has been copied.
 * VSkillMenuWidget swaps displayed skills to the mirrored set.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnMirrorActivated,
    AVBaseCharacter*, MirroredEnemy,
    const TArray<UVSkillNode*>&, CopiedSkills);

/**
 * Fires after every successful skill execution, with the full effect breakdown.
 * VChainReactionTracker and VHUDWidget listen here.
 *
 * @param Caster      Character who used the skill.
 * @param SkillNode   The skill data asset that was executed.
 * @param Targets     All characters that were affected.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnSkillExecuted,
    AVBaseCharacter*,          Caster,
    const UVSkillNode*,        SkillNode,
    const TArray<AVBaseCharacter*>&, Targets);


// =============================================================================
// EXECUTOR COMPONENT
// =============================================================================

/**
 * UVSkillEffectExecutor
 *
 * ActorComponent that bridges UVSkillNode data assets and actual game effects.
 * Attach one to every AVBaseCharacter alongside VCombatComponent.
 *
 * EXECUTION PIPELINE (in order)
 * ───────────────────────────────
 * 1. Pre-process: Forbidden Technique MP drain + flag check.
 * 2. Resolve targets from SkillNode.TargetScope, using AllCombatants list.
 *    Spirit Confluence overrides targeting to ALL entities.
 * 3. Build effects from SkillNode flags (BuildEffectsFromSkillNode).
 *    Mirror mode substitutes the copied enemy skill set before this step.
 * 4. Execute each effect in sequence.
 * 5. Record the action with VChainReactionTracker.
 * 6. Notify VMomentumGauge of kills or breaks (tracked via delegates).
 * 7. Consume the correct action slot via VCombatComponent.
 * 8. Broadcast OnSkillExecuted.
 *
 * FORBIDDEN TECHNIQUE RULES (GDD § 5.3)
 * ────────────────────────────────────────
 * Before execution: drain ALL current MP from the caster (set to 0).
 * After execution:  set bForbiddenTechniqueUsedThisBattle = true.
 * A second Forbidden Technique cannot be used in the same battle.
 * Checked at the start of ExecuteSkill() — blocked with a warning if already used.
 *
 * SPIRITCALLER SPIRIT CONFLUENCE (GDD § 7)
 * ──────────────────────────────────────────
 * All 6 spirit forms are summoned simultaneously. Targets all entities
 * including allies. bConfluenceActive bypasses normal EVTargetScope rules.
 * Auto-resolves 30 seconds after activation (timed by VCombatComponent).
 * Cleared by calling EndConfluence() from VCombatComponent's timer.
 *
 * MIRRORCLAD PERFECT MIRROR (GDD § 7)
 * ─────────────────────────────────────
 * Reads LastAttacker (set by NotifyAttackedBy) to identify the enemy to mirror.
 * Temporarily copies that enemy's VCombatComponent skill slot loadout.
 * Original skill set is saved in OriginalSkills and restored when the Burst Phase ends.
 * During mirror mode, BuildEffectsFromSkillNode uses the mirrored skill data.
 *
 * GDD reference: § 3 (Combat), § 5 (Skill System), § 7 (Class — Spiritcaller, Mirrorclad)
 * Phase 50 — Skill Effect Executor
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVSkillEffectExecutor : public UActorComponent
{
	GENERATED_BODY()

public:

	UVSkillEffectExecutor();


	// ─────────────────────────────────────────────────────────────────────
	// DELEGATES
	// ─────────────────────────────────────────────────────────────────────

	/** Fires when this character uses a Forbidden Technique. */
	UPROPERTY(BlueprintAssignable, Category = "Skill Executor")
	FVOnForbiddenTechniqueUsed OnForbiddenTechniqueUsed;

	/** Fires when this Spiritcaller activates Spirit Confluence. */
	UPROPERTY(BlueprintAssignable, Category = "Skill Executor")
	FVOnConfluenceActivated OnConfluenceActivated;

	/** Fires when this Mirrorclad activates Perfect Mirror. */
	UPROPERTY(BlueprintAssignable, Category = "Skill Executor")
	FVOnMirrorActivated OnMirrorActivated;

	/** Fires after every successful skill execution. */
	UPROPERTY(BlueprintAssignable, Category = "Skill Executor")
	FVOnSkillExecuted OnSkillExecuted;


	// ─────────────────────────────────────────────────────────────────────
	// SETUP
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Cache references to the sibling components this executor reads every execution.
	 * Call from AVBaseCharacter::BeginPlay() after all components are initialized.
	 *
	 * @param InCombatComponent   The character's VCombatComponent (action slots).
	 * @param InChainTracker      The battle-level VChainReactionTracker component.
	 * @param InMomentumGauge     The party-wide VMomentumGauge component.
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Executor")
	void InitializeComponents(
		UVCombatComponent*      InCombatComponent,
		UVChainReactionTracker* InChainTracker,
		UVMomentumGauge*        InMomentumGauge);

	/**
	 * Reset all per-battle state flags at the start of each new battle.
	 * Clears: bForbiddenTechniqueUsedThisBattle, bConfluenceActive, mirror state.
	 * Call from VCombatComponent::ResetForNewBattle().
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Executor")
	void ResetForNewBattle();


	// ─────────────────────────────────────────────────────────────────────
	// MAIN EXECUTION ENTRY POINT
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Execute a skill used by the owner character.
	 *
	 * This is the single entry point called by VCombatComponent when the player
	 * or AI selects a skill to use. Runs the full 8-step execution pipeline.
	 *
	 * Returns false (no-op) in these cases:
	 *   - SkillNode is null
	 *   - Owner is dead
	 *   - Owner cannot afford the MP cost (UseMP returns false)
	 *   - Skill is Forbidden and bForbiddenTechniqueUsedThisBattle is true
	 *   - Owner's action economy lacks the required action slot
	 *
	 * @param SkillNode       The skill being used. Must not be null.
	 * @param AllCombatants   Everyone in the battle (party + enemies).
	 *                        Used for target resolution. Must not contain null entries.
	 * @param SelectedTarget  Single-target skills use this; AoE skills ignore it.
	 *                        Pass null for self or AoE skills.
	 * @return True if the skill executed successfully; false if blocked.
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Executor")
	bool ExecuteSkill(
		UVSkillNode*                     SkillNode,
		const TArray<AVBaseCharacter*>&  AllCombatants,
		AVBaseCharacter*                 SelectedTarget);


	// ─────────────────────────────────────────────────────────────────────
	// MIRRORCLAD — PERFECT MIRROR INTERFACE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Record the last character that attacked this executor's owner.
	 * Mirrorclad reads this in ActivatePerfectMirror() to know whose skill set to copy.
	 *
	 * Call this from AVBaseCharacter::TakeDamage() or from VGuardParrySystem
	 * when processing incoming attacks.
	 *
	 * @param Attacker    The character who just attacked the owner.
	 * @param AttackerSkill  The skill they used (saved for display purposes only).
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Executor")
	void NotifyAttackedBy(AVBaseCharacter* Attacker, const UVSkillNode* AttackerSkill);

	/**
	 * Activate Perfect Mirror — copy the last attacker's skill slots.
	 * Only valid when owner's class is EVClassType::Mirrorclad.
	 * Saves the owner's original skill loadout to OriginalSkillSlots, then
	 * overwrites the active slots with the last attacker's skills.
	 * Broadcasts OnMirrorActivated.
	 *
	 * Mirror mode lasts one Burst Phase. Call EndPerfectMirror() when the
	 * Burst Phase ends (bound via VBurstSystem::OnBurstPhaseEnded).
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Executor")
	void ActivatePerfectMirror();

	/**
	 * Restore the owner's original skill loadout when their Burst Phase ends.
	 * Clears bMirrorSkillsActive and replaces active slots with OriginalSkillSlots.
	 * Bound to VBurstSystem::OnBurstPhaseEnded in InitializeComponents().
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Executor")
	void EndPerfectMirror();


	// ─────────────────────────────────────────────────────────────────────
	// SPIRITCALLER — SPIRIT CONFLUENCE INTERFACE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * End the Spirit Confluence state after 30 seconds.
	 * Clears bConfluenceActive. Called by a timer set in VCombatComponent
	 * when OnConfluenceActivated fires.
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Executor")
	void EndConfluence();

	/**
	 * Returns true if Spirit Confluence is currently active.
	 * Used by the HUD to show the Confluence overlay and by targeting to override scope.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Executor")
	bool IsConfluenceActive() const { return bConfluenceActive; }

	/**
	 * Returns true if Perfect Mirror is currently active.
	 * Used by the HUD to show mirrored skill panel styling.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Executor")
	bool IsMirrorActive() const { return bMirrorSkillsActive; }

	/**
	 * Returns true if a Forbidden Technique has been used this battle.
	 * VInCombatSkillMenuWidget grays out Forbidden Technique nodes when true.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Executor")
	bool HasUsedForbiddenTechniqueThisBattle() const { return bForbiddenTechniqueUsedThisBattle; }


private:

	// ─────────────────────────────────────────────────────────────────────
	// CACHED COMPONENT REFERENCES
	// ─────────────────────────────────────────────────────────────────────

	/** The owner's combat component — used to consume action slots. */
	UPROPERTY()
	TObjectPtr<UVCombatComponent> CombatComponent;

	/** Shared chain reaction tracker — records element sequences. */
	UPROPERTY()
	TObjectPtr<UVChainReactionTracker> ChainTracker;

	/** Shared momentum gauge — notified when kills and breaks occur. */
	UPROPERTY()
	TObjectPtr<UVMomentumGauge> MomentumGauge;


	// ─────────────────────────────────────────────────────────────────────
	// PER-BATTLE STATE FLAGS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * True once a Forbidden Technique has been used this battle.
	 * Prevents a second Forbidden Technique from firing (GDD § 5.3).
	 * Reset to false by ResetForNewBattle().
	 */
	bool bForbiddenTechniqueUsedThisBattle = false;

	/**
	 * True while Spiritcaller's Spirit Confluence is active.
	 * Overrides EVTargetScope to ALL entities during target resolution.
	 * Cleared by EndConfluence() after 30 seconds.
	 */
	bool bConfluenceActive = false;

	/**
	 * True while Mirrorclad's Perfect Mirror is active.
	 * Causes BuildEffectsFromSkillNode to use MirroredSkillSlots instead of
	 * the owner's original slots.
	 * Cleared by EndPerfectMirror() when the Burst Phase ends.
	 */
	bool bMirrorSkillsActive = false;


	// ─────────────────────────────────────────────────────────────────────
	// MIRRORCLAD STATE
	// ─────────────────────────────────────────────────────────────────────

	/** The last enemy that attacked the owner (for Perfect Mirror targeting). */
	TWeakObjectPtr<AVBaseCharacter> LastAttacker;

	/**
	 * The skill the last attacker used. Stored for display only — the HUD
	 * shows "Mirroring: [SkillName]" during the activation flash.
	 */
	UPROPERTY()
	TObjectPtr<const UVSkillNode> LastAttackerSkill;

	/**
	 * The owner's original skill slot loadout, saved before Perfect Mirror activates.
	 * Restored by EndPerfectMirror() when the Burst Phase ends.
	 */
	UPROPERTY()
	TArray<TObjectPtr<UVSkillNode>> OriginalSkillSlots;

	/**
	 * The mirrored enemy's skill nodes, copied during ActivatePerfectMirror().
	 * BuildEffectsFromSkillNode reads from this array during mirror mode.
	 */
	UPROPERTY()
	TArray<TObjectPtr<UVSkillNode>> MirroredSkillSlots;


	// ─────────────────────────────────────────────────────────────────────
	// INTERNAL HELPERS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Resolve the list of target characters from a skill's TargetScope.
	 * Returns the subset of AllCombatants that matches the scope.
	 *
	 * If bConfluenceActive is true, all entries in AllCombatants are returned
	 * regardless of the scope field (Spiritcaller Confluence targets everyone).
	 *
	 * @param Caster         The character using the skill.
	 * @param SkillNode      Provides TargetScope and element.
	 * @param AllCombatants  Full battle participant list.
	 * @param SelectedTarget Single-target override (used for SingleEnemy / SingleAlly).
	 * @return               The resolved list of targets (may be empty if all dead).
	 */
	TArray<AVBaseCharacter*> ResolveTargets(
		AVBaseCharacter*                Caster,
		const UVSkillNode*              SkillNode,
		const TArray<AVBaseCharacter*>& AllCombatants,
		AVBaseCharacter*                SelectedTarget) const;

	/**
	 * Construct the ordered list of UVSkillEffect objects for a skill.
	 * Reads the bIs* flags on SkillNode and creates the matching subclass instance.
	 * Order: Damage first, then Status, then Buff, then Reposition, then Heal/Summon.
	 *
	 * During mirror mode, reads from MirroredSkillSlots instead of SkillNode directly
	 * (but SkillNode is still passed for metadata like element type and power).
	 *
	 * @param SkillNode  The skill being executed.
	 * @param Caster     Used to compute HealAmount (MAG * PowerMultiplier).
	 * @return           Ordered list of effect objects ready to Execute().
	 */
	TArray<UVSkillEffect*> BuildEffectsFromSkillNode(
		const UVSkillNode*  SkillNode,
		AVBaseCharacter*    Caster) const;

	/**
	 * Perform Forbidden Technique pre-processing before effect execution.
	 * Drains all MP from the caster (sets CurrentMP to 0).
	 * Sets bForbiddenTechniqueUsedThisBattle = true.
	 * Broadcasts OnForbiddenTechniqueUsed.
	 *
	 * @param Caster  The character using the Forbidden Technique.
	 */
	void ProcessForbiddenTechniquePreExecution(AVBaseCharacter* Caster);

	/**
	 * Consume the action slot matching SkillNode.ActionSlotType.
	 * Calls UsePrimaryAction() or UseQuickAction() on the CombatComponent.
	 * Passive skills do not consume an action.
	 *
	 * @param SkillNode  Provides the ActionSlotType.
	 */
	void ConsumeActionSlot(const UVSkillNode* SkillNode);

	/**
	 * Returns true if the owner has the required action slot available
	 * for this skill. Used as a pre-flight check before executing.
	 *
	 * @param SkillNode  Provides the ActionSlotType.
	 * @return True if the action can be spent; false if the slot is used up.
	 */
	bool CanAffordActionSlot(const UVSkillNode* SkillNode) const;
};
