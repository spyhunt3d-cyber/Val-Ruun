#include "VDataTableRegistry.h"

#include "VTypes.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVDataTableRegistry::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Validate all expected tables and warn the designer about any that are missing.
    // The subsystem still works with null tables — all getters return safe defaults.
    // These warnings appear in the output log when Play is pressed in the editor.

    if (!IsValid(XPCurveTable))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VDataTableRegistry: XPCurveTable is not assigned. ")
               TEXT("VExperienceManager will use hardcoded XP thresholds. ")
               TEXT("Assign DT_XPCurve to BP_VDataTableRegistry in the Content Browser."));
    }
    else
    {
        UE_LOG(LogTemp, Log,
               TEXT("VDataTableRegistry: XPCurveTable loaded (%d rows)."),
               XPCurveTable->GetRowMap().Num());
    }

    if (!IsValid(GoldMultiplierTable))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VDataTableRegistry: GoldMultiplierTable is not assigned. ")
               TEXT("Gold drop multiplier defaults to 1.0 for all difficulties. ")
               TEXT("Assign DT_GoldMultiplier to BP_VDataTableRegistry."));
    }
    else
    {
        UE_LOG(LogTemp, Log,
               TEXT("VDataTableRegistry: GoldMultiplierTable loaded (%d rows)."),
               GoldMultiplierTable->GetRowMap().Num());
    }

    if (!IsValid(ShopPriceTable))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VDataTableRegistry: ShopPriceTable is not assigned. ")
               TEXT("Shop price multiplier defaults to 1.0 for all difficulties. ")
               TEXT("Assign DT_ShopPrice to BP_VDataTableRegistry."));
    }
    else
    {
        UE_LOG(LogTemp, Log,
               TEXT("VDataTableRegistry: ShopPriceTable loaded (%d rows)."),
               ShopPriceTable->GetRowMap().Num());
    }
}


// =============================================================================
// XP CURVE GETTERS
// =============================================================================

int32 UVDataTableRegistry::GetXPForLevel(int32 Level) const
{
    // Delegate to GetXPCurveRow for the actual lookup.
    FVXPCurveRow Row;
    if (GetXPCurveRow(Level, Row))
    {
        return Row.XPToNextLevel;
    }

    // Fallback: return 0 so callers treat it as "no further advancement".
    // VExperienceManager should guard against 0 by checking the level cap separately.
    return 0;
}

int32 UVDataTableRegistry::GetCumulativeXPAtLevel(int32 Level) const
{
    FVXPCurveRow Row;
    if (GetXPCurveRow(Level, Row))
    {
        return Row.CumulativeXP;
    }
    return 0;
}

bool UVDataTableRegistry::GetXPCurveRow(int32 Level, FVXPCurveRow& OutRow) const
{
    if (!IsValid(XPCurveTable))
    {
        // Table not assigned in the Blueprint subclass — warn once at Verbose level
        // (not Warning, to avoid log spam in builds where the table is intentionally absent).
        UE_LOG(LogTemp, VeryVerbose,
               TEXT("VDataTableRegistry::GetXPCurveRow: XPCurveTable not assigned."));
        return false;
    }

    // Build the row name from the level integer: Level_1, Level_2, etc.
    const FName RowName = LevelToRowName(Level);

    // FindRow<T> returns null if the row name does not exist in the table.
    // The static context string is shown in editor error dialogs — keep it meaningful.
    const FVXPCurveRow* FoundRow = XPCurveTable->FindRow<FVXPCurveRow>(
        RowName, TEXT("VDataTableRegistry::GetXPCurveRow"), /* bWarnIfRowMissing= */ false);

    if (!FoundRow)
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VDataTableRegistry: XPCurve row '%s' not found in DT_XPCurve. Is the table populated up to Level %d?"),
               *RowName.ToString(), Level);
        return false;
    }

    OutRow = *FoundRow;
    return true;
}


// =============================================================================
// ECONOMY GETTERS
// =============================================================================

float UVDataTableRegistry::GetGoldMultiplier(EVDifficulty Difficulty) const
{
    if (!IsValid(GoldMultiplierTable))
    {
        // No table assigned — 1.0 means "no change to base gold rolls".
        return 1.0f;
    }

    const FName RowName = DifficultyToRowName(Difficulty);

    const FVGoldMultiplierRow* FoundRow = GoldMultiplierTable->FindRow<FVGoldMultiplierRow>(
        RowName, TEXT("VDataTableRegistry::GetGoldMultiplier"), /* bWarnIfRowMissing= */ false);

    if (!FoundRow)
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VDataTableRegistry: GoldMultiplier row '%s' not found. Defaulting to 1.0."),
               *RowName.ToString());
        return 1.0f;
    }

    return FoundRow->GoldMultiplier;
}

float UVDataTableRegistry::GetShopPriceMultiplier(EVDifficulty Difficulty) const
{
    if (!IsValid(ShopPriceTable))
    {
        // No table assigned — 1.0 means "no change to base item prices".
        return 1.0f;
    }

    const FName RowName = DifficultyToRowName(Difficulty);

    const FVShopPriceRow* FoundRow = ShopPriceTable->FindRow<FVShopPriceRow>(
        RowName, TEXT("VDataTableRegistry::GetShopPriceMultiplier"), /* bWarnIfRowMissing= */ false);

    if (!FoundRow)
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VDataTableRegistry: ShopPrice row '%s' not found. Defaulting to 1.0."),
               *RowName.ToString());
        return 1.0f;
    }

    return FoundRow->PriceMultiplier;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

// static
FName UVDataTableRegistry::LevelToRowName(int32 Level)
{
    // Builds "Level_1", "Level_2", ..., "Level_30", "Level_50".
    // Using FString::Printf ensures consistent formatting across the entire curve.
    return FName(*FString::Printf(TEXT("Level_%d"), Level));
}

// static
FName UVDataTableRegistry::DifficultyToRowName(EVDifficulty Difficulty)
{
    // Row names match the display names of the EVDifficulty enum values.
    // Designers should use these exact names as row names in DT_GoldMultiplier
    // and DT_ShopPrice: "WovenPath", "Unveiled", "Nullborn".
    switch (Difficulty)
    {
        case EVDifficulty::WovenPath:  return FName("WovenPath");
        case EVDifficulty::Unveiled:   return FName("Unveiled");
        case EVDifficulty::Nullborn:   return FName("Nullborn");
        default:
            UE_LOG(LogTemp, Warning,
                   TEXT("VDataTableRegistry: Unknown difficulty enum value. Defaulting to 'Unveiled' row."));
            return FName("Unveiled");
    }
}
