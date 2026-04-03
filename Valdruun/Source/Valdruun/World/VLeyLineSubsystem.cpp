#include "VLeyLineSubsystem.h"
#include "VGameConstants.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVLeyLineSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Start with a clean slate. VSaveManager will call RestoreFromSaveData()
    // immediately after if this is a loaded game.
    ZoneNullriftLevels.Empty();
    ZonePreviousStages.Empty();

    UE_LOG(LogTemp, Log,
        TEXT("UVLeyLineSubsystem: Initialized. All zones start at 0.0 (Clean). "
             "VSaveManager will restore saved corruption on load."));
}


// =============================================================================
// CORRUPTION  -  ADVANCING AND CLEANSING
// =============================================================================

void UVLeyLineSubsystem::AdvanceNullrift(FName ZoneID, float Amount)
{
    if (ZoneID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVLeyLineSubsystem::AdvanceNullrift  -  ZoneID is None. Ignoring."));
        return;
    }

    if (Amount <= 0.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLeyLineSubsystem::AdvanceNullrift  -  Amount is <= 0 for zone '%s'. "
                 "Use CleanseZone() to reduce corruption."),
            *ZoneID.ToString());
        return;
    }

    const float CurrentLevel = GetZoneNullriftLevel(ZoneID);
    const float NewLevel     = FMath::Clamp(CurrentLevel + Amount, 0.0f, ValdruunConstants::NullriftStage4Threshold);

    ApplyLevelChange(ZoneID, NewLevel);
}

void UVLeyLineSubsystem::CleanseZone(FName ZoneID, float Amount)
{
    if (ZoneID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVLeyLineSubsystem::CleanseZone  -  ZoneID is None. Ignoring."));
        return;
    }

    if (Amount <= 0.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVLeyLineSubsystem::CleanseZone  -  Amount is <= 0 for zone '%s'. "
                 "Use AdvanceNullrift() to increase corruption."),
            *ZoneID.ToString());
        return;
    }

    const float CurrentLevel = GetZoneNullriftLevel(ZoneID);
    const float NewLevel     = FMath::Clamp(CurrentLevel - Amount, 0.0f, ValdruunConstants::NullriftStage4Threshold);

    ApplyLevelChange(ZoneID, NewLevel);

    // If the zone has been fully purified, broadcast the special delegate.
    if (FMath::IsNearlyZero(NewLevel))
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVLeyLineSubsystem: Zone '%s' has been fully purified."),
            *ZoneID.ToString());

        OnZonePurified.Broadcast(ZoneID);
    }
}

void UVLeyLineSubsystem::SetZoneNullriftLevel(FName ZoneID, float Level)
{
    if (ZoneID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVLeyLineSubsystem::SetZoneNullriftLevel  -  ZoneID is None. Ignoring."));
        return;
    }

    // Clamp to the valid range.
    const float ClampedLevel = FMath::Clamp(Level, 0.0f, ValdruunConstants::NullriftStage4Threshold);
    ApplyLevelChange(ZoneID, ClampedLevel);
}


// =============================================================================
// QUERIES
// =============================================================================

float UVLeyLineSubsystem::GetZoneNullriftLevel(FName ZoneID) const
{
    // Zones not in the map are implicitly clean (0.0).
    const float* LevelPtr = ZoneNullriftLevels.Find(ZoneID);
    return LevelPtr ? *LevelPtr : 0.0f;
}

EVNullriftStage UVLeyLineSubsystem::GetZoneNullriftStage(FName ZoneID) const
{
    return LevelToStage(GetZoneNullriftLevel(ZoneID));
}

float UVLeyLineSubsystem::GetSpellMisfireChance(FName ZoneID) const
{
    const float Level = GetZoneNullriftLevel(ZoneID);

    // Spells don't misfire until Stage 1 (NullriftMisfireThreshold = 0.25).
    if (Level < ValdruunConstants::NullriftMisfireThreshold)
    {
        return 0.0f;
    }

    // Linear scale from 0% at Stage 1 threshold to NullriftMaxMisfireChance (40%) at full.
    // Formula: MisfireChance = Level * MaxMisfireChance
    // At Level 0.25: 0.25 * 0.40 = 10% | At Level 1.0: 1.0 * 0.40 = 40%
    return FMath::Clamp(
        Level * ValdruunConstants::NullriftMaxMisfireChance,
        0.0f,
        ValdruunConstants::NullriftMaxMisfireChance);
}

bool UVLeyLineSubsystem::IsZoneInHushState(FName ZoneID) const
{
    // The Hush state = NullriftLevel is at or very near 1.0 (Stage 4).
    return FMath::IsNearlyEqual(GetZoneNullriftLevel(ZoneID), ValdruunConstants::NullriftStage4Threshold);
}

bool UVLeyLineSubsystem::IsZonePurified(FName ZoneID) const
{
    return FMath::IsNearlyZero(GetZoneNullriftLevel(ZoneID));
}

TArray<FName> UVLeyLineSubsystem::GetAllTrackedZoneIDs() const
{
    TArray<FName> ZoneIDs;
    ZoneNullriftLevels.GetKeys(ZoneIDs);
    return ZoneIDs;
}

TMap<FName, float> UVLeyLineSubsystem::GetAllZoneLevels() const
{
    // Return a copy for serialization. VSaveManager stores this in FVWorldSaveData.
    return ZoneNullriftLevels;
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVLeyLineSubsystem::RestoreFromSaveData(const TMap<FName, float>& SavedLevels)
{
    // Completely replace current state with the saved data.
    ZoneNullriftLevels.Empty();
    ZonePreviousStages.Empty();

    for (const TPair<FName, float>& Entry : SavedLevels)
    {
        const float ClampedLevel = FMath::Clamp(Entry.Value, 0.0f, ValdruunConstants::NullriftStage4Threshold);
        ZoneNullriftLevels.Add(Entry.Key, ClampedLevel);
        ZonePreviousStages.Add(Entry.Key, LevelToStage(ClampedLevel));
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVLeyLineSubsystem: Restored Nullrift data for %d zone(s) from save."),
        ZoneNullriftLevels.Num());
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

EVNullriftStage UVLeyLineSubsystem::LevelToStage(float Level) const
{
    // Map the normalized float to the appropriate stage enum.
    // Thresholds are defined in VGameConstants.h  -  no magic numbers here.
    if (FMath::IsNearlyEqual(Level, ValdruunConstants::NullriftStage4Threshold))
    {
        return EVNullriftStage::Stage4;
    }
    if (Level >= ValdruunConstants::NullriftStage3Threshold)
    {
        return EVNullriftStage::Stage3;
    }
    if (Level >= ValdruunConstants::NullriftStage2Threshold)
    {
        return EVNullriftStage::Stage2;
    }
    if (Level >= ValdruunConstants::NullriftStage1Threshold)
    {
        return EVNullriftStage::Stage1;
    }
    return EVNullriftStage::Clean;
}

void UVLeyLineSubsystem::ApplyLevelChange(FName ZoneID, float NewLevel)
{
    // Store or update the level in the map.
    ZoneNullriftLevels.FindOrAdd(ZoneID) = NewLevel;

    // Check whether this change crossed a stage boundary.
    EVNullriftStage* PrevStagePtr   = ZonePreviousStages.Find(ZoneID);
    const EVNullriftStage NewStage  = LevelToStage(NewLevel);
    const EVNullriftStage PrevStage = PrevStagePtr ? *PrevStagePtr : EVNullriftStage::Clean;

    // Update the stored previous stage.
    ZonePreviousStages.FindOrAdd(ZoneID) = NewStage;

    // Only broadcast if the stage actually changed  -  this avoids spamming
    // the delegate on every fractional level update within a stage.
    if (NewStage != PrevStage)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVLeyLineSubsystem: Zone '%s' crossed to Stage %d (level %.3f). "
                 "Broadcasting OnNullriftLevelChanged."),
            *ZoneID.ToString(),
            static_cast<int32>(NewStage),
            NewLevel);

        OnNullriftLevelChanged.Broadcast(ZoneID, NewLevel, NewStage);
    }
}
