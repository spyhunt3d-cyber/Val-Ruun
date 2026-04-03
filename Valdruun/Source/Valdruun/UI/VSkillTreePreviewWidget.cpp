#include "VSkillTreePreviewWidget.h"
#include "../Characters/VBaseCharacter.h"
#include "../Classes/VClassBase.h"
#include "../Classes/VSkillNode.h"
#include "../Classes/VSkillTree.h"
#include "../Classes/VWeaponSkillTree.h"
#include "../VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// SETUP
// ─────────────────────────────────────────────────────────────────────────────

void UVSkillTreePreviewWidget::PopulateClassTree(AVBaseCharacter* Character,
                                                   UVClassBase* ClassBase,
                                                   UVSkillTree* ClassTree)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillTreePreviewWidget::PopulateClassTree: Character is null. No-op."));
        return;
    }

    CachedCharLevel   = Character->BaseStats.Level;
    CachedAvailableSP = Character->BaseStats.SkillPointsAvailable;
    CachedClassTree   = ClassTree;

    if (!ClassBase)
    {
        // No class data  -  fire an empty array. Blueprint shows "No class selected".
        OnClassTreeReady(TArray<FVSkillNodePreviewData>(), FText::GetEmpty(),
                         CachedCharLevel, CachedAvailableSP);
        return;
    }

    // Build one preview entry per node in the class tree.
    TArray<FVSkillNodePreviewData> Previews;
    Previews.Reserve(ClassBase->Nodes.Num());

    for (const TObjectPtr<UVSkillNode>& NodePtr : ClassBase->Nodes)
    {
        if (!NodePtr)
        {
            continue;
        }
        Previews.Add(BuildClassNodePreview(NodePtr, ClassTree,
                                            CachedCharLevel, CachedAvailableSP));
    }

    OnClassTreeReady(Previews, ClassBase->ClassDisplayName,
                     CachedCharLevel, CachedAvailableSP);
}

void UVSkillTreePreviewWidget::PopulateWeaponTrees(UVWeaponSkillTree* WeaponTree1,
                                                     UVWeaponSkillTree* WeaponTree2)
{
    // Whether the second weapon slot has been unlocked (requires Lv5+).
    const bool bSlot2Locked = (CachedCharLevel < ValdruunConstants::SecondWeaponSlotLevel);

    // ── Weapon Slot 1 ─────────────────────────────────────────────────────────
    TArray<FVSkillNodePreviewData> Slot1Nodes;
    FText Slot1WeaponName = FText::GetEmpty();

    if (WeaponTree1)
    {
        Slot1WeaponName = WeaponTree1->WeaponDisplayName;
        for (UVSkillNode* Node : WeaponTree1->GetAllNodes())
        {
            if (Node)
            {
                Slot1Nodes.Add(BuildWeaponNodePreview(Node, WeaponTree1,
                                                       CachedCharLevel, CachedAvailableSP));
            }
        }
    }

    // ── Weapon Slot 2 ─────────────────────────────────────────────────────────
    TArray<FVSkillNodePreviewData> Slot2Nodes;
    FText Slot2WeaponName = FText::GetEmpty();

    // Only populate slot 2 if it's unlocked AND a weapon is equipped there.
    if (!bSlot2Locked && WeaponTree2)
    {
        Slot2WeaponName = WeaponTree2->WeaponDisplayName;
        for (UVSkillNode* Node : WeaponTree2->GetAllNodes())
        {
            if (Node)
            {
                Slot2Nodes.Add(BuildWeaponNodePreview(Node, WeaponTree2,
                                                       CachedCharLevel, CachedAvailableSP));
            }
        }
    }

    OnWeaponTreesReady(Slot1Nodes, Slot2Nodes, bSlot2Locked,
                       Slot1WeaponName, Slot2WeaponName);
}

void UVSkillTreePreviewWidget::SetActiveTab(EVSkillPreviewTab NewTab)
{
    if (ActiveTab == NewTab)
    {
        return;  // Already on this tab  -  no-op.
    }

    ActiveTab = NewTab;
    OnTabChanged(NewTab);
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

EVSkillPreviewTab UVSkillTreePreviewWidget::GetActiveTab() const
{
    return ActiveTab;
}

bool UVSkillTreePreviewWidget::IsSecondWeaponSlotUnlocked() const
{
    return CachedCharLevel >= ValdruunConstants::SecondWeaponSlotLevel;
}

int32 UVSkillTreePreviewWidget::GetClassTreeSPSpent() const
{
    UVSkillTree* ClassTree = CachedClassTree.Get();
    return ClassTree ? ClassTree->GetTotalSPSpent() : 0;
}

int32 UVSkillTreePreviewWidget::GetClassTreeSPTotal() const
{
    UVSkillTree* ClassTree = CachedClassTree.Get();
    if (ClassTree && ClassTree->GetClassData())
    {
        return ClassTree->GetClassData()->GetTotalTreeSPCost();
    }
    // GDD § 5.3: full class tree costs 28 SP.
    return 28;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

FVSkillNodePreviewData UVSkillTreePreviewWidget::BuildClassNodePreview(
    UVSkillNode* Node,
    UVSkillTree* ClassTree,
    int32 CharLevel,
    int32 AvailableSP)
{
    FVSkillNodePreviewData Preview;

    Preview.NodeID            = Node->NodeID;
    Preview.NodeName          = Node->NodeName;
    Preview.NodeDescription   = Node->Description;
    Preview.NodeTier          = Node->Tier;
    Preview.SPCost            = Node->SPCost;
    Preview.NodeType          = Node->NodeType;
    Preview.EffectiveMinLevel = Node->GetEffectiveMinLevel();
    Preview.SkillIcon         = Node->SkillIcon;
    Preview.SkillIconColor    = Node->SkillIconColor;
    Preview.PrerequisiteNodeIDs = Node->Prerequisites;

    if (ClassTree)
    {
        Preview.bIsUnlocked   = ClassTree->IsNodeUnlocked(Node->NodeID);
        Preview.bCanUnlockNow = !Preview.bIsUnlocked
            && ClassTree->CanUnlockNode(Node->NodeID, CharLevel, AvailableSP);
    }

    return Preview;
}

FVSkillNodePreviewData UVSkillTreePreviewWidget::BuildWeaponNodePreview(
    UVSkillNode* Node,
    UVWeaponSkillTree* WeaponTree,
    int32 CharLevel,
    int32 AvailableSP)
{
    FVSkillNodePreviewData Preview;

    Preview.NodeID            = Node->NodeID;
    Preview.NodeName          = Node->NodeName;
    Preview.NodeDescription   = Node->Description;
    Preview.NodeTier          = Node->Tier;
    Preview.SPCost            = Node->SPCost;
    Preview.NodeType          = Node->NodeType;
    Preview.EffectiveMinLevel = Node->GetEffectiveMinLevel();
    Preview.SkillIcon         = Node->SkillIcon;
    Preview.SkillIconColor    = Node->SkillIconColor;
    Preview.PrerequisiteNodeIDs = Node->Prerequisites;

    if (WeaponTree)
    {
        Preview.bIsUnlocked   = WeaponTree->IsNodeUnlocked(Node->NodeID);
        Preview.bCanUnlockNow = !Preview.bIsUnlocked
            && WeaponTree->CanUnlockNode(Node->NodeID, CharLevel, AvailableSP);
    }

    return Preview;
}
