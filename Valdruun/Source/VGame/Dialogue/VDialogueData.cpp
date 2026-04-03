#include "VDialogueData.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogDialogueData, Log, All);


const FVDialogueNode* UVDialogueData::FindNode(FName NodeID) const
{
    // Linear search through the Nodes array.
    // Dialogues are short enough that a TMap lookup would be premature optimization.
    // If a dialogue ever exceeds ~100 nodes, convert Nodes to a TMap in the data asset.
    for (const FVDialogueNode& Node : Nodes)
    {
        if (Node.NodeID == NodeID)
        {
            return &Node;
        }
    }
    return nullptr;
}

bool UVDialogueData::HasNode(FName NodeID) const
{
    // Returns true if any node in the array uses this ID.
    return FindNode(NodeID) != nullptr;
}

bool UVDialogueData::ValidateNodes() const
{
    // This function is called in Debug/Development builds only.
    // It checks every NextNodeID and choice NextNodeID for broken references.
    bool bIsValid = true;

    if (RootNodeID == NAME_None)
    {
        UE_LOG(LogDialogueData, Error,
            TEXT("VDialogueData '%s': RootNodeID is NAME_None. Dialogue cannot start."),
            *DialogueID.ToString());
        bIsValid = false;
    }
    else if (!HasNode(RootNodeID))
    {
        UE_LOG(LogDialogueData, Error,
            TEXT("VDialogueData '%s': RootNodeID '%s' does not match any node in Nodes array."),
            *DialogueID.ToString(), *RootNodeID.ToString());
        bIsValid = false;
    }

    for (const FVDialogueNode& Node : Nodes)
    {
        // Check the linear NextNodeID (if this is a linear node).
        if (Node.Choices.Num() == 0 && Node.NextNodeID != NAME_None)
        {
            if (!HasNode(Node.NextNodeID))
            {
                UE_LOG(LogDialogueData, Error,
                    TEXT("VDialogueData '%s': Node '%s' has NextNodeID '%s' that does not exist."),
                    *DialogueID.ToString(), *Node.NodeID.ToString(), *Node.NextNodeID.ToString());
                bIsValid = false;
            }
        }

        // Check each choice's NextNodeID.
        for (const FVDialogueChoice& Choice : Node.Choices)
        {
            if (Choice.NextNodeID != NAME_None && !HasNode(Choice.NextNodeID))
            {
                UE_LOG(LogDialogueData, Error,
                    TEXT("VDialogueData '%s': Node '%s' choice '%s' has NextNodeID '%s' that does not exist."),
                    *DialogueID.ToString(),
                    *Node.NodeID.ToString(),
                    *Choice.ChoiceText.ToString(),
                    *Choice.NextNodeID.ToString());
                bIsValid = false;
            }
        }
    }

    if (bIsValid)
    {
        UE_LOG(LogDialogueData, Log,
            TEXT("VDialogueData '%s': Validation passed (%d nodes)."),
            *DialogueID.ToString(), Nodes.Num());
    }

    return bIsValid;
}
