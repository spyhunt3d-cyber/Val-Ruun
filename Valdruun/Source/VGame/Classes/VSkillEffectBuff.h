#pragma once

#include "CoreMinimal.h"
#include "VSkillEffect.h"
#include "VTypes.h"
#include "VSkillEffectBuff.generated.h"


/**
 * UVSkillEffectBuff
 *
 * Adds a temporary stat modifier (FVActiveBuff) to each target character.
 * Buff parameters (stat, multiplier, duration) are set on this object by
 * UVSkillEffectExecutor::BuildEffectsFromSkillNode() before Execute() is called.
 *
 * BUFF STORAGE
 * ─────────────
 * Active buffs are stored in a TArray<FVActiveBuff> on each AVBaseCharacter.
 * (Phase 51 will expose this via GetStatWithModifiers().)
 * This effect appends to that array or updates an existing entry if BuffID matches.
 *
 * MIRRORCLAD NOTE
 * ────────────────
 * When Mirrorclad uses Perfect Mirror and copies an enemy buff skill, the
 * executor sets bIsDebuff = true on the resulting FVActiveBuff so the HUD
 * can distinguish copied debuffs from natural party buffs.
 *
 * GDD reference: § 5 (Skill System — buff skills), § 7 (Mirrorclad class)
 * Phase 50 — Skill Effect Executor
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSkillEffectBuff : public UVSkillEffect
{
	GENERATED_BODY()

public:

	/**
	 * Which stat this buff modifies.
	 * Set by VSkillEffectExecutor before Execute() is called.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Buff Effect")
	EVBuffStatTarget StatTarget = EVBuffStatTarget::ATK;

	/**
	 * The fractional multiplier for the stat (positive = buff, negative = debuff).
	 * Set by VSkillEffectExecutor before Execute() is called.
	 * Example: 0.25 = +25% ATK, -0.20 = -20% SPD.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Buff Effect")
	float Multiplier = 0.0f;

	/**
	 * How many turns this buff lasts on each target.
	 * Set by VSkillEffectExecutor from the SkillNode data.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Buff Effect")
	int32 Duration = 0;

	/**
	 * If true, this buff was sourced from an enemy skill (a debuff on a party member).
	 * The executor sets this when Mirrorclad copies an enemy buff.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Buff Effect")
	bool bIsDebuff = false;

	/** UVSkillEffect interface */
	virtual void Execute(
		AVBaseCharacter*                Caster,
		const TArray<AVBaseCharacter*>& Targets,
		const UVSkillNode*              SkillNode,
		UWorld*                         World) override;

	virtual EVSkillEffectType GetEffectType() const override
	{
		return EVSkillEffectType::Buff;
	}
};
