#include "VGuildPost.h"
#include "VQuestManager.h"
#include "VGameConstants.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVGuildPost::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    UnveiledRank = ValdruunConstants::UnveiledRankMin;   // 0 = Outsider at game start
    AvailableCommissions.Empty();
    ActiveCommissionIDs.Empty();

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Initialized. Player starts as Outsider (Rank 0)."));
}


// =============================================================================
// UNVEILED RANK
// =============================================================================

int32 UVGuildPost::GetUnveiledRank() const
{
    return UnveiledRank;
}

void UVGuildPost::IncreaseRank(int32 Amount)
{
    if (Amount <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildPost::IncreaseRank  -  Amount must be > 0. Ignoring."));
        return;
    }

    const int32 OldRank = UnveiledRank;
    UnveiledRank = FMath::Clamp(UnveiledRank + Amount,
                                ValdruunConstants::UnveiledRankMin,
                                ValdruunConstants::UnveiledRankMax);

    if (UnveiledRank != OldRank)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGuildPost: Unveiled Rank increased from %d to %d."),
            OldRank, UnveiledRank);

        OnUnveiledRankChanged.Broadcast(OldRank, UnveiledRank);
    }
}

void UVGuildPost::SetRank(int32 NewRank)
{
    const int32 ClampedRank = FMath::Clamp(NewRank,
                                           ValdruunConstants::UnveiledRankMin,
                                           ValdruunConstants::UnveiledRankMax);
    const int32 OldRank     = UnveiledRank;
    UnveiledRank = ClampedRank;

    if (UnveiledRank != OldRank)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGuildPost: Unveiled Rank set to %d (was %d)."),
            UnveiledRank, OldRank);

        OnUnveiledRankChanged.Broadcast(OldRank, UnveiledRank);
    }
}

bool UVGuildPost::IsBlackMarketAccessible() const
{
    // Black Market requires maximum rank (Rank 5 = Black Mark tier).
    return UnveiledRank >= ValdruunConstants::UnveiledRankMax;
}

bool UVGuildPost::CanAccessTier(EVQuestTier Tier) const
{
    // Each tier maps to a minimum Unveiled Rank.
    // Iron = Rank 0 (always accessible) through Black Mark = Rank 4.
    switch (Tier)
    {
    case EVQuestTier::Iron:
        return true;   // All players can see Iron commissions.

    case EVQuestTier::Bronze:
        return UnveiledRank >= 1;

    case EVQuestTier::Silver:
        return UnveiledRank >= 2;

    case EVQuestTier::Gold:
        return UnveiledRank >= 3;

    case EVQuestTier::BlackMark:
        // Black Mark commissions require Rank 4 to accept, Rank 5 for Black Market stock.
        return UnveiledRank >= 4;

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildPost::CanAccessTier  -  Unknown tier. Returning false."));
        return false;
    }
}


// =============================================================================
// COMMISSION BOARD
// =============================================================================

void UVGuildPost::SetAvailableCommissions(const TArray<UVQuestData*>& NewCommissions)
{
    AvailableCommissions.Empty();

    for (UVQuestData* Commission : NewCommissions)
    {
        if (Commission)
        {
            AvailableCommissions.Add(Commission);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVGuildPost::SetAvailableCommissions  -  A null commission was passed. Skipping."));
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Commission board updated with %d commission(s)."),
        AvailableCommissions.Num());
}

TArray<UVQuestData*> UVGuildPost::GetAccessibleCommissions() const
{
    TArray<UVQuestData*> Result;

    // Get the quest manager to filter out active and completed quests.
    UVQuestManager* QuestMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVQuestManager>()
        : nullptr;

    for (const TObjectPtr<UVQuestData>& Commission : AvailableCommissions)
    {
        if (!Commission)
        {
            continue;
        }

        // Filter: player rank must meet the commission's minimum rank.
        if (!CanAccessTier(Commission->Tier))
        {
            continue;
        }

        // Filter: must not already be active.
        if (ActiveCommissionIDs.Contains(Commission->QuestID))
        {
            continue;
        }

        // Filter: must not already be completed.
        if (QuestMgr && QuestMgr->IsQuestComplete(Commission->QuestID))
        {
            continue;
        }

        Result.Add(Commission.Get());
    }

    return Result;
}

bool UVGuildPost::AcceptCommission(FName QuestID)
{
    // Find the commission on the current board.
    UVQuestData* Commission = FindCommissionOnBoard(QuestID);
    if (!Commission)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildPost::AcceptCommission  -  Commission '%s' is not on the current board."),
            *QuestID.ToString());
        return false;
    }

    // Check rank access.
    if (!CanAccessTier(Commission->Tier))
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVGuildPost::AcceptCommission  -  Player Rank %d is too low to accept '%s' "
                 "(requires tier %d)."),
            UnveiledRank, *QuestID.ToString(), static_cast<int32>(Commission->Tier));
        return false;
    }

    // Check not already active.
    if (ActiveCommissionIDs.Contains(QuestID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVGuildPost::AcceptCommission  -  Commission '%s' is already active."),
            *QuestID.ToString());
        return false;
    }

    // Delegate the actual quest start to VQuestManager.
    UVQuestManager* QuestMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVQuestManager>()
        : nullptr;

    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVGuildPost::AcceptCommission  -  Could not get UVQuestManager. "
                 "Cannot start commission '%s'."),
            *QuestID.ToString());
        return false;
    }

    if (!QuestMgr->StartQuest(Commission))
    {
        // QuestManager already logged the reason.
        return false;
    }

    ActiveCommissionIDs.Add(QuestID);

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Commission '%s' accepted. Active commissions: %d."),
        *QuestID.ToString(), ActiveCommissionIDs.Num());

    OnCommissionAccepted.Broadcast(QuestID);
    return true;
}

void UVGuildPost::NotifyCommissionCompleted(FName QuestID)
{
    if (!ActiveCommissionIDs.Contains(QuestID))
    {
        // Not a guild commission  -  handled by VQuestManager directly.
        return;
    }

    ActiveCommissionIDs.Remove(QuestID);

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Commission '%s' completed and removed from active list. "
             "Unveiled Marks reward was distributed by VQuestManager."),
        *QuestID.ToString());
}

bool UVGuildPost::IsCommissionActive(FName QuestID) const
{
    return ActiveCommissionIDs.Contains(QuestID);
}

TArray<FName> UVGuildPost::GetActiveCommissionIDs() const
{
    // Convert TSet to TArray for serialization  -  TSet is not directly
    // serializable in save game UPROPERTY fields.
    return ActiveCommissionIDs.Array();
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVGuildPost::RestoreFromSaveData(int32 SavedRank, const TArray<FName>& SavedActiveCommissions)
{
    SetRank(SavedRank);

    ActiveCommissionIDs.Empty();
    for (const FName& CommissionID : SavedActiveCommissions)
    {
        if (!CommissionID.IsNone())
        {
            ActiveCommissionIDs.Add(CommissionID);
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVGuildPost: Restored Rank %d and %d active commission(s) from save."),
        UnveiledRank, ActiveCommissionIDs.Num());
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

UVQuestData* UVGuildPost::FindCommissionOnBoard(FName QuestID) const
{
    for (const TObjectPtr<UVQuestData>& Commission : AvailableCommissions)
    {
        if (Commission && Commission->QuestID == QuestID)
        {
            return Commission.Get();
        }
    }
    return nullptr;
}
