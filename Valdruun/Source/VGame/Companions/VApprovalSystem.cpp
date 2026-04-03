#include "VApprovalSystem.h"
#include "VGameConstants.h"
#include "VTypes.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVApprovalSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    ApprovalValues.Empty();

    // All 8 companions start at 0 (Guarded)  -  they don't know the protagonist yet.
    // These will be replaced by VSaveManager on load if a save file exists.
    const TArray<FName> AllCompanions =
    {
        VCompanionIDs::Keth,
        VCompanionIDs::Seriva,
        VCompanionIDs::Voss,
        VCompanionIDs::Sylara,
        VCompanionIDs::Cassin,
        VCompanionIDs::Talvara,
        VCompanionIDs::Essa,
        VCompanionIDs::Davan
    };

    for (const FName& CompanionID : AllCompanions)
    {
        ApprovalValues.Add(CompanionID, 0);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVApprovalSystem: Initialized. All %d companions start at Guarded (0)."),
        ApprovalValues.Num());
}


// =============================================================================
// MODIFY APPROVAL
// =============================================================================

void UVApprovalSystem::ModifyApproval(FName CompanionID, int32 Delta)
{
    if (CompanionID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVApprovalSystem::ModifyApproval  -  CompanionID is None. Ignoring."));
        return;
    }

    const int32 OldValue = GetApproval(CompanionID);
    const EVApprovalTier OldTier = ValueToTier(OldValue);

    // Clamp the new value to [0, ApprovalMax].
    const int32 NewValue = FMath::Clamp(OldValue + Delta,
                                        0,
                                        ValdruunConstants::ApprovalMax);

    const EVApprovalTier NewTier = ValueToTier(NewValue);

    ApprovalValues.FindOrAdd(CompanionID) = NewValue;

    // Only log if something actually changed (avoid spam on zero-delta calls).
    if (Delta != 0)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVApprovalSystem: '%s' approval %+d (was %d, now %d) [tier: %d → %d]."),
            *CompanionID.ToString(),
            Delta, OldValue, NewValue,
            static_cast<int32>(OldTier),
            static_cast<int32>(NewTier));
    }

    // Only broadcast the delegate when the tier CHANGES  -  not on every point change.
    // This prevents dialogue systems and campfire checks from firing constantly
    // on small +1 or +2 deltas that stay within the same tier.
    if (NewTier != OldTier)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVApprovalSystem: '%s' approval tier changed: %d → %d. Broadcasting."),
            *CompanionID.ToString(),
            static_cast<int32>(OldTier),
            static_cast<int32>(NewTier));

        OnApprovalTierChanged.Broadcast(CompanionID, OldTier, NewTier);
    }
}


// =============================================================================
// QUERY APPROVAL
// =============================================================================

int32 UVApprovalSystem::GetApproval(FName CompanionID) const
{
    const int32* ValuePtr = ApprovalValues.Find(CompanionID);
    // 0 (Guarded) for any companion not yet in the map  -  safe default.
    return ValuePtr ? *ValuePtr : 0;
}

EVApprovalTier UVApprovalSystem::GetApprovalTier(FName CompanionID) const
{
    return ValueToTier(GetApproval(CompanionID));
}

bool UVApprovalSystem::IsAtLeastTier(FName CompanionID, EVApprovalTier Tier) const
{
    // Cast both to uint8 for comparison  -  enum order matches tier order.
    // Guarded (0) < Open (1) < Trusted (2) < Bond (3).
    return static_cast<uint8>(GetApprovalTier(CompanionID)) >= static_cast<uint8>(Tier);
}

TMap<FName, int32> UVApprovalSystem::GetAllApprovalValues() const
{
    return ApprovalValues;
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVApprovalSystem::RestoreFromSaveData(const TMap<FName, int32>& SavedApproval)
{
    ApprovalValues.Empty();

    for (const TPair<FName, int32>& Entry : SavedApproval)
    {
        if (!Entry.Key.IsNone())
        {
            // Clamp restored values  -  protects against save file corruption.
            SetApproval(Entry.Key, Entry.Value);
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVApprovalSystem: Restored approval for %d companion(s) from save."),
        ApprovalValues.Num());
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

EVApprovalTier UVApprovalSystem::ValueToTier(int32 Value) const
{
    // Thresholds from VGameConstants.h  -  the player never sees these values or labels.
    // The boundaries are inclusive on the upper end: Bond starts at 86, not 85+1.
    if (Value >= ValdruunConstants::ApprovalThresholdBond)
    {
        return EVApprovalTier::Bond;
    }
    if (Value >= ValdruunConstants::ApprovalThresholdTrusted)
    {
        return EVApprovalTier::Trusted;
    }
    if (Value >= ValdruunConstants::ApprovalThresholdOpen)
    {
        return EVApprovalTier::Open;
    }
    return EVApprovalTier::Guarded;
}

void UVApprovalSystem::SetApproval(FName CompanionID, int32 Value)
{
    // Silent set  -  no delegate broadcast. Used only during save restore.
    // The game should not fire behavioral events as if relationships just changed
    // when loading a save file. The world is resuming, not transitioning.
    const int32 Clamped = FMath::Clamp(Value, 0, ValdruunConstants::ApprovalMax);
    ApprovalValues.FindOrAdd(CompanionID) = Clamped;
}
