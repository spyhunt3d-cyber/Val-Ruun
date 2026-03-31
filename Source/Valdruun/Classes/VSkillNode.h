#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VGameConstants.h"
#include "VSkillNode.generated.h"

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
class VALDRUUN_API UVSkillNode : public UDataAsset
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
