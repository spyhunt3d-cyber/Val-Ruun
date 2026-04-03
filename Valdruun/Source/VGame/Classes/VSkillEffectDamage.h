#pragma once

#include "CoreMinimal.h"
#include "VSkillEffect.h"
#include "VSkillEffectDamage.generated.h"


/**
 * UVSkillEffectDamage
 *
 * Deals HP damage to each target using VDamageCalculator.
 * This is the most common effect type — every offensive skill uses it.
 *
 * HOW DAMAGE IS CALCULATED
 * ─────────────────────────
 * Reads SkillNode.PowerMultiplier as the base skill multiplier.
 * Reads SkillNode.SkillElement for elemental matching via VElementalTable.
 * Rolls a crit via VCriticalHitSystem using the caster's bonus crit chance.
 * Checks VBreakSystem.IsStaggered() for the stagger damage bonus (×1.5).
 * Passes everything into VDamageCalculator.CalculateDamage() to get FVDamageResult.
 * Calls AVBaseCharacter::TakeDamage() on each target with the final damage.
 * Also calls UVBreakSystem::TryBreakLayer() — Null element bypasses all shields.
 *
 * FORBIDDEN TECHNIQUE SELF-DAMAGE
 * ─────────────────────────────────
 * If bApplySelfDamage is true, the caster also takes SelfDamagePercent of the
 * total damage dealt to the primary target. This is set by VSkillEffectExecutor
 * when the skill node type is EVSkillNodeType::Forbidden.
 *
 * GDD reference: § 3.1 (Combat — Damage Formula), § 5.3 (Forbidden Techniques)
 * Phase 50 — Skill Effect Executor
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSkillEffectDamage : public UVSkillEffect
{
	GENERATED_BODY()

public:

	/**
	 * When true, the caster takes self-damage equal to SelfDamagePercent of
	 * the damage dealt to the first target. Set to true for Forbidden Techniques
	 * that have a self-damage component (GDD § 5.3 — "some Forbidden Techniques
	 * have self-damage components").
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Damage Effect")
	bool bApplySelfDamage = false;

	/**
	 * Fraction of primary target damage reflected back onto the caster.
	 * Only used when bApplySelfDamage = true.
	 * Example: 0.25 means caster takes 25% of the damage they dealt.
	 * Set by VSkillEffectExecutor based on the SkillNode's Forbidden Technique data.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Damage Effect")
	float SelfDamagePercent = 0.0f;

	/** UVSkillEffect interface */
	virtual void Execute(
		AVBaseCharacter*                Caster,
		const TArray<AVBaseCharacter*>& Targets,
		const UVSkillNode*              SkillNode,
		UWorld*                         World) override;

	virtual EVSkillEffectType GetEffectType() const override
	{
		return EVSkillEffectType::Damage;
	}
};
