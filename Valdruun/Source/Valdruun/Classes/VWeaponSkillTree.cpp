#include "VWeaponSkillTree.h"
#include "VSkillNode.h"
#include "VGameConstants.h"


// =============================================================================
// SETUP
// =============================================================================

void UVWeaponSkillTree::Initialize(EVWeaponType InWeaponType,
                                   const TArray<UVSkillNode*>& InNodes,
                                   FName InMasteryNodeID)
{
	// Validate inputs before accepting them.
	if (InNodes.Num() == 0)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVWeaponSkillTree::Initialize  -  InNodes is empty. "
			     "A weapon tree must have exactly 5 nodes. WeaponType: %d"),
			static_cast<int32>(InWeaponType));
		return;
	}

	if (InMasteryNodeID.IsNone())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVWeaponSkillTree::Initialize  -  InMasteryNodeID is None. "
			     "IsMasteryUnlocked() will always return false. "
			     "Set MasteryNodeID to the Tier 5 capstone's NodeID."));
	}

	WeaponType     = InWeaponType;
	MasteryNodeID  = InMasteryNodeID;

	// Populate the internal Nodes array from the incoming raw pointers.
	// We store TObjectPtr so UObject GC tracking keeps these alive.
	Nodes.Empty();
	Nodes.Reserve(InNodes.Num());

	for (UVSkillNode* Node : InNodes)
	{
		if (Node)
		{
			Nodes.Add(Node);
		}
		else
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UVWeaponSkillTree::Initialize  -  A null node was passed in InNodes. "
				     "Skipping. Ensure all 5 UVSkillNode DataAssets are assigned."));
		}
	}

	// Clear any previous unlock state (e.g. re-initializing after a weapon swap).
	UnlockedNodeIDs.Empty();

	UE_LOG(LogTemp, Log,
		TEXT("UVWeaponSkillTree: Initialized for WeaponType %d with %d node(s). MasteryNodeID: '%s'."),
		static_cast<int32>(WeaponType),
		Nodes.Num(),
		*MasteryNodeID.ToString());
}


// =============================================================================
// UNLOCKING NODES
// =============================================================================

bool UVWeaponSkillTree::CanUnlockNode(FName NodeID, int32 CharacterLevel, int32 AvailableSP) const
{
	// ── 1. Tree must be initialized ───────────────────────────────────────
	if (Nodes.Num() == 0)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVWeaponSkillTree::CanUnlockNode  -  Nodes array is empty. Call Initialize() first."));
		return false;
	}

	// ── 2. The node must exist in this weapon's tree ───────────────────────
	const UVSkillNode* Node = FindNode(NodeID);
	if (!Node)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVWeaponSkillTree::CanUnlockNode  -  NodeID '%s' does not exist in this weapon tree (WeaponType %d)."),
			*NodeID.ToString(), static_cast<int32>(WeaponType));
		return false;
	}

	// ── 3. Node must not already be unlocked ───────────────────────────────
	if (UnlockedNodeIDs.Contains(NodeID))
	{
		// Not an error  -  the UI should grey out already-unlocked nodes.
		UE_LOG(LogTemp, Verbose,
			TEXT("UVWeaponSkillTree::CanUnlockNode  -  '%s' is already unlocked."),
			*NodeID.ToString());
		return false;
	}

	// ── 4. All prerequisite nodes must be unlocked first ───────────────────
	for (const FName& PrereqID : Node->Prerequisites)
	{
		if (!UnlockedNodeIDs.Contains(PrereqID))
		{
			UE_LOG(LogTemp, Verbose,
				TEXT("UVWeaponSkillTree::CanUnlockNode  -  '%s' requires '%s' to be unlocked first."),
				*NodeID.ToString(), *PrereqID.ToString());
			return false;
		}
	}

	// ── 5. Character must meet the level requirement ───────────────────────
	// GetEffectiveMinLevel() enforces type-based minimums (Signature: 16, Forbidden: 25)
	// on top of whatever MinLevel the designer set on the DataAsset.
	const int32 EffectiveMinLevel = Node->GetEffectiveMinLevel();
	if (CharacterLevel < EffectiveMinLevel)
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("UVWeaponSkillTree::CanUnlockNode  -  '%s' requires Level %d (character is Level %d)."),
			*NodeID.ToString(), EffectiveMinLevel, CharacterLevel);
		return false;
	}

	// ── 6. Character must have enough Skill Points ─────────────────────────
	if (AvailableSP < Node->SPCost)
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("UVWeaponSkillTree::CanUnlockNode  -  '%s' costs %d SP (character has %d SP)."),
			*NodeID.ToString(), Node->SPCost, AvailableSP);
		return false;
	}

	return true;
}

bool UVWeaponSkillTree::TryUnlockNode(FName NodeID, int32 CharacterLevel, int32& InOutAvailableSP)
{
	// Run the full prerequisite / level / SP check first.
	// CanUnlockNode already logs the reason for any failure.
	if (!CanUnlockNode(NodeID, CharacterLevel, InOutAvailableSP))
	{
		return false;
	}

	// Retrieve the node to read its SP cost.
	const UVSkillNode* Node = FindNode(NodeID);

	// This should always succeed because CanUnlockNode validated it above,
	// but guard against unexpected DataAsset reloads in the editor.
	if (!Node)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVWeaponSkillTree::TryUnlockNode  -  NodeID '%s' passed CanUnlockNode but FindNode "
			     "returned null. This should not happen  -  check for DataAsset reload issues."),
			*NodeID.ToString());
		return false;
	}

	// Deduct SP. InOutAvailableSP is passed by reference so the caller's
	// BaseStats.SkillPointsAvailable is updated directly.
	InOutAvailableSP -= Node->SPCost;

	// Mark the node as unlocked.
	UnlockedNodeIDs.Add(NodeID);

	UE_LOG(LogTemp, Log,
		TEXT("UVWeaponSkillTree: Unlocked '%s' (cost %d SP, %d SP remaining). "
		     "WeaponType %d now has %d / %d node(s) unlocked."),
		*NodeID.ToString(),
		Node->SPCost,
		InOutAvailableSP,
		static_cast<int32>(WeaponType),
		UnlockedNodeIDs.Num(),
		Nodes.Num());

	return true;
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVWeaponSkillTree::IsNodeUnlocked(FName NodeID) const
{
	return UnlockedNodeIDs.Contains(NodeID);
}

bool UVWeaponSkillTree::IsMasteryUnlocked() const
{
	// MasteryNodeID must be set in Initialize() for this query to work.
	if (MasteryNodeID.IsNone())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVWeaponSkillTree::IsMasteryUnlocked  -  MasteryNodeID is not set. "
			     "Call Initialize() with a valid InMasteryNodeID to enable this query."));
		return false;
	}

	return UnlockedNodeIDs.Contains(MasteryNodeID);
}

TArray<UVSkillNode*> UVWeaponSkillTree::GetAllNodes() const
{
	TArray<UVSkillNode*> Result;
	Result.Reserve(Nodes.Num());

	// Return all 5 nodes regardless of unlock state.
	// VSkillTreeWidget iterates this to render the full weapon tree panel.
	for (const TObjectPtr<UVSkillNode>& Node : Nodes)
	{
		if (Node)
		{
			Result.Add(Node.Get());
		}
	}

	return Result;
}

TArray<UVSkillNode*> UVWeaponSkillTree::GetUnlockedNodes() const
{
	TArray<UVSkillNode*> Result;

	// Filter to only nodes whose ID is in UnlockedNodeIDs.
	// Combat action selection uses this to know which weapon skills are available.
	for (const TObjectPtr<UVSkillNode>& Node : Nodes)
	{
		if (Node && UnlockedNodeIDs.Contains(Node->NodeID))
		{
			Result.Add(Node.Get());
		}
	}

	return Result;
}

int32 UVWeaponSkillTree::GetTotalSPSpent() const
{
	int32 Total = 0;

	// Sum the SPCost of every unlocked node.
	// Full weapon tree costs 13 SP when all 5 nodes are unlocked (GDD § 5.3).
	for (const TObjectPtr<UVSkillNode>& Node : Nodes)
	{
		if (Node && UnlockedNodeIDs.Contains(Node->NodeID))
		{
			Total += Node->SPCost;
		}
	}

	return Total;
}

TArray<FName> UVWeaponSkillTree::GetUnlockedNodeIDs() const
{
	// Convert the TSet to a TArray for serialization.
	// VSaveManager stores this array in the save file per weapon.
	return UnlockedNodeIDs.Array();
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVWeaponSkillTree::RestoreUnlockedNodes(const TArray<FName>& SavedNodeIDs)
{
	if (Nodes.Num() == 0)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVWeaponSkillTree::RestoreUnlockedNodes  -  Nodes array is empty. "
			     "Call Initialize() before restoring save data."));
		return;
	}

	// Clear current state and restore from the save.
	// No prerequisite re-validation  -  trust the save data was valid at save time.
	UnlockedNodeIDs.Empty();

	for (const FName& NodeID : SavedNodeIDs)
	{
		// Verify the node still exists in this weapon's tree before restoring.
		// This guards against a node being removed or renamed in a content update.
		if (FindNode(NodeID))
		{
			UnlockedNodeIDs.Add(NodeID);
		}
		else
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UVWeaponSkillTree::RestoreUnlockedNodes  -  Saved NodeID '%s' no longer exists in "
				     "the weapon tree for WeaponType %d. It may have been removed in a content update. Skipping."),
				*NodeID.ToString(),
				static_cast<int32>(WeaponType));
		}
	}

	UE_LOG(LogTemp, Log,
		TEXT("UVWeaponSkillTree: Restored %d unlocked node(s) for WeaponType %d."),
		UnlockedNodeIDs.Num(),
		static_cast<int32>(WeaponType));
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

UVSkillNode* UVWeaponSkillTree::FindNode(FName NodeID) const
{
	// Linear search through 5 nodes  -  small enough that a TMap would be overkill.
	// Unlike VSkillTree, we search our own Nodes array directly (no parent DataAsset).
	for (const TObjectPtr<UVSkillNode>& Node : Nodes)
	{
		if (Node && Node->NodeID == NodeID)
		{
			return Node.Get();
		}
	}

	// Not found  -  callers should handle nullptr gracefully.
	return nullptr;
}
