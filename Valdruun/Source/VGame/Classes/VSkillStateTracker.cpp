#include "VSkillStateTracker.h"
#include "../Characters/VBaseCharacter.h"
#include "../Combat/VCombatComponent.h"
#include "../VGameConstants.h"
#include "VSkillNode.h"

UVSkillStateTracker::UVSkillStateTracker()
{
    // This component is event-driven  -  no per-frame tick needed.
    // TickCooldowns() and RefreshAvailability() are called explicitly
    // by the battle manager at the start of each character's turn.
    PrimaryComponentTick.bCanEverTick = false;
}

void UVSkillStateTracker::BeginPlay()
{
    Super::BeginPlay();

    // Cache a weak pointer to the owning character so RefreshAvailability()
    // can read CurrentMP without going through GetOwner() on every call.
    AVBaseCharacter* Owner = Cast<AVBaseCharacter>(GetOwner());
    if (!Owner)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VSkillStateTracker: Owner is not an AVBaseCharacter! "
                 "This component must only be placed on AVBaseCharacter subclasses."));
        return;
    }

    OwnerCharacter = Owner;
}

// ─────────────────────────────────────────────────────────────────────────────
// BATTLE SETUP
// ─────────────────────────────────────────────────────────────────────────────

void UVSkillStateTracker::InitializeForBattle(
    const TArray<UVSkillNode*>& ClassNodes,
    const TArray<FName>& UnlockedClassIDs,
    const TArray<UVSkillNode*>& WeaponNodes,
    const TArray<FName>& UnlockedWeaponIDs,
    int32 CharacterLevel)
{
    // Start completely clean  -  wipe any state from the previous battle.
    ResetForNewBattle();

    // Store the character's level so RefreshAvailability() can check
    // level gates (Signature needs Lv16, Forbidden needs Lv25) each turn.
    CachedCharacterLevel = CharacterLevel;

    // Build a fast-lookup set from the unlocked class NodeIDs.
    // TSet gives O(1) Contains() checks, which matters when iterating many nodes.
    TSet<FName> UnlockedClassSet(UnlockedClassIDs);

    // Register every class skill node  -  locked or unlocked.
    // The widget needs to show all nodes (greyed-out for locked ones).
    for (UVSkillNode* Node : ClassNodes)
    {
        if (!Node)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VSkillStateTracker::InitializeForBattle: Null class node skipped."));
            continue;
        }
        RegisterNode(Node, UnlockedClassSet.Contains(Node->NodeID));
    }

    // Build a fast-lookup set for weapon nodes, then register them.
    TSet<FName> UnlockedWeaponSet(UnlockedWeaponIDs);
    for (UVSkillNode* Node : WeaponNodes)
    {
        if (!Node)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VSkillStateTracker::InitializeForBattle: Null weapon node skipped."));
            continue;
        }

        // Skip duplicate NodeIDs  -  a weapon node could theoretically share an ID with
        // a class node in a misconfigured DataAsset. Log a warning and skip.
        if (TrackedSkills.Contains(Node->NodeID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VSkillStateTracker::InitializeForBattle: Duplicate NodeID '%s' skipped. "
                     "Check DataAssets for duplicate NodeIDs across class and weapon trees."),
                *Node->NodeID.ToString());
            continue;
        }

        RegisterNode(Node, UnlockedWeaponSet.Contains(Node->NodeID));
    }

    // Run the first availability pass so the UI is correct from turn one.
    RefreshAvailability();

    UE_LOG(LogTemp, Verbose,
        TEXT("VSkillStateTracker: Initialized with %d skills (Lv %d character)."),
        TrackedSkills.Num(), CachedCharacterLevel);
}

void UVSkillStateTracker::ResetForNewBattle()
{
    // Clear all tracked entries  -  InitializeForBattle() will refill them.
    TrackedSkills.Empty();

    // The Forbidden Technique is once-per-battle. A new battle resets the gate.
    bForbiddenTechniqueUsedThisBattle = false;

    CachedCharacterLevel = 1;
}

// ─────────────────────────────────────────────────────────────────────────────
// PER-TURN UPDATES
// ─────────────────────────────────────────────────────────────────────────────

void UVSkillStateTracker::TickCooldowns()
{
    // Walk every tracked skill and decrement its cooldown counter if it's > 0.
    // Skills at 0 are already ready  -  no-op for them.
    for (auto& Pair : TrackedSkills)
    {
        FVSkillTrackerEntry& Entry = Pair.Value;
        if (Entry.CurrentCooldown > 0)
        {
            --Entry.CurrentCooldown;

            UE_LOG(LogTemp, Verbose,
                TEXT("VSkillStateTracker: '%s' cooldown ticked to %d."),
                *Entry.NodeData->NodeName.ToString(), Entry.CurrentCooldown);
        }
    }
    // Note: RefreshAvailability() must be called AFTER this to reflect the new counts.
}

void UVSkillStateTracker::RefreshAvailability()
{
    // Read current MP once  -  every EvaluateEntry call needs it and this avoids
    // hitting GetOwner() on every iteration of potentially 13+ skills.
    float CurrentMP = 0.0f;
    UVCombatComponent* CombatComp = nullptr;

    if (OwnerCharacter.IsValid())
    {
        CurrentMP = OwnerCharacter->BaseStats.CurrentMP;
        CombatComp = OwnerCharacter->CombatComponent.Get();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillStateTracker::RefreshAvailability: OwnerCharacter is invalid. "
                 "All skills will show as unavailable."));
    }

    // Evaluate every tracked skill. EvaluateEntry updates the entry in place.
    for (auto& Pair : TrackedSkills)
    {
        EvaluateEntry(Pair.Value, CurrentMP, CombatComp);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// SKILL USE NOTIFICATION
// ─────────────────────────────────────────────────────────────────────────────

void UVSkillStateTracker::NotifySkillUsed(FName NodeID)
{
    FVSkillTrackerEntry* Entry = TrackedSkills.Find(NodeID);
    if (!Entry)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillStateTracker::NotifySkillUsed: NodeID '%s' is not tracked. "
                 "Did InitializeForBattle() include this node?"),
            *NodeID.ToString());
        return;
    }

    if (!Entry->NodeData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VSkillStateTracker::NotifySkillUsed: Entry for '%s' has null NodeData."),
            *NodeID.ToString());
        return;
    }

    // Start the cooldown. Clamp to the designer safety max to prevent data errors
    // from locking a skill for an absurdly long time.
    const int32 ClampedCooldown = FMath::Clamp(
        Entry->NodeData->CooldownTurns,
        0,
        ValdruunConstants::SkillMaxCooldownTurns);
    Entry->CurrentCooldown = ClampedCooldown;

    // Forbidden Techniques are once-per-battle. The MP drain is handled by
    // AVBaseCharacter::UseMP()  -  we only set the flag here.
    if (Entry->NodeData->IsAllMPSkill())
    {
        bForbiddenTechniqueUsedThisBattle = true;

        UE_LOG(LogTemp, Log,
            TEXT("VSkillStateTracker: Forbidden Technique '%s' used. "
                 "Blocked for the remainder of this battle."),
            *Entry->NodeData->NodeName.ToString());
    }

    // Immediately refresh availability so the slot goes grey in the same frame
    // the skill resolves  -  no one-turn lag in the UI.
    RefreshAvailability();
}

// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

TArray<UVSkillNode*> UVSkillStateTracker::GetAvailableSkills() const
{
    TArray<UVSkillNode*> Result;
    for (const auto& Pair : TrackedSkills)
    {
        const FVSkillTrackerEntry& Entry = Pair.Value;
        if (Entry.bAvailableThisTurn && Entry.NodeData)
        {
            Result.Add(Entry.NodeData);
        }
    }
    return Result;
}

TArray<FVSkillTrackerEntry> UVSkillStateTracker::GetAllTrackedSkills() const
{
    TArray<FVSkillTrackerEntry> Result;
    TrackedSkills.GenerateValueArray(Result);
    return Result;
}

FVSkillTrackerEntry UVSkillStateTracker::GetSkillEntry(FName NodeID, bool& bFound) const
{
    const FVSkillTrackerEntry* Entry = TrackedSkills.Find(NodeID);
    if (Entry)
    {
        bFound = true;
        return *Entry;
    }

    // Return a default-constructed (invalid) entry  -  caller must check bFound.
    bFound = false;
    return FVSkillTrackerEntry();
}

bool UVSkillStateTracker::IsSkillAvailable(FName NodeID) const
{
    const FVSkillTrackerEntry* Entry = TrackedSkills.Find(NodeID);
    return Entry ? Entry->bAvailableThisTurn : false;
}

EVSkillUnavailableReason UVSkillStateTracker::GetUnavailableReason(FName NodeID) const
{
    const FVSkillTrackerEntry* Entry = TrackedSkills.Find(NodeID);
    if (!Entry)
    {
        // NodeID not tracked at all  -  treat as not unlocked.
        return EVSkillUnavailableReason::NotUnlocked;
    }
    return Entry->UnavailableReason;
}

int32 UVSkillStateTracker::GetSkillCooldown(FName NodeID) const
{
    const FVSkillTrackerEntry* Entry = TrackedSkills.Find(NodeID);
    return Entry ? Entry->CurrentCooldown : 0;
}

bool UVSkillStateTracker::IsForbiddenTechniqueUsedThisBattle() const
{
    return bForbiddenTechniqueUsedThisBattle;
}

int32 UVSkillStateTracker::GetTrackedCharacterLevel() const
{
    return CachedCharacterLevel;
}

// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVSkillStateTracker::RegisterNode(UVSkillNode* Node, bool bIsUnlocked)
{
    // Build the entry with the initial unlock state. Cooldown starts at 0 (fresh battle).
    FVSkillTrackerEntry Entry;
    Entry.NodeData       = Node;
    Entry.bUnlocked      = bIsUnlocked;
    Entry.CurrentCooldown = 0;
    Entry.bAvailableThisTurn = false; // Will be set by the first RefreshAvailability() call.
    Entry.UnavailableReason = bIsUnlocked
        ? EVSkillUnavailableReason::Available
        : EVSkillUnavailableReason::NotUnlocked;

    TrackedSkills.Add(Node->NodeID, Entry);
}

void UVSkillStateTracker::EvaluateEntry(FVSkillTrackerEntry& Entry,
                                        float CurrentMP,
                                        UVCombatComponent* CombatComp) const
{
    // Passives are never selectable  -  they apply automatically.
    if (Entry.NodeData->ActionSlotType == EVSkillActionSlot::Passive)
    {
        Entry.bAvailableThisTurn = false;
        Entry.UnavailableReason  = EVSkillUnavailableReason::IsPassive;
        return;
    }

    // Must be unlocked with SP first.
    if (!Entry.bUnlocked)
    {
        Entry.bAvailableThisTurn = false;
        Entry.UnavailableReason  = EVSkillUnavailableReason::NotUnlocked;
        return;
    }

    // Level gate  -  Signature skills need Lv16, Forbidden need Lv25.
    // GetEffectiveMinLevel() already accounts for node type.
    if (CachedCharacterLevel < Entry.NodeData->GetEffectiveMinLevel())
    {
        Entry.bAvailableThisTurn = false;
        Entry.UnavailableReason  = EVSkillUnavailableReason::LevelRequirementNotMet;
        return;
    }

    // Cooldown gate.
    if (Entry.CurrentCooldown > 0)
    {
        Entry.bAvailableThisTurn = false;
        Entry.UnavailableReason  = EVSkillUnavailableReason::OnCooldown;
        return;
    }

    // MP gate.
    // Forbidden Techniques drain ALL remaining MP. They just need MP > 0 AND
    // have not been used this battle yet.
    if (Entry.NodeData->IsAllMPSkill())
    {
        if (bForbiddenTechniqueUsedThisBattle)
        {
            Entry.bAvailableThisTurn = false;
            Entry.UnavailableReason  = EVSkillUnavailableReason::ForbiddenAlreadyUsed;
            return;
        }
        if (CurrentMP <= 0.0f)
        {
            Entry.bAvailableThisTurn = false;
            Entry.UnavailableReason  = EVSkillUnavailableReason::InsufficientMP;
            return;
        }
    }
    else if (Entry.NodeData->MPCost > 0.0f)
    {
        // Standard MP cost  -  character must have enough MP.
        if (CurrentMP < Entry.NodeData->MPCost)
        {
            Entry.bAvailableThisTurn = false;
            Entry.UnavailableReason  = EVSkillUnavailableReason::InsufficientMP;
            return;
        }
    }

    // Action slot gate  -  check whether the required slot is still free this turn.
    if (CombatComp)
    {
        if (Entry.NodeData->ActionSlotType == EVSkillActionSlot::Primary
            && !CombatComp->CanUsePrimaryAction())
        {
            Entry.bAvailableThisTurn = false;
            Entry.UnavailableReason  = EVSkillUnavailableReason::ActionSlotUsed;
            return;
        }
        if (Entry.NodeData->ActionSlotType == EVSkillActionSlot::Quick
            && !CombatComp->CanUseQuickAction())
        {
            Entry.bAvailableThisTurn = false;
            Entry.UnavailableReason  = EVSkillUnavailableReason::ActionSlotUsed;
            return;
        }
    }

    // All checks passed  -  skill is available this turn.
    Entry.bAvailableThisTurn = true;
    Entry.UnavailableReason  = EVSkillUnavailableReason::Available;
}
