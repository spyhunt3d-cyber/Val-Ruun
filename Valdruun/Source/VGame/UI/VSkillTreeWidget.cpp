#include "VSkillTreeWidget.h"
#include "VSkillTree.h"
#include "VGameConstants.h"


// =============================================================================
// UUserWidget OVERRIDES
// =============================================================================

void UVSkillTreeWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (!CachedSkillTree)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSkillTreeWidget::NativeConstruct  -  CachedSkillTree is null. "
                 "Call SetSkillTree() before opening the skill tree screen."));
    }
}


// =============================================================================
// SETUP
// =============================================================================

void UVSkillTreeWidget::SetSkillTree(UVSkillTree* InSkillTree,
                                      int32 CharacterLevel,
                                      int32 AvailableSP)
{
    if (!InSkillTree)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSkillTreeWidget::SetSkillTree  -  InSkillTree is null. "
                 "Widget will not display any skill nodes."));
        return;
    }

    CachedSkillTree       = InSkillTree;
    CachedCharacterLevel  = CharacterLevel;
    CachedAvailableSP     = AvailableSP;

    // Read total SP spent immediately so Blueprint has fresh data on the
    // first call to RefreshTree() after this.
    CachedTotalSPSpent = InSkillTree->GetTotalSPSpent();

    UE_LOG(LogTemp, Log,
        TEXT("UVSkillTreeWidget: Skill tree set  -  Level %d, %d SP available, "
             "%d SP already spent."),
        CachedCharacterLevel, CachedAvailableSP, CachedTotalSPSpent);
}

void UVSkillTreeWidget::RefreshTree()
{
    if (!CachedSkillTree)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSkillTreeWidget::RefreshTree  -  CachedSkillTree is null. "
                 "Call SetSkillTree() first."));
        return;
    }

    // Sync the SP-spent cache so Blueprint's SP display is always current.
    CachedTotalSPSpent = CachedSkillTree->GetTotalSPSpent();

    // Fire Blueprint draw hooks.
    PopulateNodeWidgets();
    UpdateSPDisplay();
}


// =============================================================================
// NODE INTERACTION
// =============================================================================

bool UVSkillTreeWidget::TryUnlockNode(FName NodeID)
{
    if (!CachedSkillTree)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVSkillTreeWidget::TryUnlockNode  -  CachedSkillTree is null."));
        return false;
    }

    if (NodeID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVSkillTreeWidget::TryUnlockNode  -  NodeID is None."));
        return false;
    }

    // Pass CachedAvailableSP by reference  -  TryUnlockNode deducts from it on success.
    // This keeps CachedAvailableSP in sync without needing a separate read.
    const bool bSuccess = CachedSkillTree->TryUnlockNode(
        NodeID, CachedCharacterLevel, CachedAvailableSP);

    if (bSuccess)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVSkillTreeWidget: Node '%s' unlocked. SP remaining: %d."),
            *NodeID.ToString(), CachedAvailableSP);

        // Fire the visual feedback event so Blueprint can animate the unlock.
        OnNodeUnlocked(NodeID);

        // Refresh the full tree so prerequisite states update on all other nodes.
        RefreshTree();
    }

    return bSuccess;
}

bool UVSkillTreeWidget::CanUnlockNode(FName NodeID) const
{
    if (!CachedSkillTree)
    {
        return false;
    }

    // Pure query  -  delegates to UVSkillTree which checks level gate, SP, prereqs.
    return CachedSkillTree->CanUnlockNode(NodeID, CachedCharacterLevel, CachedAvailableSP);
}
