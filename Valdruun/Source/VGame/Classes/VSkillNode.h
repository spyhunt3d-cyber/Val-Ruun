#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VGameConstants.h"
#include "VSkillNode.generated.h"

// Forward declaration — used by the Summon category fields below.
// Full include in the .cpp only.
class AVBaseCharacter;

/**
 * Which action slot a skill consumes when used in combat.
 * VSkillStateTracker reads this to decide whether the action is still available
 * on the character's current turn.
 *
 * Phase 35 addition.
 */
UENUM(BlueprintType)
enum class EVSkillActionSlot : uint8
{
    /** Primary Action — attacks, offensive skills, spells. Most skills use this. */
    Primary  UMETA(DisplayName = "Primary Action"),

    /** Quick Action — repositions, defensive activations, minor off-hand skills. */
    Quick    UMETA(DisplayName = "Quick Action"),

    /**
     * Passive — no action slot consumed. The skill is always active and cannot be
     * selected from the combat menu. VSkillStateTracker marks these bIsPassive = true
     * and never lists them as selectable actions.
     */
    Passive  UMETA(DisplayName = "Passive (no action cost)")
};


/**
 * UVSkillNode
 *
 * A data asset representing a single node in a class or weapon skill tree.
 * This is PURE DATA — it has no game logic and no mutable runtime state.
 * Create instances of this in the Content Browser for every skill in the game.
 *
 * HOW NODES FIT INTO THE TREE
 * ────────────────────────────
 * Each class has 8 nodes spread across 5 tiers:
 *   Tier 1 (Standard):    Entry-level skills, SPCost 1
 *   Tier 2 (Standard):    Mid-level skills, SPCost 1–2
 *   Tier 3 (Standard):    Advanced skills, SPCost 2
 *   Tier 4 (Signature):   One signature skill per class — SPCost 3, MinLevel 16+
 *   Tier 5 (Forbidden):   One forbidden technique per class — SPCost 5, MinLevel 25+,
 *                          consumes all remaining MP on use
 *
 * Each weapon tree has 5 nodes (Tiers 1–5).
 * The Tier 5 weapon node uses EVSkillNodeType::Mastery (capstone, no combat cost).
 *
 * NAMING CONVENTION FOR NodeID
 * ─────────────────────────────
 * Use a consistent format so prerequisites can be wired by ID:
 *   Class nodes:  "ClassName_T{Tier}_{ShortName}"   e.g. "Ruinedge_T1_CleaveStrike"
 *   Weapon nodes: "WeaponType_T{Tier}_{ShortName}"  e.g. "Longsword_T1_SweepingBlade"
 *
 * SKILL POINT COSTS (from VGameConstants.h)
 * ──────────────────────────────────────────
 *   Standard:   Any value (set by designer, typically 1–2)
 *   Signature:  SignatureSkillSPCost = 3 (set by designer on the DataAsset, enforced by VSkillTree)
 *   Forbidden:  ForbiddenTechniqueSPCost = 5 (enforced by VSkillTree)
 *   Mastery:    Designer-defined (weapon capstone, typically 1–2)
 *
 * GDD reference: § 5.3 — Skill Points
 * ARCHITECTURE.md reference: § 4 — VSkillNode spec
 */
UCLASS(BlueprintType)
class VGAME_API UVSkillNode : public UDataAsset
{
	GENERATED_BODY()

public:

	// ─────────────────────────────────────────────────────────────────────
	// IDENTITY
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Unique machine-readable identifier for this node.
	 * Used by VSkillTree to track prerequisites and unlock state.
	 * Must be unique across ALL skill nodes in the game.
	 * Convention: "ClassName_T{Tier}_{ShortName}" — e.g. "Ruinedge_T1_CleaveStrike"
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName NodeID;

	/**
	 * Display name shown in the skill tree UI.
	 * Localization-ready (FText instead of FString).
	 * Example: "Cleave Strike"
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText NodeName;

	/**
	 * Full gameplay description shown in the VSkillTreeWidget tooltip.
	 * Should include: what the skill does, damage type, and any special interactions.
	 * Example: "Deal 1.4× physical damage to all enemies in the Vanguard row."
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
	FText Description;


	// ─────────────────────────────────────────────────────────────────────
	// TIER AND TYPE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Which tier this node occupies in the skill tree (1–5).
	 * Tier determines where the node appears visually in VSkillTreeWidget
	 * and gates unlock order (a tier-3 node requires a tier-2 prerequisite).
	 * Weapon trees use tiers 1–5, where tier 5 is always the Mastery capstone.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tree", meta = (ClampMin = 1, ClampMax = 5))
	int32 Tier = 1;

	/**
	 * The category of this skill node. Determines unlock rules:
	 *   Standard   — Normal unlock, any level meeting MinLevel
	 *   Signature  — Requires MinLevel >= SignatureSkillMinLevel (16)
	 *                SP cost should be SignatureSkillSPCost (3)
	 *   Forbidden  — Requires MinLevel >= ForbiddenTechniqueMinLevel (25)
	 *                SP cost should be ForbiddenTechniqueSPCost (5)
	 *                Consumes ALL remaining MP on use (IsAllMP = true)
	 *   Mastery    — Weapon tree capstone. Unlocks a permanent passive.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tree")
	EVSkillNodeType NodeType = EVSkillNodeType::Standard;


	// ─────────────────────────────────────────────────────────────────────
	// COSTS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Skill Points required to UNLOCK this node in the skill tree.
	 * Paid once at unlock time from the character's SkillPointsAvailable.
	 *
	 * Expected values per NodeType (from VGameConstants.h):
	 *   Standard:  1–2 (designer's choice)
	 *   Signature: SignatureSkillSPCost = 3
	 *   Forbidden: ForbiddenTechniqueSPCost = 5
	 *   Mastery:   1–2 (designer's choice)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Costs", meta = (ClampMin = 1))
	int32 SPCost = 1;

	/**
	 * MP consumed each time this skill is USED in combat.
	 * 0.0 means the skill is a passive (no activation cost).
	 * For Forbidden nodes: this value is IGNORED at runtime — the skill always
	 * drains all remaining MP. IsAllMPSkill() returns true in that case.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Costs", meta = (ClampMin = 0.0f))
	float MPCost = 0.0f;

	/**
	 * Fraction of the caster's current HP sacrificed when this skill is used (GDD § 5.3).
	 * Only meaningful when NodeType == EVSkillNodeType::Forbidden.
	 * Default 0.15 = 15% HP self-damage. Clamped 0–1 in the editor.
	 * VSkillEffectExecutor reads this value when building UVSkillEffectDamage for Forbidden skills.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Costs",
		meta = (ClampMin = 0.0f, ClampMax = 1.0f, EditCondition = "NodeType == EVSkillNodeType::Forbidden"))
	float ForbiddenSelfDamagePercent = 0.15f;

	/**
	 * True if this skill is passive — it applies automatically and has no MP cost.
	 * Passive skills cannot be selected as actions in combat; they take effect
	 * whenever their trigger condition is met.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Costs")
	bool bIsPassive = false;


	// ─────────────────────────────────────────────────────────────────────
	// PREREQUISITES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * NodeIDs of other skill nodes that must be unlocked BEFORE this node
	 * can be unlocked. Leave empty for Tier 1 nodes (no prerequisites needed).
	 *
	 * VSkillTree::CanUnlockNode() checks every ID in this array against
	 * the character's set of already-unlocked node IDs.
	 *
	 * Example: "Ruinedge_T2_WoundingSlash" requires "Ruinedge_T1_CleaveStrike"
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prerequisites")
	TArray<FName> Prerequisites;


	// ─────────────────────────────────────────────────────────────────────
	// OWNERSHIP — which class or weapon tree owns this node
	// Exactly one of these should be non-None per node asset.
	// Class skill nodes set ClassOwner and leave WeaponOwner = None.
	// Weapon skill nodes set WeaponOwner and leave ClassOwner = None.
	// Used by UVDataRegistry::GetClassSkillNodes / GetWeaponSkillNodes.
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * The class whose skill tree this node belongs to.
	 * Set to the owning class (e.g. EVClassType::Ruinedge) for class skill nodes.
	 * Leave as None for weapon skill nodes.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ownership")
	EVClassType ClassOwner = EVClassType::None;

	/**
	 * The weapon type whose skill tree this node belongs to.
	 * Set to the owning weapon (e.g. EVWeaponType::Longsword) for weapon skill nodes.
	 * Leave as None for class skill nodes.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ownership")
	EVWeaponType WeaponOwner = EVWeaponType::None;


	// ─────────────────────────────────────────────────────────────────────
	// LEVEL REQUIREMENT
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Minimum character level required to unlock this node.
	 * VSkillTree::CanUnlockNode() enforces both this value AND the
	 * type-based minimum (Signature: 16, Forbidden: 25).
	 * The higher of the two always applies.
	 *
	 * Leave at 1 for Standard nodes with no special level gate.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements", meta = (ClampMin = 1))
	int32 MinLevel = 1;


	// ─────────────────────────────────────────────────────────────────────
	// COMBAT PROPERTIES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * The elemental type of damage or effect this skill produces.
	 * EVElementType::None means physical (non-elemental).
	 * Elemental skills interact with VBreakSystem's shield layer matching.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	EVElementType SkillElement = EVElementType::None;

	/**
	 * Who this skill can target. Used by VInCombatSkillMenuWidget to build the
	 * "Target:" line in the pre-confirm skill preview panel, and by Phase 49
	 * (VDamageCalculator) for AoE hit routing.
	 *
	 * Phase 33 Patch — Pre-Confirm Skill Preview
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	EVTargetScope TargetScope = EVTargetScope::SingleEnemy;

	/**
	 * Which action slot this skill consumes when used in combat.
	 * Primary = offensive skills/spells, Quick = repositions / minor activations,
	 * Passive = always-on, never selectable.
	 *
	 * VSkillStateTracker reads this to check whether the correct slot is still
	 * available before listing the skill as selectable this turn.
	 *
	 * Phase 35 addition.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	EVSkillActionSlot ActionSlotType = EVSkillActionSlot::Primary;

	/**
	 * Number of turns this skill is on cooldown after being used.
	 * 0 = no cooldown (can be used every turn if MP allows).
	 * VSkillStateTracker decrements this at the start of each turn.
	 * Clamped to SkillMaxCooldownTurns (5) by VSkillStateTracker at runtime.
	 *
	 * Forbidden Techniques always have CooldownTurns = 0 because the MP drain
	 * already acts as a natural once-per-battle gate via ForbiddenTechniqueUsedThisBattle.
	 *
	 * Phase 35 addition.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat",
	          meta = (ClampMin = 0, ClampMax = 5))
	int32 CooldownTurns = 0;


	// ─────────────────────────────────────────────────────────────────────
	// PHASE 49 PREVIEW FIELDS
	// These fields are editorial flags / values set by designers in the DataAsset.
	// They give the pre-confirm skill preview panel (Phase 33 Patch) enough data
	// to show meaningful outcome estimates before Phase 49 (VDamageCalculator)
	// is implemented. Phase 49 will replace the simplified math with full formulas
	// but will continue reading these fields for classification.
	// ─────────────────────────────────────────────────────────────────────

	/** True if this skill deals damage to one or more enemies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)")
	bool bIsDamageSkill = false;

	/**
	 * True if this damage skill uses the MAG stat (magic/elemental attacks).
	 * False = physical attack, uses ATK vs DEF.
	 * Only meaningful when bIsDamageSkill = true.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)",
	          meta = (EditCondition = "bIsDamageSkill"))
	bool bIsMagicSkill = false;

	/**
	 * Damage output multiplier relative to the attacker's ATK or MAG stat.
	 * E.g. 1.4 = deal 140% of attacker stat (before defense).
	 * Used by the preview calculation; Phase 49 will consume this formally.
	 * Only meaningful when bIsDamageSkill or bIsHealingSkill = true.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)",
	          meta = (ClampMin = 0.1f, ClampMax = 10.0f))
	float PowerMultiplier = 1.0f;

	/** True if this skill restores HP to one or more party members. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)")
	bool bIsHealingSkill = false;

	/** True if this healing skill also revives downed party members. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)",
	          meta = (EditCondition = "bIsHealingSkill"))
	bool bIsReviveSkill = false;

	/** True if this skill applies a stat buff (ATK/DEF/SPD/MAG/RES up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)")
	bool bIsBuffSkill = false;

	/**
	 * Human-readable description of the stat change for buff skills.
	 * Shown verbatim in the preview panel (e.g. "ATK +30% for 3 turns").
	 * Designer fills this in the DataAsset; no runtime computation.
	 * Only meaningful when bIsBuffSkill = true.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)",
	          meta = (EditCondition = "bIsBuffSkill"))
	FText BuffStatChangeDescription;

	/** True if this skill moves the caster between battlefield rows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)")
	bool bIsRepositionSkill = false;

	/**
	 * The row the caster will move to when this reposition skill is used.
	 * Only meaningful when bIsRepositionSkill = true.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)",
	          meta = (EditCondition = "bIsRepositionSkill"))
	EVBattleRow RepositionTargetRow = EVBattleRow::Vanguard;

	/**
	 * Status effect this skill applies to its target (EVStatusEffect::None = none).
	 * Shown in the preview panel as a small icon + name + duration.
	 * Only meaningful when bIsDamageSkill = true (debuffs on attacks).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)")
	EVStatusEffect AppliedStatusEffect = EVStatusEffect::None;

	/**
	 * Duration in turns of the applied status effect.
	 * 0 = effect has no fixed duration (permanent until cured or battle ends).
	 * Only meaningful when AppliedStatusEffect != None.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview (Phase 49)",
	          meta = (ClampMin = 0))
	int32 StatusEffectDuration = 0;


	// ─────────────────────────────────────────────────────────────────────
	// SUMMON — Spiritcaller summon skill data
	// Set bIsSummonSkill = true on any Spiritcaller skill that spawns a spirit
	// beast. VSkillEffectExecutor reads these fields when building the effect list.
	// All other classes leave bIsSummonSkill = false (default) so this path is a
	// complete no-op for non-Spiritcaller skills.
	//
	// GDD reference: § 7 — Spiritcaller class
	// Phase 112 — closes the Phase 51 TODO in VSkillEffectExecutor.cpp
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * True if this skill spawns a spirit beast into battle.
	 * Only set this on Spiritcaller class skill nodes.
	 * VSkillEffectExecutor will create a UVSkillEffectSummon effect object
	 * using SpiritBeastClass and MaxSpiritBeasts when this is true.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Summon")
	bool bIsSummonSkill = false;

	/**
	 * The AVBaseCharacter subclass to spawn as the spirit beast.
	 * Create a Blueprint subclass (e.g. BP_SpiritBeast_Ember) for each spirit form.
	 * Only meaningful when bIsSummonSkill = true.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Summon",
	          meta = (EditCondition = "bIsSummonSkill"))
	TSubclassOf<AVBaseCharacter> SpiritBeastClass;

	/**
	 * Maximum number of this spirit type the Spiritcaller can have active
	 * at once. Spirit Confluence (Signature skill) bypasses this cap via
	 * bConfluenceActive so all 6 forms can be summoned simultaneously.
	 * Default 1 — most summon skills replace the previous spirit on cast.
	 *
	 * Only meaningful when bIsSummonSkill = true.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Summon",
	          meta = (EditCondition = "bIsSummonSkill", ClampMin = 1, ClampMax = 6))
	int32 MaxSpiritBeasts = 1;


	// ─────────────────────────────────────────────────────────────────────
	// PATCH J — SKILL COMBAT DISPLAY DATA
	// Visual fields used by VSkillSlotWidget (Phase 35) and VInCombatSkillMenuWidget.
	// All textures and particles are assigned in the DataAsset editor.
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Small icon shown in the combat skill slot (VSkillSlotWidget) and the
	 * pre-confirm skill hover panel. Recommended size: 64×64 px.
	 * Leave null to show a fallback grey icon in Blueprint.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
	TObjectPtr<UTexture2D> SkillIcon;

	/**
	 * Tint color for SkillIcon — typically matches the skill's element color
	 * (e.g. blue for Ice, orange for Fire) or the class theme color.
	 * Blueprint multiplies the icon texture by this color.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
	FLinearColor SkillIconColor = FLinearColor::White;

	/**
	 * Optional small illustration shown in the hover tooltip / pre-confirm panel.
	 * Use a 128×128 or 256×128 art piece showing the skill visually.
	 * Null = no illustration, show description text only.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
	TObjectPtr<UTexture2D> TooltipIllustration;

	/**
	 * Particle system spawned at the skill's target location when the skill activates.
	 * Used for skill VFX (fire burst, ice spray, etc.).
	 * Blueprint spawns this via UGameplayStatics::SpawnEmitterAtLocation.
	 * Null = skill has no particle activation effect.
	 *
	 * NOTE: Use UParticleSystem (Cascade) here for now. Phase 49 TODO: migrate to
	 * UNiagaraSystem if the VFX artist works in Niagara instead.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
	TObjectPtr<UParticleSystem> ActivationParticleSystem;

	/**
	 * Background texture for the skill node card in the skill tree UI.
	 * Each tier has its own visual treatment (Tier 1 = plain, Tier 5 = ornate).
	 * Recommended: set a different asset per tier in the editor.
	 * Null = Blueprint falls back to a solid color rectangle using the node tier.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)")
	TObjectPtr<UTexture2D> NodeTierBackgroundTexture;

	/**
	 * Glow texture overlaid on Signature skill slots (VSkillSlotWidget amber glow).
	 * Only meaningful when NodeType == EVSkillNodeType::Signature.
	 * This texture is the glow ring/aura asset (not the icon itself).
	 * Null = Blueprint uses a procedural amber pulse instead.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)",
	          meta = (EditCondition = "NodeType == EVSkillNodeType::Signature"))
	TObjectPtr<UTexture2D> SignatureGlowTexture;

	/**
	 * Glow texture overlaid on Forbidden Technique slots (VSkillSlotWidget red glow).
	 * Only meaningful when NodeType == EVSkillNodeType::Forbidden.
	 * Null = Blueprint uses a procedural crimson pulse instead.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display (Patch J)",
	          meta = (EditCondition = "NodeType == EVSkillNodeType::Forbidden"))
	TObjectPtr<UTexture2D> ForbiddenGlowTexture;


	// ─────────────────────────────────────────────────────────────────────
	// RUNTIME QUERIES (const — no side effects, safe to call anywhere)
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Returns true if this is a Forbidden Technique — meaning it consumes ALL
	 * remaining MP on use regardless of what MPCost says.
	 * The combat action system checks this before spending MP.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Node")
	bool IsAllMPSkill() const
	{
		return NodeType == EVSkillNodeType::Forbidden;
	}

	/**
	 * Returns the minimum character level needed to unlock this node,
	 * taking into account the type-based minimum as well as the designer-set MinLevel.
	 * The higher of the two values is always returned.
	 *
	 * Rules enforced here:
	 *   Signature: always at least SignatureSkillMinLevel (16)
	 *   Forbidden: always at least ForbiddenTechniqueMinLevel (25)
	 *   Standard / Mastery: returns whatever MinLevel the designer set
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Node")
	int32 GetEffectiveMinLevel() const
	{
		int32 TypeMinLevel = MinLevel;

		switch (NodeType)
		{
		case EVSkillNodeType::Signature:
			TypeMinLevel = FMath::Max(MinLevel, ValdruunConstants::SignatureSkillMinLevel);
			break;
		case EVSkillNodeType::Forbidden:
			TypeMinLevel = FMath::Max(MinLevel, ValdruunConstants::ForbiddenTechniqueMinLevel);
			break;
		default:
			break;
		}

		return TypeMinLevel;
	}

	/**
	 * Returns true if a character at the given level meets the level gate
	 * for this node (accounting for type-based minimums).
	 *
	 * @param CharacterLevel  The character's current level.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Node")
	bool MeetsLevelRequirement(int32 CharacterLevel) const
	{
		return CharacterLevel >= GetEffectiveMinLevel();
	}

	/**
	 * Returns true if the expected SP cost for this node type matches
	 * the value set in the DataAsset. Used in editor validation / QA.
	 *
	 * VSkillTree::CanUnlockNode() uses the actual SPCost value from the asset —
	 * this is just a sanity-check helper for designers.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Node")
	bool HasCorrectSPCostForType() const
	{
		switch (NodeType)
		{
		case EVSkillNodeType::Signature:
			return SPCost == ValdruunConstants::SignatureSkillSPCost;
		case EVSkillNodeType::Forbidden:
			return SPCost == ValdruunConstants::ForbiddenTechniqueSPCost;
		default:
			return SPCost >= 1;   // Standard and Mastery just need a positive cost
		}
	}
};
