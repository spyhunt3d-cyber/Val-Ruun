#include "VLandmarkProgressWidget.h"
#include "../Characters/VBaseCharacter.h"
#include "../Characters/VHalfRaceComponent.h"
#include "../Classes/VClassBase.h"
#include "../Classes/VSkillNode.h"
#include "../Classes/VSkillTree.h"
#include "../Save/VSaveManager.h"
#include "../VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// SETUP
// ─────────────────────────────────────────────────────────────────────────────

void UVLandmarkProgressWidget::PopulateForCharacter(AVBaseCharacter* Character,
                                                      UVClassBase* ClassBase,
                                                      UVSkillTree* SkillTree)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VLandmarkProgressWidget::PopulateForCharacter: Character is null. No-op."));
        return;
    }

    CachedCharacter = Character;
    CachedClassBase = ClassBase;
    CachedSkillTree = SkillTree;

    const int32 CharLevel = Character->BaseStats.Level;

    // ── Find the first locked landmark level (for the "Next" status) ─────────
    // We scan all 6 landmark levels in ascending order. The lowest landmark
    // the character hasn't reached yet gets EVLandmarkStatus::Next.
    // All higher locked landmarks get EVLandmarkStatus::Locked.
    const int32 LandmarkLevels[] = {5, 10, 15, 20, 25, 30};
    int32 FirstLockedLevel = -1;
    for (int32 Level : LandmarkLevels)
    {
        if (CharLevel < Level)
        {
            FirstLockedLevel = Level;
            break;
        }
    }

    // Get racial component for Lv15 node (protagonist only; null for companions).
    UVHalfRaceComponent* RaceComp = Character->FindComponentByClass<UVHalfRaceComponent>();

    // ── Build all 6 nodes ─────────────────────────────────────────────────────
    // Each builder produces a node with Unlocked or Locked status.
    // After building, we upgrade the first locked node to Next.
    TArray<FVLandmarkNodeData> Nodes;
    Nodes.Reserve(ValdruunConstants::LandmarkCount);

    Nodes.Add(BuildLv5Node(CharLevel));
    Nodes.Add(BuildLv10Node(CharLevel));
    Nodes.Add(BuildLv15Node(CharLevel, RaceComp));
    Nodes.Add(BuildLv20Node(CharLevel));
    Nodes.Add(BuildLv25Node(CharLevel, SkillTree));
    Nodes.Add(BuildLv30Node(CharLevel, Character->BaseStats.FullMasteryStat));

    // ── Upgrade first Locked → Next ───────────────────────────────────────────
    // Find the node matching the first locked level and mark it as Next.
    if (FirstLockedLevel > 0)
    {
        for (FVLandmarkNodeData& Node : Nodes)
        {
            if (Node.LandmarkLevel == FirstLockedLevel &&
                Node.Status == EVLandmarkStatus::Locked)
            {
                Node.Status = EVLandmarkStatus::Next;
                break;
            }
        }
    }

    // Notify Blueprint to render the 6-node timeline.
    OnLandmarkDataReady(Nodes);

    // Fire the Full Mastery selection modal if the character just reached Lv30
    // and hasn't chosen their stat yet.
    if (ShouldTriggerFullMasterySelection())
    {
        OnFullMasterySelectionRequired();
    }
}

void UVLandmarkProgressWidget::CommitFullMasteryStat(EVCharacterStatID ChosenStat)
{
    if (ChosenStat == EVCharacterStatID::None)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VLandmarkProgressWidget::CommitFullMasteryStat: "
                 "ChosenStat is None  -  cannot commit. No-op."));
        return;
    }

    AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VLandmarkProgressWidget::CommitFullMasteryStat: "
                 "CachedCharacter is null. No-op."));
        return;
    }

    // Persist the choice into the character's base stats.
    // VSaveManager reads BaseStats.FullMasteryStat at save time.
    Character->BaseStats.FullMasteryStat = ChosenStat;

    // Mark the save dirty so the next auto-save captures this choice.
    if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
    {
        if (UVSaveManager* SaveMgr = GI->GetSubsystem<UVSaveManager>())
        {
            SaveMgr->MarkDirty();
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("VLandmarkProgressWidget::CommitFullMasteryStat: "
             "Full Mastery stat set to %d for character %s."),
        static_cast<int32>(ChosenStat),
        *Character->GetName());

    // Notify Blueprint to close the modal and refresh the Lv30 node.
    OnFullMasteryStatCommitted(ChosenStat);
}

bool UVLandmarkProgressWidget::ShouldTriggerFullMasterySelection() const
{
    const AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        return false;
    }

    // True only when the character is at or above Full Mastery level AND has
    // not yet made their stat choice.
    return Character->BaseStats.Level >= ValdruunConstants::LandmarkLevel_FullMastery
        && Character->BaseStats.FullMasteryStat == EVCharacterStatID::None;
}


// ─────────────────────────────────────────────────────────────────────────────
// NODE BUILDERS
// ─────────────────────────────────────────────────────────────────────────────

FVLandmarkNodeData UVLandmarkProgressWidget::BuildLv5Node(int32 CharLevel) const
{
    FVLandmarkNodeData Node;
    Node.LandmarkLevel   = 5;
    Node.BonusTitle      = NSLOCTEXT("VLandmark", "Lv5Title",  "Second Weapon Slot");
    Node.BonusDescription = NSLOCTEXT("VLandmark", "Lv5Desc",
        "Carry two weapons simultaneously. Swap between them freely outside of combat.");
    Node.Status          = ComputeStatus(CharLevel, 5, false);
    Node.LevelsRemaining = FMath::Max(0, 5 - CharLevel);
    // No supplementary text for Lv5  -  the bonus speaks for itself.
    return Node;
}

FVLandmarkNodeData UVLandmarkProgressWidget::BuildLv10Node(int32 CharLevel) const
{
    FVLandmarkNodeData Node;
    Node.LandmarkLevel    = 10;
    Node.BonusTitle       = NSLOCTEXT("VLandmark", "Lv10Title", "Burst Mastery");
    Node.BonusDescription = NSLOCTEXT("VLandmark", "Lv10Desc",
        "Your Burst Phase window is permanently extended by 1 second, "
        "giving more time to act during Burst.");
    Node.Status           = ComputeStatus(CharLevel, 10, false);
    Node.LevelsRemaining  = FMath::Max(0, 10 - CharLevel);

    // Supplementary text: shows the before → after Burst window duration.
    // BurstPhaseDurationBase (4.0s) → BurstPhaseDurationBase + BurstPhaseDurationLv10Bonus (5.0s).
    const float BaseWindow    = ValdruunConstants::BurstPhaseDurationBase;
    const float ExtendedWindow = BaseWindow + ValdruunConstants::BurstPhaseDurationLv10Bonus;
    Node.SupplementaryText = FText::Format(
        NSLOCTEXT("VLandmark", "Lv10Supp", "Burst window: {0}s \u2192 {1}s"),
        FText::AsNumber(FMath::RoundToInt(BaseWindow)),
        FText::AsNumber(FMath::RoundToInt(ExtendedWindow)));

    return Node;
}

FVLandmarkNodeData UVLandmarkProgressWidget::BuildLv15Node(int32 CharLevel,
                                                             UVHalfRaceComponent* RaceComp) const
{
    FVLandmarkNodeData Node;
    Node.LandmarkLevel    = 15;
    Node.BonusTitle       = NSLOCTEXT("VLandmark", "Lv15Title", "Half-Race Awakening");
    Node.BonusDescription = NSLOCTEXT("VLandmark", "Lv15Desc",
        "Your dormant half-race passive awakens permanently. "
        "The power in your bloodline can no longer be suppressed.");
    Node.Status           = ComputeStatus(CharLevel, 15, false);
    Node.LevelsRemaining  = FMath::Max(0, 15 - CharLevel);

    // Supplementary text: the specific secondary passive name.
    // We read it from the half-race component if available.
    if (RaceComp && RaceComp->IsInitialized())
    {
        // Map EVHalfRaceType to the passive's display name (GDD § 5.3).
        FText PassiveName;
        switch (RaceComp->GetSecondaryRace())
        {
        case EVHalfRaceType::Frostkin:
            PassiveName = NSLOCTEXT("VLandmark", "Passive_Frostkin",    "Ice Immunity");         break;
        case EVHalfRaceType::Galeborn:
            PassiveName = NSLOCTEXT("VLandmark", "Passive_Galeborn",    "Gale Step");            break;
        case EVHalfRaceType::Tidesoul:
            PassiveName = NSLOCTEXT("VLandmark", "Passive_Tidesoul",    "Phase Dodge");          break;
        case EVHalfRaceType::Ashblood:
            PassiveName = NSLOCTEXT("VLandmark", "Passive_Ashblood",    "Full Ashblood");        break;
        case EVHalfRaceType::Stonemarked:
            PassiveName = NSLOCTEXT("VLandmark", "Passive_Stonemarked", "Full Stonemarked");     break;
        case EVHalfRaceType::Glimmerborn:
            PassiveName = NSLOCTEXT("VLandmark", "Passive_Glimmerborn", "Bonus Quick Action");   break;
        case EVHalfRaceType::Veilborn:
            PassiveName = NSLOCTEXT("VLandmark", "Passive_Veilborn",    "Shadow Step");          break;
        case EVHalfRaceType::Wildheart:
            PassiveName = NSLOCTEXT("VLandmark", "Passive_Wildheart",   "Primal Surge");         break;
        default:
            PassiveName = NSLOCTEXT("VLandmark", "Passive_Unknown",     "Half-Race Passive");    break;
        }
        Node.SupplementaryText = PassiveName;
    }
    else
    {
        // No race component (companion, or pre-creation protagonist).
        // Show a generic label  -  Blueprint can hide this section if appropriate.
        Node.SupplementaryText = NSLOCTEXT("VLandmark", "Lv15SuppGeneric", "Racial Passive");
    }

    return Node;
}

FVLandmarkNodeData UVLandmarkProgressWidget::BuildLv20Node(int32 CharLevel) const
{
    FVLandmarkNodeData Node;
    Node.LandmarkLevel    = 20;
    Node.BonusTitle       = NSLOCTEXT("VLandmark", "Lv20Title", "Class Mastery");
    Node.BonusDescription = NSLOCTEXT("VLandmark", "Lv20Desc",
        "Your mastery of your class peaks. Your primary stat receives a permanent "
        "+15% bonus, retroactively applied to all levels gained so far.");
    Node.Status           = ComputeStatus(CharLevel, 20, false);
    Node.LevelsRemaining  = FMath::Max(0, 20 - CharLevel);

    // Supplementary text: "Your [STAT] permanently +15%"
    // The mastery stat is the one with S-grade growth on the class profile.
    FText StatName = NSLOCTEXT("VLandmark", "Lv20StatUnknown", "primary stat");
    if (CachedClassBase)
    {
        // Scan the growth profile for the S-grade stat  -  that's the mastery stat.
        // (GDD § 5.4: Class Mastery always applies to the class's S-grade stat.)
        const FVStatGrowthProfile& Profile = CachedClassBase->StatGrowthProfile;
        if      (Profile.ATK == EVStatGrowthGrade::S) StatName = NSLOCTEXT("VLandmark", "Lv20_ATK", "ATK");
        else if (Profile.DEF == EVStatGrowthGrade::S) StatName = NSLOCTEXT("VLandmark", "Lv20_DEF", "DEF");
        else if (Profile.SPD == EVStatGrowthGrade::S) StatName = NSLOCTEXT("VLandmark", "Lv20_SPD", "SPD");
        else if (Profile.MAG == EVStatGrowthGrade::S) StatName = NSLOCTEXT("VLandmark", "Lv20_MAG", "MAG");
        else if (Profile.RES == EVStatGrowthGrade::S) StatName = NSLOCTEXT("VLandmark", "Lv20_RES", "RES");
        else if (Profile.HP  == EVStatGrowthGrade::S) StatName = NSLOCTEXT("VLandmark", "Lv20_HP",  "HP");
        else if (Profile.MP  == EVStatGrowthGrade::S) StatName = NSLOCTEXT("VLandmark", "Lv20_MP",  "MP");
    }

    Node.SupplementaryText = FText::Format(
        NSLOCTEXT("VLandmark", "Lv20SuppFmt", "Your {0} permanently +15%"),
        StatName);

    return Node;
}

FVLandmarkNodeData UVLandmarkProgressWidget::BuildLv25Node(int32 CharLevel,
                                                             UVSkillTree* SkillTree) const
{
    FVLandmarkNodeData Node;
    Node.LandmarkLevel    = 25;
    Node.BonusTitle       = NSLOCTEXT("VLandmark", "Lv25Title", "Forbidden Technique");
    Node.BonusDescription = NSLOCTEXT("VLandmark", "Lv25Desc",
        "The final, forbidden node of your class skill tree unlocks. "
        "This technique consumes all remaining MP but delivers devastating power.");
    Node.Status           = ComputeStatus(CharLevel, 25, false);
    Node.LevelsRemaining  = FMath::Max(0, 25 - CharLevel);

    // Supplementary text: the specific Forbidden Technique name and its SP cost.
    // We find the Forbidden node in the class's node list.
    FText TechName = NSLOCTEXT("VLandmark", "Lv25TechUnknown", "Forbidden Technique");
    int32 SPCost   = ValdruunConstants::ForbiddenTechniqueSPCost;  // Typical cost = 5

    if (CachedClassBase)
    {
        for (const TObjectPtr<UVSkillNode>& NodePtr : CachedClassBase->Nodes)
        {
            if (NodePtr && NodePtr->NodeType == EVSkillNodeType::Forbidden)
            {
                TechName = NodePtr->NodeName;
                SPCost   = NodePtr->SPCost;
                break;
            }
        }
    }

    // Also check whether the technique is already unlocked in the skill tree.
    // If unlocked, note that in the description via supplementary text.
    bool bAlreadyUnlocked = false;
    if (SkillTree && CachedClassBase)
    {
        for (const TObjectPtr<UVSkillNode>& NodePtr : CachedClassBase->Nodes)
        {
            if (NodePtr && NodePtr->NodeType == EVSkillNodeType::Forbidden)
            {
                bAlreadyUnlocked = SkillTree->IsNodeUnlocked(NodePtr->NodeID);
                break;
            }
        }
    }

    if (bAlreadyUnlocked)
    {
        Node.SupplementaryText = FText::Format(
            NSLOCTEXT("VLandmark", "Lv25SuppUnlocked", "{0} \u2014 Unlocked"),
            TechName);
    }
    else
    {
        Node.SupplementaryText = FText::Format(
            NSLOCTEXT("VLandmark", "Lv25SuppFmt", "{0} ({1} SP to unlock)"),
            TechName,
            FText::AsNumber(SPCost));
    }

    return Node;
}

FVLandmarkNodeData UVLandmarkProgressWidget::BuildLv30Node(int32 CharLevel,
                                                             EVCharacterStatID ChosenStat) const
{
    FVLandmarkNodeData Node;
    Node.LandmarkLevel    = 30;
    Node.BonusTitle       = NSLOCTEXT("VLandmark", "Lv30Title", "Full Mastery");
    Node.BonusDescription = NSLOCTEXT("VLandmark", "Lv30Desc",
        "Choose one stat to receive S-tier retroactive growth for every level gained. "
        "This choice is permanent and applies immediately to all 30 levels.");
    Node.Status           = ComputeStatus(CharLevel, 30, false);
    Node.LevelsRemaining  = FMath::Max(0, 30 - CharLevel);

    // Supplementary text: the chosen stat name or "Choice pending" if not yet selected.
    if (ChosenStat == EVCharacterStatID::None)
    {
        Node.SupplementaryText = NSLOCTEXT("VLandmark", "Lv30SuppPending", "Choice pending");
    }
    else
    {
        // Convert the chosen stat ID to a display name.
        FText StatName;
        switch (ChosenStat)
        {
        case EVCharacterStatID::HP:  StatName = NSLOCTEXT("VLandmark", "FStat_HP",  "HP");  break;
        case EVCharacterStatID::MP:  StatName = NSLOCTEXT("VLandmark", "FStat_MP",  "MP");  break;
        case EVCharacterStatID::ATK: StatName = NSLOCTEXT("VLandmark", "FStat_ATK", "ATK"); break;
        case EVCharacterStatID::DEF: StatName = NSLOCTEXT("VLandmark", "FStat_DEF", "DEF"); break;
        case EVCharacterStatID::SPD: StatName = NSLOCTEXT("VLandmark", "FStat_SPD", "SPD"); break;
        case EVCharacterStatID::MAG: StatName = NSLOCTEXT("VLandmark", "FStat_MAG", "MAG"); break;
        case EVCharacterStatID::RES: StatName = NSLOCTEXT("VLandmark", "FStat_RES", "RES"); break;
        default: StatName = NSLOCTEXT("VLandmark", "FStat_Unknown", "???");                 break;
        }
        Node.SupplementaryText = FText::Format(
            NSLOCTEXT("VLandmark", "Lv30SuppChosen", "{0} chosen \u2014 S-tier growth applied"),
            StatName);
    }

    return Node;
}

// ─────────────────────────────────────────────────────────────────────────────
// STATUS HELPER
// ─────────────────────────────────────────────────────────────────────────────

EVLandmarkStatus UVLandmarkProgressWidget::ComputeStatus(int32 CharLevel,
                                                          int32 LandmarkLevel,
                                                          bool  bIsFirstLocked)
{
    if (CharLevel >= LandmarkLevel)
    {
        // Character has reached or passed this landmark  -  it's fully unlocked.
        return EVLandmarkStatus::Unlocked;
    }

    if (bIsFirstLocked)
    {
        // This is the character's next goal (the lowest landmark they haven't hit yet).
        return EVLandmarkStatus::Next;
    }

    // Still locked  -  character hasn't reached this level yet.
    return EVLandmarkStatus::Locked;
}
