#pragma once

#include "CoreMinimal.h"
#include "VSkillEffect.h"
#include "VSkillEffectSummon.generated.h"

// Forward declarations
class AVBaseCharacter;


/**
 * UVSkillEffectSummon
 *
 * Spawns a companion spirit beast into the battle via UWorld::SpawnActor.
 * Used exclusively by Spiritcaller class skills (GDD § 7 — Spiritcaller).
 *
 * WHAT IS A SPIRIT BEAST?
 * ────────────────────────
 * Spirit beasts are lightweight AVBaseCharacter subclasses that enter the
 * battle field as temporary allies. They act on their own turn in the
 * ATB+ queue and despawn when the Spiritcaller's skill ends or they
 * are defeated. The Spiritcaller can have up to MaxActiveSpiritBeasts
 * active at once (GDD § 7 — "Spirit Confluence summons all 6 forms").
 *
 * SUMMON FLOW
 * ────────────
 * 1. VSkillEffectExecutor calls Execute().
 * 2. Execute() checks that MaxActiveSpiritBeasts has not been reached.
 * 3. Spawns SpiritBeastClass at SpawnOffset from the caster's world location.
 * 4. Calls VCombatComponent::SetTurnQueue() to inject the spirit into the turn order.
 * 5. Broadcasts OnSpiritBeastSummoned so the HUD can add the spirit's health bar.
 *
 * SPIRIT CONFLUENCE SPECIAL CASE (GDD § 7 — "Spirit Confluence")
 * ────────────────────────────────────────────────────────────────
 * Spirit Confluence (Spiritcaller Signature skill) summons all 6 spirit forms
 * simultaneously, targeting ALL entities including allies.
 * VSkillEffectExecutor sets bConfluenceActive on the executor before calling Execute(),
 * which bypasses the MaxActiveSpiritBeasts cap for that one burst.
 *
 * GDD reference: § 7 (Spiritcaller class), § 3 (Combat — turn queue)
 * Phase 50 — Skill Effect Executor
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSkillEffectSummon : public UVSkillEffect
{
	GENERATED_BODY()

public:

	/**
	 * The AVBaseCharacter subclass to spawn as the spirit beast.
	 * Set by VSkillEffectExecutor::BuildEffectsFromSkillNode() from the
	 * Spiritcaller's skill data. If null, Execute() logs a warning and no-ops.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Summon Effect")
	TSubclassOf<AVBaseCharacter> SpiritBeastClass;

	/**
	 * How many spirit beasts the Spiritcaller can have active at once.
	 * Spirit Confluence bypasses this cap when bConfluenceOverride is true.
	 * GDD § 7 does not specify a number for normal summons — defaulting to 1.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Summon Effect")
	int32 MaxActiveSpiritBeasts = 1;

	/**
	 * If true, the MaxActiveSpiritBeasts cap is ignored for this execution.
	 * Set by VSkillEffectExecutor when the Spiritcaller's Spirit Confluence
	 * Signature skill fires, allowing all 6 forms to be summoned at once.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Summon Effect")
	bool bConfluenceOverride = false;

	/**
	 * Offset from the caster's world position where the spirit beast spawns.
	 * Prevents spirits from spawning exactly on top of the caster.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Summon Effect")
	FVector SpawnOffset = FVector(150.0f, 0.0f, 0.0f);

	/** UVSkillEffect interface */
	virtual void Execute(
		AVBaseCharacter*                Caster,
		const TArray<AVBaseCharacter*>& Targets,
		const UVSkillNode*              SkillNode,
		UWorld*                         World) override;

	virtual EVSkillEffectType GetEffectType() const override
	{
		return EVSkillEffectType::Summon;
	}
};
