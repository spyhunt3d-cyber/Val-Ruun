#include "Story/VTrueEndingTracker.h"
#include "Quests/VQuestManager.h"
#include "Companions/VApprovalSystem.h"
#include "Save/VDecisionFlag.h"
#include "VGameConstants.h"
#include "VTypes.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVTrueEndingTracker::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Error, TEXT("UVTrueEndingTracker::Initialize - no GameInstance."));
        return;
    }

    // Cache both subsystems we depend on
    CachedQuestManager   = GI->GetSubsystem<UVQuestManager>();
    CachedApprovalSystem = GI->GetSubsystem<UVApprovalSystem>();

    // Bind to decision flag changes so Conditions 1, 3, and 4 update in real time.
    // HandleDecisionFlagChanged filters to only the four relevant flags.
    if (UVQuestManager* QM = CachedQuestManager.Get())
    {
        QM->OnDecisionFlagChanged.AddDynamic(
            this, &UVTrueEndingTracker::HandleDecisionFlagChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("UVTrueEndingTracker::Initialize - "
            "VQuestManager not found. Flag-based conditions will not update live."));
    }

    // Bind to approval tier changes so Condition 2 (Bond companion count)
    // updates in real time. HandleApprovalTierChanged filters to Bond-tier events.
    if (UVApprovalSystem* AS = CachedApprovalSystem.Get())
    {
        AS->OnApprovalTierChanged.AddDynamic(
            this, &UVTrueEndingTracker::HandleApprovalTierChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("UVTrueEndingTracker::Initialize - "
            "VApprovalSystem not found. Bond companion count will not update live."));
    }
}

void UVTrueEndingTracker::Deinitialize()
{
    // Remove our callbacks before the subsystems are torn down.
    // Leaving dangling AddDynamic bindings causes crashes on shutdown.
    if (UVQuestManager* QM = CachedQuestManager.Get())
    {
        QM->OnDecisionFlagChanged.RemoveDynamic(
            this, &UVTrueEndingTracker::HandleDecisionFlagChanged);
    }

    if (UVApprovalSystem* AS = CachedApprovalSystem.Get())
    {
        AS->OnApprovalTierChanged.RemoveDynamic(
            this, &UVTrueEndingTracker::HandleApprovalTierChanged);
    }

    Super::Deinitialize();
}


// =============================================================================
// MASTER QUERY
// =============================================================================

bool UVTrueEndingTracker::IsTrueEndingUnlocked() const
{
    // All four conditions must be true simultaneously.
    // The "all 8 NPC Cascade teams succeeded" check lives in VCascadeManager
    // because it is a runtime Cascade result, not a pre-Cascade player action.

    // Condition 1: Kael's Ember in inventory (Path A or Path C)
    if (!IsKaelsEmberObtained())
    {
        return false;
    }

    // Condition 2: minimum 2 companions at Bond approval tier (86+)
    // TrueEndingBondCompanionCount = 2 (VGameConstants.h)
    if (GetBondCompanionCount() < ValdruunConstants::TrueEndingBondCompanionCount)
    {
        return false;
    }

    // Condition 3: dossier delivered to the coalition, not a single kingdom
    if (!IsDossierDeliveredToCoalition())
    {
        return false;
    }

    // Condition 4: Path C master switch - must be True Ending Eligible
    if (!IsTrueEndingEligibleFlag())
    {
        return false;
    }

    return true;
}


// =============================================================================
// INDIVIDUAL CONDITION QUERIES
// =============================================================================

bool UVTrueEndingTracker::IsKaelsEmberObtained() const
{
    // The quest system sets KaelsEmber_Obtained to 1 when the item is granted
    // at the end of the Kael boss fight on Path A (silent) or Path C.
    // Using the flag rather than a live inventory check because:
    //   (a) The item can never be dropped, sold, or lost.
    //   (b) VGameInstanceSubsystem has no direct world/character access.
    const UVQuestManager* QM = CachedQuestManager.Get();
    if (!QM)
    {
        return false;
    }

    return QM->GetFlag(VDecisionFlags::KaelsEmber_Obtained) == 1;
}

int32 UVTrueEndingTracker::GetBondCompanionCount() const
{
    // Count each of the 8 playable companions whose approval is at Bond tier.
    // IsAtLeastTier(ID, Bond) checks approval >= ApprovalThresholdBond (86).
    const UVApprovalSystem* AS = CachedApprovalSystem.Get();
    if (!AS)
    {
        return 0;
    }

    // All 8 playable companion IDs from VCompanionIDs (VTypes.h).
    // Declared as a local array to keep this function self-contained.
    const FName AllCompanions[] = {
        VCompanionIDs::Keth,
        VCompanionIDs::Seriva,
        VCompanionIDs::Voss,
        VCompanionIDs::Sylara,
        VCompanionIDs::Cassin,
        VCompanionIDs::Talvara,
        VCompanionIDs::Essa,
        VCompanionIDs::Davan
    };

    int32 BondCount = 0;
    for (const FName& CompanionID : AllCompanions)
    {
        // IsAtLeastTier is the preferred approval gate (see VApprovalSystem.h)
        if (AS->IsAtLeastTier(CompanionID, EVApprovalTier::Bond))
        {
            ++BondCount;
        }
    }
    return BondCount;
}

bool UVTrueEndingTracker::IsDossierDeliveredToCoalition() const
{
    // NoxvaelDossier_Delivery values (VDecisionFlag.h):
    //   0 = not yet delivered
    //   1 = delivered to the full 9-kingdom coalition   <- True Ending path
    //   2 = delivered to Selmyra only
    //   3 = delivered to another single kingdom
    //
    // Only value 1 satisfies this condition. Delivering to a single government
    // (values 2 or 3) is a political choice that forecloses the True Ending.
    const UVQuestManager* QM = CachedQuestManager.Get();
    if (!QM)
    {
        return false;
    }

    return QM->GetFlag(VDecisionFlags::NoxvaelDossier_Delivery) == 1;
}

bool UVTrueEndingTracker::IsTrueEndingEligibleFlag() const
{
    // Two flags must both be set for this condition to pass:
    //
    //   KaelBossFight_Path == 2
    //     The player chose Path C during the Kael boss fight dialogue.
    //     ("You said your name was Kaeleth.")
    //
    //   TrueEnding_Eligible == 1
    //     Set by the narrative system at the exact moment Path C resolves.
    //     Serves as the authoritative "this scene actually completed" marker,
    //     guarding against edge cases where the path flag could theoretically
    //     be set without the cinematic fully running.
    //
    // Both must be true. One without the other is treated as not eligible.
    const UVQuestManager* QM = CachedQuestManager.Get();
    if (!QM)
    {
        return false;
    }

    const bool bPathC        = (QM->GetFlag(VDecisionFlags::KaelBossFight_Path)  == 2);
    const bool bNarrativeSet = (QM->GetFlag(VDecisionFlags::TrueEnding_Eligible) == 1);

    return bPathC && bNarrativeSet;
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVTrueEndingTracker::HandleDecisionFlagChanged(FName FlagName, int32 NewValue)
{
    // VQuestManager fires OnDecisionFlagChanged for every SetFlag() call —
    // including minor quest objective flags, city visit flags, etc.
    // We only care about the four flags that affect our conditions.
    // Broadcasting for every unrelated flag would cause unnecessary widget rebuilds.

    const bool bRelevant =
        (FlagName == VDecisionFlags::KaelsEmber_Obtained)     ||  // Condition 1
        (FlagName == VDecisionFlags::NoxvaelDossier_Delivery) ||  // Condition 3
        (FlagName == VDecisionFlags::TrueEnding_Eligible)     ||  // Condition 4
        (FlagName == VDecisionFlags::KaelBossFight_Path);         // Condition 4

    if (bRelevant)
    {
        OnConditionsChanged.Broadcast();
    }
}

void UVTrueEndingTracker::HandleApprovalTierChanged(
    FName CompanionID, EVApprovalTier OldTier, EVApprovalTier NewTier)
{
    // VApprovalSystem fires OnApprovalTierChanged whenever a companion's tier
    // crosses a boundary in either direction. We only care about Bond tier
    // because that is the only tier that affects the Bond companion count (Condition 2).
    //
    // Tier changes entirely within Guarded/Open/Trusted do not affect the True Ending.
    const bool bBondTierInvolved =
        (OldTier == EVApprovalTier::Bond) ||
        (NewTier == EVApprovalTier::Bond);

    if (bBondTierInvolved)
    {
        OnConditionsChanged.Broadcast();
    }
}
