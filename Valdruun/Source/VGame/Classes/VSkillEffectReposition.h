#pragma once

#include "CoreMinimal.h"
#include "VSkillEffect.h"
#include "VTypes.h"
#include "VSkillEffectReposition.generated.h"


/**
 * UVSkillEffectReposition
 *
 * Moves a character to a different row on the battlefield.
 * Used by skills that reposition the caster or a target (e.g., push an enemy
 * to the Rearguard, or pull an ally to the Vanguard).
 *
 * ROW RULES (GDD § 3.1)
 * ──────────────────────
 * Characters occupy one of three rows: Vanguard / Mid / Rearguard.
 * Row determines melee damage dealt and received (see VGameConstants.h).
 * Reposition changes AVBaseCharacter::BattleRow, which is read live by
 * VDamageCalculator::GetRowMultiplier() on every subsequent attack.
 *
 * TARGET BEHAVIOR
 * ────────────────
 * Targets are resolved by VSkillEffectExecutor to either:
 *   - Self (caster moves their own row)
 *   - Single enemy (push/pull one enemy)
 *   - All allies or all enemies (mass repositioning skill)
 *
 * If a target is already in the TargetRow, the move is silently skipped
 * for that character (no animation, no log spam).
 *
 * GDD reference: § 3.1 (Row System), § 5 (Skill System)
 * Phase 50 — Skill Effect Executor
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSkillEffectReposition : public UVSkillEffect
{
	GENERATED_BODY()

public:

	/**
	 * The row to move each target to.
	 * Set by VSkillEffectExecutor::BuildEffectsFromSkillNode() before Execute().
	 * If set to EVBattleRow::Vanguard, moves target to the front.
	 * If set to EVBattleRow::Rearguard, moves target to the back.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Reposition Effect")
	EVBattleRow TargetRow = EVBattleRow::Mid;

	/** UVSkillEffect interface */
	virtual void Execute(
		AVBaseCharacter*                Caster,
		const TArray<AVBaseCharacter*>& Targets,
		const UVSkillNode*              SkillNode,
		UWorld*                         World) override;

	virtual EVSkillEffectType GetEffectType() const override
	{
		return EVSkillEffectType::Reposition;
	}
};
