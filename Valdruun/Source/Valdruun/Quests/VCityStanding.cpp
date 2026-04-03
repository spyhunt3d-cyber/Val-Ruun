#include "VCityStanding.h"
#include "VGameConstants.h"
#include "VTypes.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCityStanding::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    CityStandingValues.Empty();

    // Initialize all 9 cities to Neutral standing (value 2).
    // The character creation system overrides specific cities based on the
    // player's chosen race via SetStartingStanding().
    const TArray<FName> AllCities =
    {
        VCityIDs::Firstaria,
        VCityIDs::Traderna,
        VCityIDs::Fraterna,
        VCityIDs::Irongate,
        VCityIDs::Tidegate,
        VCityIDs::Dawnmere,
        VCityIDs::Duskfall,
        VCityIDs::Cloudfall,
        VCityIDs::Maulvast,
        VCityIDs::Scorchwall
    };

    for (const FName& CityID : AllCities)
    {
        CityStandingValues.Add(CityID, ValdruunConstants::CityStandingNeutralValue);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVCityStanding: Initialized %d cities at Neutral standing (value %d)."),
        CityStandingValues.Num(),
        ValdruunConstants::CityStandingNeutralValue);
}


// =============================================================================
// SETUP
// =============================================================================

void UVCityStanding::SetStartingStanding(FName CityID, EVStandingLevel Level)
{
    if (CityID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCityStanding::SetStartingStanding  -  CityID is None. Ignoring."));
        return;
    }

    const int32 Value = static_cast<int32>(Level);
    CityStandingValues.FindOrAdd(CityID) = FMath::Clamp(Value,
                                                         ValdruunConstants::CityStandingMin,
                                                         ValdruunConstants::CityStandingMax);

    // Silent set  -  no delegate broadcast during initialization to avoid
    // world actors reacting to setup changes before the world is ready.
    UE_LOG(LogTemp, Log,
        TEXT("UVCityStanding: Starting standing for '%s' set to %d (race initialization)."),
        *CityID.ToString(), CityStandingValues[CityID]);
}


// =============================================================================
// MODIFYING STANDING
// =============================================================================

void UVCityStanding::ModifyStanding(FName CityID, int32 Delta)
{
    if (CityID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCityStanding::ModifyStanding  -  CityID is None. Ignoring."));
        return;
    }

    const int32 Current  = GetStandingValue(CityID);
    const int32 NewValue = FMath::Clamp(Current + Delta,
                                        ValdruunConstants::CityStandingMin,
                                        ValdruunConstants::CityStandingMax);

    if (Delta != 0)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVCityStanding: '%s' standing %+d (was %d, now %d)."),
            *CityID.ToString(), Delta, Current, NewValue);
    }

    ApplyStandingChange(CityID, NewValue);
}

void UVCityStanding::SetStanding(FName CityID, EVStandingLevel Level)
{
    if (CityID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVCityStanding::SetStanding  -  CityID is None. Ignoring."));
        return;
    }

    const int32 NewValue = FMath::Clamp(static_cast<int32>(Level),
                                        ValdruunConstants::CityStandingMin,
                                        ValdruunConstants::CityStandingMax);

    UE_LOG(LogTemp, Log,
        TEXT("UVCityStanding: '%s' standing forced to %d (narrative event)."),
        *CityID.ToString(), NewValue);

    ApplyStandingChange(CityID, NewValue);
}


// =============================================================================
// QUERIES
// =============================================================================

EVStandingLevel UVCityStanding::GetStanding(FName CityID) const
{
    return IntToStanding(GetStandingValue(CityID));
}

int32 UVCityStanding::GetStandingValue(FName CityID) const
{
    // Cities not in the map default to Neutral (2)  -  should not happen after
    // Initialize(), but safe to handle for any unknown zone city IDs.
    const int32* ValuePtr = CityStandingValues.Find(CityID);
    return ValuePtr ? *ValuePtr : ValdruunConstants::CityStandingNeutralValue;
}

bool UVCityStanding::IsExiled(FName CityID) const
{
    return GetStanding(CityID) == EVStandingLevel::Exiled;
}

bool UVCityStanding::IsRevered(FName CityID) const
{
    return GetStanding(CityID) == EVStandingLevel::Revered;
}

float UVCityStanding::GetShopPriceMultiplier(FName CityID) const
{
    // Returns the price multiplier based on the player's standing with this city.
    // Sentinel value -1.0 means "Exiled  -  no shop access at all."
    // The UI and shop logic must check for -1.0 before displaying prices.
    //
    // Constants from VGameConstants.h  -  no magic numbers here.

    switch (GetStanding(CityID))
    {
    case EVStandingLevel::Exiled:
        return -1.0f;   // Sentinel: no shop access

    case EVStandingLevel::Suspicious:
        return 1.0f + ValdruunConstants::SuspiciousShopPremium - 1.0f;
        // Note: SuspiciousShopPremium is already 1.20, so return it directly.

    case EVStandingLevel::Neutral:
    case EVStandingLevel::Known:
        return 1.0f;   // No modifier at Neutral or Known

    case EVStandingLevel::Honored:
        return 1.0f - ValdruunConstants::HonoredShopDiscount;   // 0.90

    case EVStandingLevel::Revered:
        return 1.0f - ValdruunConstants::ReveredShopDiscount;   // 0.80

    default:
        UE_LOG(LogTemp, Error,
            TEXT("UVCityStanding::GetShopPriceMultiplier  -  Unrecognized standing for '%s'. "
                 "Returning 1.0."),
            *CityID.ToString());
        return 1.0f;
    }
}

TMap<FName, int32> UVCityStanding::GetAllStandings() const
{
    return CityStandingValues;
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVCityStanding::RestoreFromSaveData(const TMap<FName, int32>& SavedStandings)
{
    CityStandingValues.Empty();

    for (const TPair<FName, int32>& Entry : SavedStandings)
    {
        // Clamp all restored values  -  guards against save file corruption.
        const int32 ClampedValue = FMath::Clamp(Entry.Value,
                                                ValdruunConstants::CityStandingMin,
                                                ValdruunConstants::CityStandingMax);
        CityStandingValues.Add(Entry.Key, ClampedValue);
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVCityStanding: Restored standing for %d city / cities from save."),
        CityStandingValues.Num());
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

EVStandingLevel UVCityStanding::IntToStanding(int32 Value) const
{
    // Clamp and cast to enum. EVStandingLevel values are 0–5.
    const int32 Clamped = FMath::Clamp(Value,
                                       ValdruunConstants::CityStandingMin,
                                       ValdruunConstants::CityStandingMax);
    return static_cast<EVStandingLevel>(Clamped);
}

void UVCityStanding::ApplyStandingChange(FName CityID, int32 NewValue)
{
    // Clamp to valid range.
    const int32 ClampedValue = FMath::Clamp(NewValue,
                                            ValdruunConstants::CityStandingMin,
                                            ValdruunConstants::CityStandingMax);

    // Read the existing tier BEFORE modifying so we can detect changes.
    const int32 OldValue = GetStandingValue(CityID);
    const EVStandingLevel OldTier = IntToStanding(OldValue);
    const EVStandingLevel NewTier = IntToStanding(ClampedValue);

    // Apply the change.
    CityStandingValues.FindOrAdd(CityID) = ClampedValue;

    // Only broadcast if the standing TIER changed (not just the point value).
    // This avoids spamming guard AI and NPCs on every +1 delta within a tier.
    if (NewTier != OldTier)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVCityStanding: '%s' standing tier changed from %d to %d. Broadcasting."),
            *CityID.ToString(),
            static_cast<int32>(OldTier),
            static_cast<int32>(NewTier));

        OnCityStandingChanged.Broadcast(CityID, OldTier, NewTier);
    }
}
