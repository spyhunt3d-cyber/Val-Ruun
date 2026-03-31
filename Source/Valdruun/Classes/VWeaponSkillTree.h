#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "VTypes.h"
#include "VWeaponSkillTree.generated.h"

class UVSkillNode;

/**
 * UVWeaponSkillTree
 *
 * A per-character object that tracks which nodes the character has unlocked
 * in the skill tree for one specific weapon type.
 *
 * WEAPON TREES vs CLASS TREES
 * ────────────────────────────
 * Class trees (UVSkillTree) are backed by a UVClassBase DataAsset that a
 * designer pre-populates in the editor.
 *
 * Weapon trees are simpler — each weapon's 5 nodes are referenced directly
 * in this object. The nodes are UVSkillNode DataAssets assigned by the
 * weapon definition system (Phase 6, VWeaponData). For Phase 4, the Nodes
 * array is populated via SetNodes() when a weapon is equipped.
 *
 * WEAPON TREE STRUCTURE (GDD § 5.3)
 * ────────────────────────────────────
 * Each of the 13 weapons has exactly 5 skill nodes:
 *   Tier 1–4: Standard progression nodes (SPCost 1–3 each)
 *   Tier 5:   One Mastery capstone node (EVSkillNodeType::Mastery)
 *             This node unlocks a permanent passive tied to that weapon.
 *
 * Total cost across all 5 nodes: 13 SP (GDD § 5.3).
 *
 * NODE NAMING CONVENTION
 * ───────────────────────
 * Use: "WeaponType_T{Tier}_{ShortName}"
 *   e.g. "Longsword_T1_SweepingBlade", "Longsword_T5_BlademastersOath"
 *
 * The Tier 5 Mastery node should always have NodeType == EVSkillNodeType::Mastery.
 * Set MasteryNodeID on this object to enable the IsMasteryUnlocked() query.
 *
 * PERSISTENCE
 * ────────────
 * Characters can have a VWeaponSkillTree per weapon type (one for Longsword,
 * one for Greatsword, etc.). VSaveManager stores the UnlockedNodeIDs for each
 * equipped weapon tree as part of the character's save data.
 *
 * Phase 6 TODO: VItemData / VWeaponData will populate the Nodes array by
 * calling SetNodes() when a weapon is first equipped.
 *
 * GDD reference:       § 5.3 — Skill Points ("Full weapon tree cost: 13 points")
 * ARCHITECTURE.md ref: § 4 — VWeaponSkillTree
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVWeaponSkillTree : public UObject
{
	GENERATED_BODY()

public:

	// ─────────────────────────────────────────────────────────────────────
	// IDENTITY
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Which weapon type this tree belongs to.
	 * Set when the object is created (usually when the weapon is first equipped).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Weapon Skill Tree")
	EVWeaponType WeaponType = EVWeaponType::Longsword;

	/**
	 * Display name for this weapon's tree (e.g. "Longsword Mastery").
	 * Shown in VSkillTreeWidget when the player views weapon trees.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Weapon Skill Tree")
	FText WeaponDisplayName;

	/**
	 * The NodeID of the Tier 5 Mastery capstone node for this weapon.
	 * Used by IsMasteryUnlocked() as a convenience query.
	 * Set this when calling SetNodes() so the capstone is identifiable.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Weapon Skill Tree")
	FName MasteryNodeID;


	// ─────────────────────────────────────────────────────────────────────
	// SETUP
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Initialize this weapon tree with its 5 skill nodes and weapon type.
	 * Call this when the character first equips this weapon type.
	 *
	 * Phase 6 TODO: VWeaponData will call this via VInventoryComponent
	 * when a weapon is equipped for the first time.
	 *
	 * @param InWeaponType   Which weapon this tree is for.
	 * @param InNodes        The 5 UVSkillNode DataAssets for this weapon.
	 *                       Must be in tier order (Tier 1 first, Mastery last).
	 * @param InMasteryNodeID  NodeID of the Tier 5 capstone for IsMasteryUnlocked().
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon Skill Tree")
	void Initialize(EVWeaponType InWeaponType,
	                const TArray<UVSkillNode*>& InNodes,
	                FName InMasteryNodeID);


	// ─────────────────────────────────────────────────────────────────────
	// UNLOCKING NODES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Check whether the given node can be unlocked.
	 *
	 * Conditions (all must be true):
	 *   1. The NodeID exists in the Nodes array for this weapon
	 *   2. The node is NOT already unlocked
	 *   3. All prerequisite NodeIDs are already unlocked
	 *   4. CharacterLevel >= node's GetEffectiveMinLevel()
	 *   5. AvailableSP >= node's SPCost
	 *
	 * Pure query — does not modify any state.
	 *
	 * @param NodeID          The NodeID to check.
	 * @param CharacterLevel  The character's current level.
	 * @param AvailableSP     The character's unspent skill points.
	 * @return                True if the node can be unlocked.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapon Skill Tree")
	bool CanUnlockNode(FName NodeID, int32 CharacterLevel, int32 AvailableSP) const;

	/**
	 * Attempt to unlock a node. Deducts SP from InOutAvailableSP on success.
	 * Calls CanUnlockNode() first — no-op if any condition fails.
	 *
	 * @param NodeID             The NodeID to unlock.
	 * @param CharacterLevel     The character's current level.
	 * @param InOutAvailableSP   Modified in place on success.
	 * @return                   True if unlocked successfully.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon Skill Tree")
	bool TryUnlockNode(FName NodeID, int32 CharacterLevel, int32& InOutAvailableSP);


	// ─────────────────────────────────────────────────────────────────────
	// QUERIES
	// ─────────────────────────────────────────────────────────────────────

	/** Returns true if the given NodeID has been unlocked. */
	UFUNCTION(BlueprintPure, Category = "Weapon Skill Tree")
	bool IsNodeUnlocked(FName NodeID) const;

	/**
	 * Returns true if the Mastery capstone node has been unlocked.
	 * Requires MasteryNodeID to be set correctly in Initialize().
	 * The weapon mastery passive is activated when this returns true.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapon Skill Tree")
	bool IsMasteryUnlocked() const;

	/**
	 * Returns all 5 nodes for this weapon tree, locked or unlocked.
	 * VSkillTreeWidget uses this to render the weapon tree panel.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapon Skill Tree")
	TArray<UVSkillNode*> GetAllNodes() const;

	/**
	 * Returns only the nodes the character has already unlocked.
	 * Combat action selection uses this to find available weapon skills.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapon Skill Tree")
	TArray<UVSkillNode*> GetUnlockedNodes() const;

	/**
	 * Returns the total SP spent on this weapon tree so far.
	 * Full weapon tree costs 13 SP (GDD § 5.3).
	 */
	UFUNCTION(BlueprintPure, Category = "Weapon Skill Tree")
	int32 GetTotalSPSpent() const;

	/**
	 * Returns all currently unlocked NodeIDs as a TArray for serialization.
	 * VSaveManager stores this into the save file.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapon Skill Tree")
	TArray<FName> GetUnlockedNodeIDs() const;


	// ─────────────────────────────────────────────────────────────────────
	// SAVE / LOAD SUPPORT
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Restore a previously saved unlock state.
	 * Called by VSaveManager when loading a save file.
	 * Skips any NodeIDs that no longer exist in the Nodes array.
	 *
	 * @param SavedNodeIDs  Previously saved unlock set.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon Skill Tree")
	void RestoreUnlockedNodes(const TArray<FName>& SavedNodeIDs);


private:

	/**
	 * The 5 skill nodes for this weapon, in tier order.
	 * Populated by Initialize() / SetNodes().
	 * Not EditAnywhere — nodes are assigned programmatically by the weapon system.
	 */
	UPROPERTY()
	TArray<TObjectPtr<UVSkillNode>> Nodes;

	/**
	 * Set of NodeIDs the character has unlocked for this weapon.
	 * TSet for O(1) prerequisite checking.
	 */
	UPROPERTY()
	TSet<FName> UnlockedNodeIDs;

	/**
	 * Find a node by NodeID. Returns nullptr if not found.
	 * Used internally by CanUnlockNode and TryUnlockNode.
	 *
	 * @param NodeID  The NodeID to look up.
	 */
	UVSkillNode* FindNode(FName NodeID) const;
};
