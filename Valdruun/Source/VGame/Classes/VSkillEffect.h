#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VSkillEffect.generated.h"

// Forward declarations — full includes in subclass .cpp files.
class AVBaseCharacter;
class UVSkillNode;


// =============================================================================
// EFFECT TYPE ENUM
// =============================================================================

/**
 * EVSkillEffectType
 *
 * Identifies which concrete subclass of UVSkillEffect is being executed.
 * Used by VSkillEffectExecutor::BuildEffectsFromSkillNode() to construct
 * the ordered effect list from a UVSkillNode's flag fields.
 *
 * Each enum value maps to exactly one UVSkillEffect subclass:
 *   Damage     → UVSkillEffectDamage
 *   Status     → UVSkillEffectStatus
 *   Buff       → UVSkillEffectBuff
 *   Reposition → UVSkillEffectReposition
 *   Heal       → UVSkillEffectHeal
 *   Summon     → UVSkillEffectSummon
 *   Shield     → handled inline in UVSkillEffectExecutor via UVBreakSystem
 */
UENUM(BlueprintType)
enum class EVSkillEffectType : uint8
{
    Damage      UMETA(DisplayName = "Damage"),       // Deals HP damage via VDamageCalculator
    Status      UMETA(DisplayName = "Status"),       // Applies a status effect via VStatusEffectManager
    Buff        UMETA(DisplayName = "Buff"),         // Adds a temporary stat modifier to party or enemy
    Reposition  UMETA(DisplayName = "Reposition"),  // Moves a character to a different row
    Heal        UMETA(DisplayName = "Heal"),         // Restores HP or MP
    Summon      UMETA(DisplayName = "Summon"),       // Spawns a spirit beast via UWorld::SpawnActor
    Shield      UMETA(DisplayName = "Shield")        // Adds or removes Null Shield layers (UVBreakSystem)
};


// =============================================================================
// BASE EFFECT CLASS
// =============================================================================

/**
 * UVSkillEffect
 *
 * Abstract base class for all discrete combat effects attached to a skill.
 * Every skill in Valdruun can produce one or more effects — for example,
 * an attack might deal Damage AND apply a Status effect on the same hit.
 *
 * Subclasses implement the Execute() method with the logic for their
 * specific effect type. The executor (UVSkillEffectExecutor) builds a
 * list of these objects at skill-use time, then calls Execute() on each
 * in sequence against the resolved target list.
 *
 * LIFECYCLE
 * ──────────
 * Effects are transient UObjects created by UVSkillEffectExecutor::BuildEffectsFromSkillNode().
 * They are not stored between frames — a new set is constructed every time a skill fires.
 * Do not hold persistent state in effect objects; all per-character battle state lives
 * in the character's components (VCombatComponent, VStatusEffectManager, etc.).
 *
 * GDD reference: § 3 (Combat System), § 5 (Skill System)
 * Phase 50 — Skill Effect Executor
 */
UCLASS(Abstract, BlueprintType)
class VGAME_API UVSkillEffect : public UObject
{
	GENERATED_BODY()

public:

	/**
	 * Execute this effect against all resolved targets.
	 *
	 * Called by UVSkillEffectExecutor after targets have been resolved
	 * and Forbidden Technique pre-processing has been performed.
	 * Subclasses apply damage, status effects, movement, etc. here.
	 *
	 * @param Caster      The character using the skill. Never null.
	 * @param Targets     The list of characters this effect applies to.
	 *                    Resolved from SkillNode.TargetScope before this call.
	 *                    May be empty for self-target skills if the caster died mid-combo.
	 * @param SkillNode   The data asset of the skill being used. Read-only.
	 *                    Provides PowerMultiplier, AppliedStatusEffect, element, etc.
	 * @param World       The UWorld used for gameplay queries (line traces, spawning, etc.).
	 *                    Pass GetWorld() from the caller; never null in a live game session.
	 */
	// UObjects cannot have true C++ pure virtuals — UHT generates a constructor
	// for every UCLASS which conflicts with = 0. Use PURE_VIRTUAL instead.
	// Subclasses MUST override both methods; a check() in the default body
	// will catch any accidental missing overrides at runtime.
	virtual void Execute(
		AVBaseCharacter*                Caster,
		const TArray<AVBaseCharacter*>& Targets,
		const UVSkillNode*              SkillNode,
		UWorld*                         World)
		PURE_VIRTUAL(UVSkillEffect::Execute, );

	/**
	 * Returns the type identifier for this effect.
	 * Used by the executor and HUD to identify what kind of effect just fired
	 * (e.g., to play the correct VFX or show the correct floating number color).
	 */
	virtual EVSkillEffectType GetEffectType() const
		PURE_VIRTUAL(UVSkillEffect::GetEffectType, return EVSkillEffectType::Damage; );
};
