#include "Companions/VCompanionDisplayData.h"
#include "VGameConstants.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVCompanionDisplayData  -  Portrait Access
// ─────────────────────────────────────────────────────────────────────────────

UTexture2D* UVCompanionDisplayData::GetPortraitTexture(FName ExpressionKey, EVApprovalTier CurrentTier) const
{
    // Guard the "bond" portrait behind the Bond approval threshold.
    // The player should never see this special portrait until they've earned it.
    if (ExpressionKey == FName("bond") && CurrentTier < EVApprovalTier::Bond)
    {
        // Fall through to "neutral" by reassigning the key.
        ExpressionKey = FName("neutral");
    }

    // Look up the requested expression key in the portrait map.
    if (const TObjectPtr<UTexture2D>* FoundTexture = PortraitTextures.Find(ExpressionKey))
    {
        if (*FoundTexture != nullptr)
        {
            return FoundTexture->Get();
        }
    }

    // Requested key was absent or null  -  fall back to "neutral".
    if (ExpressionKey != FName("neutral"))
    {
        if (const TObjectPtr<UTexture2D>* NeutralTexture = PortraitTextures.Find(FName("neutral")))
        {
            if (*NeutralTexture != nullptr)
            {
                return NeutralTexture->Get();
            }
        }
    }

    // Neither the requested key nor "neutral" are present  -  asset is not set up.
    UE_LOG(LogTemp, Warning,
        TEXT("UVCompanionDisplayData [%s]: No portrait texture found for key '%s' "
             "and no 'neutral' fallback assigned. Assign portrait textures in the DataAsset."),
        *CompanionID.ToString(), *ExpressionKey.ToString());

    return nullptr;
}


// ─────────────────────────────────────────────────────────────────────────────
// UVCompanionDisplayData  -  Approval Tier Icon Access
// ─────────────────────────────────────────────────────────────────────────────

UTexture2D* UVCompanionDisplayData::GetApprovalTierIcon(EVApprovalTier Tier) const
{
    // Cast the enum to int32 for the TMap lookup (keys: 0=Guarded, 1=Open, 2=Trusted, 3=Bond).
    const int32 TierKey = static_cast<int32>(Tier);

    if (const TObjectPtr<UTexture2D>* FoundIcon = ApprovalTierIcons.Find(TierKey))
    {
        if (*FoundIcon != nullptr)
        {
            return FoundIcon->Get();
        }
    }

    // Missing icon  -  this breaks the UI's approval indicator. Log so the artist can fix it.
    UE_LOG(LogTemp, Warning,
        TEXT("UVCompanionDisplayData [%s]: ApprovalTierIcons is missing an entry for tier %d. "
             "Assign all 4 tier icons (0–3) in the DataAsset."),
        *CompanionID.ToString(), TierKey);

    return nullptr;
}
