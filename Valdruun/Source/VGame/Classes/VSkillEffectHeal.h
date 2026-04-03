#pragma once

#include "CoreMinimal.h"
#include "VSkillEffect.h"
#include "VSkillEffectHeal.generated.h"


// =============================================================================
// HEAL TYPE ENUM
// =============================================================================

/**
 * EVHealType
 *
 * Determines whether this heal effect restores HP or MP.
 * Some skills restore both (BloodriteHealer class passives) — in that case
 * VSkillEffectExecutor creates two separate UVSkillEffectHeal objects, one per type.
 */
UENUM(BlueprintType)
enum class EVHealType : uint8
{
    HP  UMETA(DisplayName = "HP"),  // Restores current HP (calls AVBaseCharacter::Heal)
    MP  UMETA(DisplayName = "MP")   // Restores current MP (direct stat modification)
};


// =============================================================================
// EFFECT CLASS
// =============================================================================

/**
 * UVSkillEffectHeal
 *
 * Restores HP or MP to each target.
 *
 * HP HEAL
 * ────────
 * Calls AVBaseCharacter::Heal(Amount) for each target.
 * Heal() caps at MaxHP internally — no need to clamp here.
 * Does not trigger the heal on a dead character (Heal() logs a warning for dead
 * characters; use a dedicated revive skill type for resurrection).
 *
 * MP RESTORE
 * ───────────
 * Directly adds Amount to BaseStats.CurrentMP, clamped to MaxMP.
 * There is no AVBaseCharacter::RestoreMP() — MP restoration goes through this effect.
 *
 * HEAL POWER
 * ───────────
 * BaseHealAmount is set by VSkillEffectExecutor from SkillNode.PowerMultiplier
 * multiplied by the caster's MAG stat. This scales healing with the healer's
 * magic power, matching the GDD formula in § 3.5 (Healing Formula):
 *   HealAmount = MAG * PowerMultiplier
 *
 * REVIVE NOTE
 * ────────────
 * This class does NOT revive dead characters (bIsDead = true).
 * Revive is handled by SkillNode.bIsReviveSkill — VSkillEffectExecutor creates
 * a separate Heal effect with bIsRevive = true which calls a future ReviveCharacter()
 * path. That hook is stubbed here for Phase 51.
 *
 * GDD reference: § 3.5 (Healing Formula), § 5 (BloodriteHealer class)
 * Phase 50 — Skill Effect Executor
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSkillEffectHeal : public UVSkillEffect
{
	GENERATED_BODY()

public:

	/**
	 * Whether this heal restores HP or MP.
	 * Set by VSkillEffectExecutor before Execute() is called.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Heal Effect")
	EVHealType HealType = EVHealType::HP;

	/**
	 * The flat amount to restore, already computed by the executor.
	 * Formula: Caster.MAG * SkillNode.PowerMultiplier.
	 * The executor multiplies these once and passes the result here so
	 * Execute() can be stateless with respect to stat queries.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Heal Effect")
	float HealAmount = 0.0f;

	/**
	 * If true, this heal can revive a dead target (bIsDead = true).
	 * Dead characters are revived with HealAmount HP.
	 * Default false — normal heals do not revive.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Heal Effect")
	bool bIsRevive = false;

	/** UVSkillEffect interface */
	virtual void Execute(
		AVBaseCharacter*                Caster,
		const TArray<AVBaseCharacter*>& Targets,
		const UVSkillNode*              SkillNode,
		UWorld*                         World) override;

	virtual EVSkillEffectType GetEffectType() const override
	{
		return EVSkillEffectType::Heal;
	}
};
