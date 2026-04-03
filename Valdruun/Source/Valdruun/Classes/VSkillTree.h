#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "VTypes.h"
#include "VSkillTree.generated.h"

// Forward-declare to avoid circular includes.
// VSkillTree references UVClassBase for its node list.
// UVClassBase references UVSkillNode for its node array.
class UVClassBase;
class UVSkillNode;

/**
 * UVSkillTree
 *
 * A per-character object that tracks which class skill nodes a character has unlocked.
 *
 * WHAT THIS IS
 * ─────────────
 * UVClassBase (DataAsset) defines WHAT NODES EXIST for a class — it is static, shared
 * data set up in the editor by designers.
 *
 * UVSkillTree is the PER-CHARACTER runtime companion to UVClassBase. Each character
 * has one UVSkillTree instance that:
 *   • Holds a reference to their class's UVClassBase DataAsset (to read available nodes)
 *   • Tracks which of those nodes have been unlocked (TSet<FName> of NodeIDs)
 *   • Validates that unlock requests meet prerequisites, level gate, and SP cost
 *   • Deducts SP when a node is unlocked
 *
 * HOW TO USE
 * ───────────
 * 1. Create an instance for the character at class selection:
 *      Tree = NewObject<UVSkillTree>(Outer);
 *      Tree->Initialize(ChosenClassData);
 *
 * 2. When the player unlocks a node in VSkillTreeWidget:
 *      if (Tree->CanUnlockNode(NodeID, CharacterLevel, AvailableSP))
 *          Tree->TryUnlockNode(NodeID, CharacterLevel, CharStats.SkillPointsAvailable);
 *
 * 3. When resolving stat growth on level-up, VProtagonist calls:
 *      ClassData->ApplyStatGrowth(BaseStats);
 *    (VSkillTree doesn't handle stat growth — that's VClassBase's job.)
 *
 * GDD reference:       § 5.3 — Skill Points
 * ARCHITECTURE.md ref: § 4 — VSkillTree spec
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSkillTree : public UObject
{
	GENERATED_BODY()

public:

	// ─────────────────────────────────────────────────────────────────────
	// SETUP
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Initialize this skill tree for a specific class.
	 * Call this once when the character selects (or loads) their class.
	 * Clears any previous unlock state.
	 *
	 * @param InClassData  The UVClassBase DataAsset for the character's chosen class.
	 *                     Must not be null.
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Tree")
	void Initialize(UVClassBase* InClassData);


	// ─────────────────────────────────────────────────────────────────────
	// UNLOCKING NODES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Check whether a specific node can be unlocked right now.
	 *
	 * A node can be unlocked when ALL of these are true:
	 *   1. The class data is set (Initialize() was called)
	 *   2. The NodeID exists in this class's node list
	 *   3. The node is NOT already unlocked
	 *   4. All prerequisite NodeIDs are already in UnlockedNodeIDs
	 *   5. CharacterLevel >= node's GetEffectiveMinLevel()
	 *      (handles Standard / Signature / Forbidden minimums)
	 *   6. AvailableSP >= node's SPCost
	 *
	 * This is a pure query — it does NOT modify any state.
	 *
	 * @param NodeID          The NodeID of the skill to check.
	 * @param CharacterLevel  The character's current level.
	 * @param AvailableSP     The character's current unspent skill points.
	 * @return                True if the node can be unlocked.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Tree")
	bool CanUnlockNode(FName NodeID, int32 CharacterLevel, int32 AvailableSP) const;

	/**
	 * Attempt to unlock a node. Deducts SP from InOutAvailableSP on success.
	 *
	 * Calls CanUnlockNode() first — if it returns false, this function logs
	 * the reason and returns false without modifying anything.
	 *
	 * On success:
	 *   • The NodeID is added to UnlockedNodeIDs.
	 *   • InOutAvailableSP is reduced by the node's SPCost.
	 *
	 * The caller is responsible for persisting the updated AvailableSP back
	 * to the character's BaseStats.SkillPointsAvailable.
	 *
	 * @param NodeID                The NodeID of the skill to unlock.
	 * @param CharacterLevel        The character's current level.
	 * @param InOutAvailableSP      The character's current SP — modified on success.
	 * @return                      True if the node was unlocked successfully.
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Tree")
	bool TryUnlockNode(FName NodeID, int32 CharacterLevel, int32& InOutAvailableSP);


	// ─────────────────────────────────────────────────────────────────────
	// QUERIES
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Returns true if the given NodeID has been unlocked by this character.
	 *
	 * @param NodeID  The NodeID to check.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Tree")
	bool IsNodeUnlocked(FName NodeID) const;

	/**
	 * Returns all UVSkillNode DataAssets for this class, whether unlocked or not.
	 * VSkillTreeWidget uses this to render the full tree layout.
	 * Returns an empty array if Initialize() was never called.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Tree")
	TArray<UVSkillNode*> GetAllNodes() const;

	/**
	 * Returns only the UVSkillNode DataAssets that are currently unlocked.
	 * Combat action selection uses this to know which skills are available.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Tree")
	TArray<UVSkillNode*> GetUnlockedNodes() const;

	/**
	 * Returns the total SP spent on this tree so far.
	 * Useful for the skill tree UI to display "28 / 28 SP spent" at max.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Tree")
	int32 GetTotalSPSpent() const;

	/**
	 * Returns the UVClassBase DataAsset this tree was initialized with.
	 * VSkillTreeWidget reads this for the class name and description.
	 * Returns nullptr if Initialize() was never called.
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Tree")
	UVClassBase* GetClassData() const;

	/**
	 * Returns all NodeIDs that are currently unlocked.
	 * VSaveManager serializes this set into the save file and restores it
	 * on load via RestoreUnlockedNodes().
	 */
	UFUNCTION(BlueprintPure, Category = "Skill Tree")
	TArray<FName> GetUnlockedNodeIDs() const;


	// ─────────────────────────────────────────────────────────────────────
	// SAVE / LOAD SUPPORT
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Restore a previously saved unlock state.
	 * Called by VSaveManager when loading a save file.
	 *
	 * Does NOT re-validate prerequisites or level gates — the assumption is
	 * that saved data was valid at save time. If it wasn't, individual nodes
	 * may appear unlocked out of order (which is benign).
	 *
	 * @param SavedNodeIDs  The set of node IDs to mark as unlocked.
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Tree")
	void RestoreUnlockedNodes(const TArray<FName>& SavedNodeIDs);


private:

	/**
	 * The class definition this tree is bound to.
	 * Set by Initialize(). All node queries go through this DataAsset.
	 */
	UPROPERTY()
	TObjectPtr<UVClassBase> ClassData;

	/**
	 * The set of NodeIDs the character has unlocked so far.
	 * Using TSet for O(1) lookup in prerequisite checks.
	 */
	UPROPERTY()
	TSet<FName> UnlockedNodeIDs;

	/**
	 * Look up a node in the class definition by NodeID.
	 * Returns nullptr if ClassData is not set or the NodeID doesn't exist.
	 * Internal helper used by CanUnlockNode and TryUnlockNode.
	 *
	 * @param NodeID  The NodeID to find.
	 */
	UVSkillNode* FindNode(FName NodeID) const;
};
