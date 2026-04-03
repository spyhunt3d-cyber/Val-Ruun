#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VDialogueNode.h"
#include "VDialogueData.generated.h"

/**
 * UVDialogueData
 *
 * A DataAsset that defines a complete dialogue conversation as a tree of nodes.
 * Create one asset per conversation scene in the UE5 editor.
 *
 * STRUCTURE
 * ──────────
 * The conversation starts at the node whose NodeID matches RootNodeID.
 * From there, VDialogueManager walks the tree by following NextNodeID (linear)
 * or choice NextNodeID (branching) until it reaches a terminal node.
 *
 * HOW TO BUILD A DIALOGUE ASSET
 * ──────────────────────────────
 * 1. Create a new UVDialogueData asset in Content/Dialogue/<QuestName>/
 * 2. Set DialogueID (e.g. "Bram_Quest1_Intro") — must be unique.
 * 3. Set RootNodeID to the first node's NodeID.
 * 4. Add FVDialogueNode entries to the Nodes array.
 * 5. Each node's NodeID must be unique within this asset.
 * 6. Validate: every NextNodeID and choice NextNodeID must resolve to
 *    a node in Nodes, or be NAME_None (terminal).
 *
 * VALIDATION
 * ──────────
 * VDialogueManager calls ValidateNodes() at dialogue start in Debug builds
 * to catch dangling NodeIDs. This check is stripped from shipping builds.
 *
 * GDD reference: § 11.3 — Dialogue Data Assets
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVDialogueData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this dialogue.
     * Used by VDialogueManager to identify the running conversation
     * and by the DT_Dialogue DataTable to look up metadata.
     * Convention: "ActorName_QuestID_SceneNumber" e.g. "Bram_Q1_Intro"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName DialogueID = NAME_None;

    /**
     * The NodeID of the first node to display when this dialogue starts.
     * Must match a NodeID in the Nodes array exactly.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName RootNodeID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // NODES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All dialogue nodes that make up this conversation.
     * Order within the array does not matter — nodes are accessed by NodeID.
     * The full tree is walked at runtime by VDialogueManager, starting at RootNodeID.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    TArray<FVDialogueNode> Nodes;


    // ─────────────────────────────────────────────────────────────────────
    // LOOKUP HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Find and return a const pointer to the node with the given NodeID.
     * Returns nullptr if no node matches. VDialogueManager uses this to walk the tree.
     *
     * @param NodeID  The ID to search for.
     * @return        Pointer to the matching node, or nullptr if not found.
     */
    // Find node by ID (C++ only — struct pointer cannot be BlueprintPure).
    const FVDialogueNode* FindNode(FName NodeID) const;

    /**
     * Returns true if a node with the given ID exists in this dialogue.
     * Used by ValidateNodes() to check for dangling NextNodeID references.
     *
     * @param NodeID  The ID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    bool HasNode(FName NodeID) const;

    /**
     * Validates all node references in Debug builds.
     * Logs a warning for every NextNodeID or choice NextNodeID that does not
     * resolve to a node in the Nodes array (unless it is NAME_None).
     * Returns true if the data is clean, false if any references are broken.
     *
     * This function is called by VDialogueManager::StartDialogue() in Debug/Development
     * builds only. It is compiled out in Shipping builds.
     */
    bool ValidateNodes() const;
};
