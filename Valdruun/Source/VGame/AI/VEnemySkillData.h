// VEnemySkillData.h
// A single skill entry for an enemy or boss.
// This is a pure UDataAsset — all fields are set by designers in the editor.
// The AI decision tree (VEnemyAIDecisionTree) selects from a VEnemySkillSet
// at runtime and passes the chosen UVEnemySkillData* to ExecuteAISkill on
// the controller, which fires a BlueprintImplementableEvent for Blueprint to execute.
//
// Create one DataAsset per skill: DA_EnemySkill_<EnemyID>_<SkillName>
// (e.g. DA_EnemySkill_Ashwolf_ScorchBreath)

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VEnemySkillData.generated.h"

/**
 * UVEnemySkillData
 *
 * Describes one skill available to an enemy or boss.
 * Enemies reference a UVEnemySkillSet DataAsset (on UVEnemyData) which holds
 * an array of these. The AI decision tree reads the fields here to decide
 * whether and when to use each skill.
 */
UCLASS(BlueprintType)
class VGAME_API UVEnemySkillData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // -------------------------------------------------------------------------
    // Identity
    // -------------------------------------------------------------------------

    /** Unique ID used to look up this skill in logs and cooldown maps.
     *  Matches the DataAsset name by convention (e.g. "EnemySkill_ScorchBreath"). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Identity")
    FName SkillID;

    /** Display name shown on the enemy's telegraph panel above its portrait
     *  in the turn queue. Localised. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Identity")
    FText DisplayName;

    /** Short description for the player to read in the Bestiary detail page
     *  once the enemy has been observed using this skill. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Identity")
    FText Description;

    // -------------------------------------------------------------------------
    // Categorisation — used by the decision tree for filtering
    // -------------------------------------------------------------------------

    /** What kind of action this skill performs.
     *  The decision tree filters by type (e.g. skips Shield skills if shields are full). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Type")
    EVEnemySkillType SkillType = EVEnemySkillType::PhysicalAttack;

    /** Who this skill targets. Passed to Blueprint so it can resolve actual targets
     *  from the current formation before executing the skill. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Type")
    EVEnemyTargetType TargetType = EVEnemyTargetType::SingleLowestHP;

    /** Element of the skill's damage. EVElementType::None for non-elemental. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Type")
    EVElementType ElementType = EVElementType::None;

    // -------------------------------------------------------------------------
    // Damage / Effect
    // -------------------------------------------------------------------------

    /** Base damage multiplier applied on top of the enemy's ATK stat.
     *  1.0 = normal hit. 2.0 = twice the base ATK. 0 for non-damaging skills. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Damage", meta = (ClampMin = "0.0", ClampMax = "10.0"))
    float DamageMultiplier = 1.0f;

    /** Status effect to apply on hit. EVStatusEffect::None if the skill inflicts no status. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Damage")
    EVStatusEffect AppliedStatus = EVStatusEffect::None;

    /** Chance [0,1] that AppliedStatus is actually applied when the skill hits.
     *  Ignored when AppliedStatus is None. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Damage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float StatusApplyChance = 0.5f;

    /** For GravityAbility: percentage of target's current HP dealt as damage.
     *  Only used when SkillType == GravityAbility. Cannot reduce HP below
     *  ValdruunConstants::GravityAbilityMinHPPercent (1%). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Damage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float GravityDamagePercent = 0.5f;

    /** Number of hits in a multi-hit skill (e.g. triple strike). 1 = single hit. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Damage", meta = (ClampMin = "1", ClampMax = "8"))
    int32 HitCount = 1;

    // -------------------------------------------------------------------------
    // Decision Tree Weighting
    // -------------------------------------------------------------------------

    /** Base selection weight. Higher = more likely to be chosen when multiple
     *  skills pass the filter. The decision tree multiplies this by behaviour-mode
     *  modifiers before the weighted random roll. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|AI", meta = (ClampMin = "1", ClampMax = "100"))
    int32 SelectionWeight = 10;

    /** Turns this skill is unavailable after being used.
     *  Clamped to [EnemySkillMinCooldownTurns, EnemySkillMaxCooldownTurns] at runtime. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|AI", meta = (ClampMin = "1", ClampMax = "10"))
    int32 CooldownTurns = 2;

    /** Minimum HP percent [0,1] the enemy must be at or below to use this skill.
     *  1.0 = always available. 0.2 = only when below 20% HP (desperation skills). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|AI", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float RequiredMaxHPPercent = 1.0f;

    /** Minimum HP percent [0,1] the enemy must be at or above to use this skill.
     *  0.0 = always available. 0.5 = only when above 50% HP (early-fight buffs). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|AI", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float RequiredMinHPPercent = 0.0f;

    /** If true, this skill is only used when on Hard difficulty (The Nullborn).
     *  Lets designers add brutal phase-two options that don't appear on easier modes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|AI")
    bool bNullbornOnly = false;

    // -------------------------------------------------------------------------
    // Telegraph / Player Preview
    // -------------------------------------------------------------------------

    /** Intent icon shown in the turn queue the turn BEFORE this skill fires.
     *  Reuses the EVActionIntentType enum that already drives the queue display
     *  (Phase 33). Blueprint reads this from the selected skill and sets the
     *  portrait icon so the player can react. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Telegraph")
    EVActionIntentType TelegraphIntentType = EVActionIntentType::MagicAttack;

    /** Optional short text shown on the telegraph panel alongside the icon
     *  (e.g. "Scorch Breath (Fire)"). If empty, the DisplayName is used. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Telegraph")
    FText TelegraphHintText;

    // -------------------------------------------------------------------------
    // Summon (only used when SkillType == Summon)
    // -------------------------------------------------------------------------

    /** Enemy IDs to spawn. The battle manager spawns these actors.
     *  Capped to ValdruunConstants::EnemySummonMaxUnitsPerSkill at runtime. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill|Summon")
    TArray<FName> SummonEnemyIDs;
};
