#include "VSkillTree.h"
#include "VClassBase.h"
#include "VSkillNode.h"
#include "VGameConstants.h"


// =============================================================================
// SETUP
// =============================================================================

void UVSkillTree::Initialize(UVClassBase* InClassData)
{
	if (!InClassData)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVSkillTree::Initialize  -  InClassData is null. "
			     "Cannot initialize a skill tree without a class definition."));
		return;
	}

	ClassData        = InClassData;
	UnlockedNodeIDs.Empty();   // Clear any previous state (e.g. class change on NG+)

	UE_LOG(LogTemp, Log,
		TEXT("UVSkillTree: Initialized for class '%s'. %d node(s) available."),
		*ClassData->ClassDisplayName.ToString(),
		ClassData->Nodes.Num());
}


// =============================================================================
// UNLOCKING NODES
// =============================================================================

bool UVSkillTree::CanUnlockNode(FName NodeID, int32 CharacterLevel, int32 AvailableSP) const
{
	// ── 1. Class data must be initialized ──────────────────────────────────
	if (!ClassData)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVSkillTree::CanUnlockNode  -  ClassData is null. Call Initialize() first."));
		return false;
	}

	// ── 2. The node must exist in this class ───────────────────────────────
	const UVSkillNode* Node = FindNode(NodeID);
	if (!Node)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("UVSkillTree::CanUnlockNode  -  NodeID '%s' does not exist in class '%s'."),
			*NodeID.ToString(), *ClassData->ClassDisplayName.ToString());
		return false;
	}

	// ── 3. Node must not already be unlocked ───────────────────────────────
	if (UnlockedNodeIDs.Contains(NodeID))
	{
		// This is not an error  -  the UI should grey out already-unlocked nodes.
		// Log as Verbose only.
		UE_LOG(LogTemp, Verbose,
			TEXT("UVSkillTree::CanUnlockNode  -  '%s' is already unlocked."),
			*NodeID.ToString());
		return false;
	}

	// ── 4. All prerequisite nodes must be unlocked first ───────────────────
	for (const FName& PrereqID : Node->Prerequisites)
	{
		if (!UnlockedNodeIDs.Contains(PrereqID))
		{
			UE_LOG(LogTemp, Verbose,
				TEXT("UVSkillTree::CanUnlockNode  -  '%s' requires '%s' to be unlocked first."),
				*NodeID.ToString(), *PrereqID.ToString());
			return false;
		}
	}

	// ── 5. Character must meet the level requirement ────────────────────────
	// GetEffectiveMinLevel() enforces the type-based minimum (Signature: 16, Forbidden: 25)
	// on top of whatever MinLevel the designer set on the DataAsset.
	const int32 EffectiveMinLevel = Node->GetEffectiveMinLevel();
	if (CharacterLevel < EffectiveMinLevel)
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("UVSkillTree::CanUnlockNode  -  '%s' requires Level %d (character is Level %d)."),
			*NodeID.ToString(), EffectiveMinLevel, CharacterLevel);
		return false;
	}

	// ── 6. Character must have enough Skill Points ─────────────────────────
	if (AvailableSP < Node->SPCost)
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("UVSkillTree::CanUnlockNode  -  '%s' costs %d SP (character has %d SP)."),
			*NodeID.ToString(), Node->SPCost, AvailableSP);
		return false;
	}

	return true;
}

bool UVSkillTree::TryUnlockNode(FName NodeID, int32 CharacterLevel, int32& InOutAvailableSP)
{
	// Run the full prerequisite/level/SP check first.
	// If any condition fails, CanUnlockNode already logged the reason.
	if (!CanUnlockNode(NodeID, CharacterLevel, InOutAvailableSP))
	{
		return false;
	}

	// Retrieve the node so we can read its SPCost.
	const UVSkillNode* Node = FindNode(NodeID);

	// This should always succeed since CanUnlockNode validated it exists,
	// but guard against a race condition or DataAsset reload in the editor.
	if (!Node)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVSkillTree::TryUnlockNode  -  NodeID '%s' passed CanUnlockNode but FindNode returned null. "
			     "This should not happen  -  check for DataAsset reload issues."),
			*NodeID.ToString());
		return false;
	}

	// Deduct the SP cost. InOutAvailableSP is passed by reference so the
	// caller's variable (BaseStats.SkillPointsAvailable) is updated directly.
	InOutAvailableSP -= Node->SPCost;

	// Record this node as unlocked.
	UnlockedNodeIDs.Add(NodeID);

	UE_LOG(LogTemp, Log,
		TEXT("UVSkillTree: Unlocked '%s' (cost %d SP, %d SP remaining). "
		     "Class '%s' has %d / %d node(s) unlocked."),
		*NodeID.ToString(),
		Node->SPCost,
		InOutAvailableSP,
		*ClassData->ClassDisplayName.ToString(),
		UnlockedNodeIDs.Num(),
		ClassData->Nodes.Num());

	return true;
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVSkillTree::IsNodeUnlocked(FName NodeID) const
{
	return UnlockedNodeIDs.Contains(NodeID);
}

TArray<UVSkillNode*> UVSkillTree::GetAllNodes() const
{
	TArray<UVSkillNode*> Result;

	if (!ClassData)
	{
		return Result;   // Not initialized yet  -  return empty array.
	}

	// Copy all node pointers from the class definition into the result array.
	// The widget iterates this to render the full tree layout.
	for (const TObjectPtr<UVSkillNode>& Node : ClassData->Nodes)
	{
		if (Node)
		{
			Result.Add(Node.Get());
		}
	}

	return Result;
}

TArray<UVSkillNode*> UVSkillTree::GetUnlockedNodes() const
{
	TArray<UVSkillNode*> Result;

	if (!ClassData)
	{
		return Result;
	}

	// Filter the full node list to only return those whose ID is in UnlockedNodeIDs.
	for (const TObjectPtr<UVSkillNode>& Node : ClassData->Nodes)
	{
		if (Node && UnlockedNodeIDs.Contains(Node->NodeID))
		{
			Result.Add(Node.Get());
		}
	}

	return Result;
}

int32 UVSkillTree::GetTotalSPSpent() const
{
	int32 Total = 0;

	if (!ClassData)
	{
		return 0;
	}

	// Sum the SPCost of every unlocked node.
	for (const TObjectPtr<UVSkillNode>& Node : ClassData->Nodes)
	{
		if (Node && UnlockedNodeIDs.Contains(Node->NodeID))
		{
			Total += Node->SPCost;
		}
	}

	return Total;
}

UVClassBase* UVSkillTree::GetClassData() const
{
	return ClassData.Get();
}

TArray<FName> UVSkillTree::GetUnlockedNodeIDs() const
{
	// Convert the TSet to a TArray for serialization.
	// VSaveManager stores this array in the save file.
	return UnlockedNodeIDs.Array();
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVSkillTree::RestoreUnlockedNodes(const TArray<FName>& SavedNodeIDs)
{
	if (!ClassData)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVSkillTree::RestoreUnlockedNodes  -  ClassData is null. "
			     "Call Initialize() before restoring save data."));
		return;
	}

	// Clear current state and restore from the save.
	// No prerequisite validation  -  trust the save data.
	UnlockedNodeIDs.Empty();

	for (const FName& NodeID : SavedNodeIDs)
	{
		// Verify the node still exists in the class definition before restoring.
		// This guards against a situation where a node was removed in an update.
		if (ClassData->GetNodeByID(NodeID))
		{
			UnlockedNodeIDs.Add(NodeID);
		}
		else
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UVSkillTree::RestoreUnlockedNodes  -  Saved NodeID '%s' no longer exists in "
				     "class '%s'. It may have been removed in a content update. Skipping."),
				*NodeID.ToString(),
				*ClassData->ClassDisplayName.ToString());
		}
	}

	UE_LOG(LogTemp, Log,
		TEXT("UVSkillTree: Restored %d unlocked node(s) for class '%s'."),
		UnlockedNodeIDs.Num(),
		*ClassData->ClassDisplayName.ToString());
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

UVSkillNode* UVSkillTree::FindNode(FName NodeID) const
{
	if (!ClassData)
	{
		return nullptr;
	}

	// Delegate to VClassBase which already has the lookup logic.
	return ClassData->GetNodeByID(NodeID);
}
