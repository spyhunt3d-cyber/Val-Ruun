#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VSkillTreeWidget.generated.h"

// Forward declarations — full headers in the .cpp.
class UVSkillTree;
class UVSkillNode;
class UVClassBase;


/**
 * UVSkillTreeWidget
 *
 * The skill tree screen for one character. Inherits UUserWidget so Blueprint
 * handles the visual layout, node positioning, and connection lines.
 *
 * WHAT THIS WIDGET DISPLAYS (GDD § 5.3)
 * ───────────────────────────────────────
 * • All skill nodes for the character's current class (from UVSkillTree)
 * • Unlocked nodes highlighted; locked nodes dimmed
 * • Node tiers visually separated (Tier 1–5)
 * • SP cost and prerequisite tree shown per node
 * • Total SP spent / SP available display
 * • Node type indicators: Standard / Signature / Forbidden / Mastery
 *   (Signature unlocks at Lv16, Forbidden at Lv25 — from VGameConstants.h)
 *
 * DESIGN PATTERN
 * ──────────────
 * C++ owns:
 *   • SetSkillTree() — links to the character's runtime UVSkillTree.
 *   • TryUnlockNode() — validates and calls UVSkillTree::TryUnlockNode().
 *   • RefreshTree() — syncs cached data and fires Blueprint hooks.
 *
 * Blueprint owns:
 *   • PopulateNodeWidgets() — creates per-node entry widgets.
 *   • OnNodeUnlocked() — visual feedback when a node is purchased.
 *   • Calls TryUnlockNode() when the player confirms a purchase.
 *
 * USAGE
 * ─────
 * 1. Call SetSkillTree(Character->SkillTree, Character->BaseStats.Level,
 *                       Character->BaseStats.SkillPointsAvailable).
 * 2. Call RefreshTree() to fire PopulateNodeWidgets().
 * 3. When player clicks Unlock, Blueprint calls TryUnlockNode(NodeID).
 * 4. On success, Blueprint calls RefreshTree() to update the display.
 *
 * GDD reference:       §§ 5.3, 5.5 — Skill Trees, Weapon Trees
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 */
UCLASS()
class VALDRUUN_API UVSkillTreeWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Link this widget to a character's skill tree.
     * Must be called before RefreshTree() or TryUnlockNode().
     *
     * @param InSkillTree     The character's runtime UVSkillTree instance.
     * @param CharacterLevel  The character's current level (gates Signature/Forbidden nodes).
     * @param AvailableSP     The character's current unspent skill points.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Tree")
    void SetSkillTree(UVSkillTree* InSkillTree, int32 CharacterLevel, int32 AvailableSP);

    /**
     * Sync cached values and fire PopulateNodeWidgets() Blueprint hook.
     * Call this:
     *   • When the skill tree screen opens.
     *   • After TryUnlockNode() succeeds.
     *   • When the character levels up (new nodes may become available).
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Tree")
    void RefreshTree();


    // ─────────────────────────────────────────────────────────────────────
    // NODE INTERACTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Attempt to unlock a skill node.
     * Called by Blueprint when the player confirms a node purchase.
     *
     * Validates via UVSkillTree::CanUnlockNode() before purchasing:
     *   • Node exists in the character's class
     *   • Not already unlocked
     *   • All prerequisites met
     *   • Character level >= node's minimum level
     *   • AvailableSP >= node's SP cost
     *
     * On success:
     *   • Calls UVSkillTree::TryUnlockNode() which deducts SP from CachedAvailableSP.
     *   • Updates CachedAvailableSP to reflect the spent points.
     *   • Fires OnNodeUnlocked(NodeID) Blueprint event.
     *   • Calls RefreshTree() so the UI reflects the new unlock state.
     *
     * @param NodeID  The NodeID of the skill to purchase.
     * @return        True if the node was unlocked.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Tree")
    bool TryUnlockNode(FName NodeID);

    /**
     * Check if a specific node can be unlocked right now.
     * Blueprint uses this to show/grey out the unlock button for the selected node.
     * Does not modify any state — pure query only.
     *
     * @param NodeID  The NodeID to check.
     * @return        True if the node can be purchased with current level and SP.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Tree")
    bool CanUnlockNode(FName NodeID) const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT DRAW HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build the full node display from scratch.
     * Blueprint calls GetAllNodes() on CachedSkillTree and creates one node
     * widget per UVSkillNode, positioning them by tier (1–5).
     * Unlocked nodes are read via CachedSkillTree->IsNodeUnlocked(NodeID).
     * Called by RefreshTree().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Tree")
    void PopulateNodeWidgets();

    /**
     * Visual feedback when a node purchase succeeds.
     * Blueprint plays an unlock animation and highlights connected nodes
     * that are now newly available.
     *
     * @param UnlockedNodeID  The ID of the node that was just purchased.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Tree")
    void OnNodeUnlocked(FName UnlockedNodeID);

    /**
     * Update the SP display (e.g. "12 SP available").
     * Blueprint reads CachedAvailableSP and CachedTotalSPSpent directly.
     * Called by RefreshTree().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Tree")
    void UpdateSPDisplay();


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (read by Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The character's runtime UVSkillTree.
     * Set by SetSkillTree(). Blueprint calls GetAllNodes() and IsNodeUnlocked()
     * on this reference when populating the tree.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Tree")
    TObjectPtr<UVSkillTree> CachedSkillTree;

    /**
     * The character's current level. Set by SetSkillTree() and not auto-updated.
     * Blueprint reads this to determine whether Signature (Lv16) and Forbidden
     * (Lv25) nodes are visible and unlockable.
     * Call SetSkillTree() again if the character leveled up since last open.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Tree")
    int32 CachedCharacterLevel = 0;

    /**
     * The character's current available skill points.
     * Updated by TryUnlockNode() when SP is deducted.
     * Blueprint reads this to show the SP count and grey out nodes the player
     * cannot currently afford.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Tree")
    int32 CachedAvailableSP = 0;

    /**
     * Total SP spent on this tree so far.
     * Populated by RefreshTree() via UVSkillTree::GetTotalSPSpent().
     * Blueprint reads this for the "X SP spent" display.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Tree")
    int32 CachedTotalSPSpent = 0;


protected:

    /**
     * Called when the widget is constructed. Warns if SetSkillTree() has not been called,
     * so Blueprint wiring issues surface immediately during development.
     */
    virtual void NativeConstruct() override;
};
