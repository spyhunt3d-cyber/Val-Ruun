#include "VUnveiledRankManager.h"
#include "VGuildPost.h"
#include "Save/VSaveManager.h"
#include "Engine/GameInstance.h"

// =============================================================================
// UGameInstanceSubsystem lifecycle
// =============================================================================

void UVUnveiledRankManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Start at Outsider rank with zero marks and no quest counts.
    // VSaveManager calls RestoreFromSaveData() after a load to overwrite this.
    CurrentRank           = EVUnveiledRank::Outsider;
    CumulativeMarksEarned = 0;
    QuestCountsByTier.Empty();
}


// =============================================================================
// RANK QUERIES
// =============================================================================

EVUnveiledRank UVUnveiledRankManager::GetCurrentRank() const
{
    return CurrentRank;
}

int32 UVUnveiledRankManager::GetCurrentRankAsInt() const
{
    return static_cast<int32>(CurrentRank);
}

bool UVUnveiledRankManager::HasRankAtLeast(EVUnveiledRank RequiredRank) const
{
    // Both enums are uint8 so the comparison is safe.
    return static_cast<uint8>(CurrentRank) >= static_cast<uint8>(RequiredRank);
}

bool UVUnveiledRankManager::CheckBlackBoardAccess(FName CityID) const
{
    // Black Board access requires Bronze rank or higher (GDD § 8.1).
    // All named cities in Valdruun have a Guild Post, so CityID is not currently
    // filtered — reserved for future settlements without a Guild Post presence.
    return HasRankAtLeast(EVUnveiledRank::Bronze);
}

FVRankProgressData UVUnveiledRankManager::GetProgressData() const
{
    FVRankProgressData Data;
    Data.CurrentRank               = CurrentRank;
    Data.CumulativeMarksEarned     = CumulativeMarksEarned;
    Data.MarksThresholdForNextRank = GetMarksThresholdForNextRank(CurrentRank);
    Data.QuestsRequiredForNextRank = GetQuestsRequiredForNextRank(CurrentRank);

    // Quest count for the tier matching the current rank (Iron rank → Iron quests, etc.).
    const EVQuestTier CurrentTier = RankToQuestTier(CurrentRank);
    const int32*      CountPtr    = QuestCountsByTier.Find(TierToKey(CurrentTier));
    Data.QuestsCompletedAtCurrentTier = CountPtr ? *CountPtr : 0;

    // Composite progress [0.0, 1.0]: 50% marks weight, 50% quest weight.
    if (CurrentRank == EVUnveiledRank::BlackMark)
    {
        // Already at the maximum rank — progress bar shows full.
        Data.ProgressPercent = 1.0f;
    }
    else
    {
        const float MarksProgress = Data.MarksThresholdForNextRank > 0
            ? FMath::Clamp(
                static_cast<float>(CumulativeMarksEarned)
                / static_cast<float>(Data.MarksThresholdForNextRank),
                0.0f, 1.0f)
            : 1.0f; // Outsider → Iron has no marks gate; treat as full.

        const float QuestProgress = Data.QuestsRequiredForNextRank > 0
            ? FMath::Clamp(
                static_cast<float>(Data.QuestsCompletedAtCurrentTier)
                / static_cast<float>(Data.QuestsRequiredForNextRank),
                0.0f, 1.0f)
            : 1.0f; // Outsider → Iron has no quest gate; treat as full.

        Data.ProgressPercent = (MarksProgress + QuestProgress) * 0.5f;
    }

    return Data;
}


// =============================================================================
// RANK ADVANCEMENT — AUTOMATIC
// =============================================================================

void UVUnveiledRankManager::NotifyQuestCompleted(FName QuestID, EVQuestTier Tier)
{
    // Increment the completion count for this commission tier.
    int32& Count = QuestCountsByTier.FindOrAdd(TierToKey(Tier));
    Count++;

    // Attempt an automatic rank advance; does nothing if thresholds aren't met.
    if (!TryAdvanceRank())
    {
        // No rank-up — notify listeners so the progress bar still updates.
        OnProgressUpdated.Broadcast(CurrentRank);
    }
}

void UVUnveiledRankManager::NotifyMarksAwarded(int32 Amount)
{
    if (Amount <= 0)
    {
        // Guard against erroneous calls; cumulative marks only ever increase.
        return;
    }

    CumulativeMarksEarned += Amount;

    // Attempt an automatic rank advance; does nothing if thresholds aren't met.
    if (!TryAdvanceRank())
    {
        // No rank-up — notify listeners so the progress bar still updates.
        OnProgressUpdated.Broadcast(CurrentRank);
    }
}

int32 UVUnveiledRankManager::GetCumulativeMarksEarned() const
{
    return CumulativeMarksEarned;
}

int32 UVUnveiledRankManager::GetQuestsCompletedAtTier(EVQuestTier Tier) const
{
    const int32* CountPtr = QuestCountsByTier.Find(TierToKey(Tier));
    return CountPtr ? *CountPtr : 0;
}


// =============================================================================
// RANK ADVANCEMENT — STORY FORCED
// =============================================================================

void UVUnveiledRankManager::ForceAdvanceToRank(EVUnveiledRank TargetRank)
{
    // Rank never regresses — ignore calls that would maintain or lower rank.
    if (static_cast<uint8>(TargetRank) <= static_cast<uint8>(CurrentRank))
    {
        return;
    }

    ApplyRankChange(CurrentRank, TargetRank);
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVUnveiledRankManager::RestoreFromSaveData(EVUnveiledRank SavedRank,
    int32 SavedCumulativeMarks,
    const TMap<int32, int32>& SavedQuestCounts)
{
    CurrentRank           = SavedRank;
    CumulativeMarksEarned = FMath::Max(0, SavedCumulativeMarks);
    QuestCountsByTier     = SavedQuestCounts;

    // Sync VGuildPost immediately so commission tier access is correct on load.
    if (UVGuildPost* GuildPost = GetGameInstance()->GetSubsystem<UVGuildPost>())
    {
        GuildPost->SetRank(static_cast<int32>(CurrentRank));
    }
}

int32 UVUnveiledRankManager::GetCumulativeMarksForSave() const
{
    return CumulativeMarksEarned;
}

TMap<int32, int32> UVUnveiledRankManager::GetQuestCountsForSave() const
{
    return QuestCountsByTier;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

bool UVUnveiledRankManager::TryAdvanceRank()
{
    // Already at the maximum rank — nothing to advance.
    if (CurrentRank == EVUnveiledRank::BlackMark)
    {
        return false;
    }

    const int32 MarksThreshold  = GetMarksThresholdForNextRank(CurrentRank);
    const int32 QuestsRequired  = GetQuestsRequiredForNextRank(CurrentRank);

    // Outsider → Iron is story-forced (both thresholds are 0 meaning "not required").
    // We must NOT auto-advance from Outsider — that step belongs to Quest 3.
    if (CurrentRank == EVUnveiledRank::Outsider)
    {
        return false;
    }

    // Look up the quest count for the tier that matches the current rank.
    const EVQuestTier CurrentTier = RankToQuestTier(CurrentRank);
    const int32*      CountPtr    = QuestCountsByTier.Find(TierToKey(CurrentTier));
    const int32       QuestsCompleted = CountPtr ? *CountPtr : 0;

    const bool bMarksReady  = CumulativeMarksEarned >= MarksThreshold;
    const bool bQuestsReady = QuestsCompleted       >= QuestsRequired;

    if (bMarksReady && bQuestsReady)
    {
        // Advance exactly one step — the next call will re-evaluate for further advance.
        const EVUnveiledRank OldRank = CurrentRank;
        const EVUnveiledRank NewRank = static_cast<EVUnveiledRank>(
            static_cast<uint8>(CurrentRank) + 1);
        ApplyRankChange(OldRank, NewRank);
        return true;
    }

    return false;
}

void UVUnveiledRankManager::ApplyRankChange(EVUnveiledRank OldRank, EVUnveiledRank NewRank)
{
    CurrentRank = NewRank;

    // Sync VGuildPost so commission tier access reflects the new rank immediately.
    if (UVGuildPost* GuildPost = GetGameInstance()->GetSubsystem<UVGuildPost>())
    {
        GuildPost->SetRank(static_cast<int32>(NewRank));
    }

    // Mark the save dirty so the next auto-save captures the rank change.
    if (UVSaveManager* SaveMgr = GetGameInstance()->GetSubsystem<UVSaveManager>())
    {
        SaveMgr->MarkDirty();
    }

    // Notify all listeners (VUnveiledRankWidget, VGuildPostWidget, etc.).
    OnRankAdvanced.Broadcast(OldRank, NewRank);
}

int32 UVUnveiledRankManager::GetMarksThresholdForNextRank(EVUnveiledRank FromRank) const
{
    switch (FromRank)
    {
    case EVUnveiledRank::Outsider:
        return 0; // Story-forced; marks are not checked for Outsider → Iron.
    case EVUnveiledRank::Iron:
        return VUnveiledRankConstants::MarksThreshold_IronToBronze;
    case EVUnveiledRank::Bronze:
        return VUnveiledRankConstants::MarksThreshold_BronzeToSilver;
    case EVUnveiledRank::Silver:
        return VUnveiledRankConstants::MarksThreshold_SilverToGold;
    case EVUnveiledRank::Gold:
        return VUnveiledRankConstants::MarksThreshold_GoldToBlackMark;
    case EVUnveiledRank::BlackMark:
        return 0; // No next rank.
    default:
        return 0;
    }
}

int32 UVUnveiledRankManager::GetQuestsRequiredForNextRank(EVUnveiledRank FromRank) const
{
    switch (FromRank)
    {
    case EVUnveiledRank::Outsider:
        return 0; // Story-forced; quest count is not checked for Outsider → Iron.
    case EVUnveiledRank::Iron:
        return VUnveiledRankConstants::QuestsRequired_IronToBronze;
    case EVUnveiledRank::Bronze:
        return VUnveiledRankConstants::QuestsRequired_BronzeToSilver;
    case EVUnveiledRank::Silver:
        return VUnveiledRankConstants::QuestsRequired_SilverToGold;
    case EVUnveiledRank::Gold:
        return VUnveiledRankConstants::QuestsRequired_GoldToBlackMark;
    case EVUnveiledRank::BlackMark:
        return 0; // No next rank.
    default:
        return 0;
    }
}

EVQuestTier UVUnveiledRankManager::RankToQuestTier(EVUnveiledRank Rank) const
{
    // Maps the current rank to the commission tier whose completions count toward
    // the NEXT rank. Iron players need Iron quests to reach Bronze, etc.
    switch (Rank)
    {
    case EVUnveiledRank::Outsider:  return EVQuestTier::Iron;      // Unused; step is story-gated.
    case EVUnveiledRank::Iron:      return EVQuestTier::Iron;
    case EVUnveiledRank::Bronze:    return EVQuestTier::Bronze;
    case EVUnveiledRank::Silver:    return EVQuestTier::Silver;
    case EVUnveiledRank::Gold:      return EVQuestTier::Gold;
    case EVUnveiledRank::BlackMark: return EVQuestTier::BlackMark; // At max; unused.
    default:                        return EVQuestTier::Iron;
    }
}

int32 UVUnveiledRankManager::TierToKey(EVQuestTier Tier) const
{
    // Centralizes enum-to-int conversion for QuestCountsByTier map lookups.
    return static_cast<int32>(Tier);
}
