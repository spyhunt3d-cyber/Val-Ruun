#pragma once

#include "CoreMinimal.h"
#include "VSkillEffect.h"
#include "VTypes.h"
#include "VSkillEffectStatus.generated.h"


/**
 * UVSkillEffectStatus
 *
 * Applies a status effect to each target via UVStatusEffectManager::ApplyEffect().
 *
 * The effect type and duration are read from SkillNode.AppliedStatusEffect and
 * SkillNode.StatusEffectDuration at Execute() time — this effect object itself
 * carries no data. That keeps VSkillEffectExecutor's BuildEffectsFromSkillNode()
 * simple: just NewObject<UVSkillEffectStatus> and push it into the list.
 *
 * APPLICATION LOGIC
 * ──────────────────
 * Iterates Targets and calls StatusEffectManager->ApplyEffect() on each target
 * that is alive and has a StatusEffectManager component.
 * Does NOT apply the status if the target is Immune (future: check resist table).
 *
 * STAGGER NOTE
 * ─────────────
 * Stagger is applied by VBreakSystem::ApplyStagger(), not by this class.
 * EVStatusEffect::Stagger will still reach ApplyEffect() here, but VStatusEffectManager
 * will forward it to the character's BreakSystem if the break system is active.
 *
 * GDD reference: § 3.3 (Status Effects), § 5 (Skill System)
 * Phase 50 — Skill Effect Executor
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSkillEffectStatus : public UVSkillEffect
{
	GENERATED_BODY()

public:

	/** UVSkillEffect interface */
	virtual void Execute(
		AVBaseCharacter*                Caster,
		const TArray<AVBaseCharacter*>& Targets,
		const UVSkillNode*              SkillNode,
		UWorld*                         World) override;

	virtual EVSkillEffectType GetEffectType() const override
	{
		return EVSkillEffectType::Status;
	}
};
