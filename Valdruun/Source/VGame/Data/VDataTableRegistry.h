#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/DataTable.h"
#include "VDataTableRegistry.generated.h"


// =============================================================================
// ROW STRUCTS — one per DataTable
//
// Each USTRUCT is the typed row definition for a UDataTable asset.
// Blueprint subclass of UVDataTableRegistry assigns the actual table assets
// via EditDefaultsOnly UPROPERTYs (see bottom of this file).
//
// Row naming conventions:
//   DT_XPCurve:          row names = "Level_1", "Level_2" … "Level_30" / "Level_50"
//   DT_GoldMultiplier:   row names = "WovenPath", "Unveiled", "Nullborn"
//   DT_ShopPrice:        row names = "WovenPath", "Unveiled", "Nullborn"
// =============================================================================

/**
 * FVXPCurveRow
 *
 * One row per character level in DT_XPCurve.
 * XPToNextLevel is the amount of XP required to advance FROM this level
 * to the next (e.g. Level 1 row contains XP needed to reach Level 2).
 *
 * Row name format: "Level_1", "Level_2", ... "Level_30" (standard cap),
 *                   continuing to "Level_50" in New Game Plus runs.
 *
 * Used by VExperienceManager to get the XP threshold for level-up checks.
 */
USTRUCT(BlueprintType)
struct VGAME_API FVXPCurveRow : public FTableRowBase
{
    GENERATED_BODY()

    /**
     * XP needed to advance from the current level to the next level.
     * 0 at the maximum level (30/50) — no further advancement possible.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "XP Curve")
    int32 XPToNextLevel = 0;

    /**
     * Cumulative XP total at the start of this level.
     * Useful for progress bars that show lifetime XP alongside current-level XP.
     * Optional — can remain 0 if Brenden does not want to track cumulative XP.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "XP Curve")
    int32 CumulativeXP = 0;
};


/**
 * FVGoldMultiplierRow
 *
 * Per-difficulty gold drop multiplier used by VLootManager when rolling enemy gold.
 * Row names: "WovenPath", "Unveiled", "Nullborn"
 *
 * Note: The GDD specifies a flat 1.0× multiplier for all difficulties on gold.
 * This table exists so Brenden can tune it in the editor without recompiling.
 * Defaults to 1.0 for all difficulties if the table is not assigned.
 */
USTRUCT(BlueprintType)
struct VGAME_API FVGoldMultiplierRow : public FTableRowBase
{
    GENERATED_BODY()

    /**
     * Multiplier applied to the base gold drop for this difficulty.
     * 1.0 = no change. 1.2 = 20% more gold. 0.8 = 20% less gold.
     * Applied multiplicatively on top of enemy-specific gold ranges.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Economy")
    float GoldMultiplier = 1.0f;
};


/**
 * FVShopPriceRow
 *
 * Per-difficulty shop price multiplier used by VShopWidget when displaying prices.
 * Row names: "WovenPath", "Unveiled", "Nullborn"
 *
 * Allows shop prices to be tuned per difficulty without touching shop data assets.
 * Defaults to 1.0 for all difficulties if the table is not assigned.
 */
USTRUCT(BlueprintType)
struct VGAME_API FVShopPriceRow : public FTableRowBase
{
    GENERATED_BODY()

    /**
     * Multiplier applied to the base item price for this difficulty.
     * 1.0 = no change. 0.9 = 10% cheaper (Woven Path perk). 1.1 = 10% more expensive.
     * Applied when displaying and confirming purchases in VShopWidget.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Economy")
    float PriceMultiplier = 1.0f;
};


// =============================================================================
// VDataTableRegistry SUBSYSTEM
// =============================================================================

/**
 * UVDataTableRegistry
 *
 * A GameInstance subsystem that centralizes all UDataTable access in the project.
 * This is separate from VDataRegistry (Phase 48), which handles UDataAsset-based
 * definitions (items, weapons, skills, enemies). VDataTableRegistry is for
 * RUNTIME-TUNABLE BALANCE DATA that designers need to tweak between builds:
 *   • XP curves — how much XP each level requires
 *   • Gold drop multipliers — per-difficulty gold tuning
 *   • Shop price multipliers — per-difficulty price tuning
 *
 * WHY DATATABLE INSTEAD OF DATAASSET?
 * ─────────────────────────────────────
 * DataAssets are great for structured definitions (what IS an item, what IS a skill).
 * DataTables are better for balance sheets (how MUCH XP, how MANY gold) because:
 *   1. The editor shows them as a spreadsheet — easy for designers to scan/edit
 *   2. Multiple rows in one asset — one table for all 30 levels vs 30 DataAssets
 *   3. CSV import/export for bulk edits in external tools
 *
 * USAGE:
 * ───────
 * From any gameplay code with a world context:
 *   int32 XP = GI->GetSubsystem<UVDataTableRegistry>()->GetXPForLevel(CurrentLevel);
 *   float Mult = GI->GetSubsystem<UVDataTableRegistry>()->GetGoldMultiplier(Difficulty);
 *
 * Blueprint subclass assigns the actual DataTable assets via EditDefaultsOnly fields.
 * All getters return safe fallback values (0 / 1.0) when tables are unassigned.
 *
 * BLUEPRINT SETUP:
 * ─────────────────
 * Create BP_VDataTableRegistry (child of UVDataTableRegistry).
 * In the defaults panel, assign:
 *   • XPCurveTable       → DT_XPCurve
 *   • GoldMultiplierTable → DT_GoldMultiplier
 *   • ShopPriceTable     → DT_ShopPrice
 * Create the three DataTable assets in Content/Data/ with the row structs above.
 *
 * Phase 65 — Settings & DataTable Integration.
 */
UCLASS()
class VGAME_API UVDataTableRegistry : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Validates that all expected tables are assigned.
     * Logs a Warning for each null table so designers know what to wire up.
     * The subsystem still functions with partial assignment — unassigned tables
     * return safe defaults.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // DATATABLE ASSETS (assign in Blueprint subclass defaults)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The XP curve table. Row struct: FVXPCurveRow.
     * Row names: "Level_1" through "Level_50".
     * VExperienceManager calls GetXPForLevel() here instead of hardcoding values.
     * Create as: DT_XPCurve in Content/Data/Balance/.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DataTables")
    TObjectPtr<UDataTable> XPCurveTable;

    /**
     * Per-difficulty gold drop multipliers. Row struct: FVGoldMultiplierRow.
     * Row names: "WovenPath", "Unveiled", "Nullborn".
     * VLootManager calls GetGoldMultiplier() to scale enemy gold drops.
     * Create as: DT_GoldMultiplier in Content/Data/Balance/.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DataTables")
    TObjectPtr<UDataTable> GoldMultiplierTable;

    /**
     * Per-difficulty shop price multipliers. Row struct: FVShopPriceRow.
     * Row names: "WovenPath", "Unveiled", "Nullborn".
     * VShopWidget calls GetShopPriceMultiplier() when displaying item prices.
     * Create as: DT_ShopPrice in Content/Data/Balance/.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DataTables")
    TObjectPtr<UDataTable> ShopPriceTable;


    // ─────────────────────────────────────────────────────────────────────
    // TYPED GETTERS — XP Curve
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the XP required to level up FROM the given level.
     * For example, GetXPForLevel(5) returns the XP needed to go from Lv5 → Lv6.
     * Returns 0 if the table is unassigned, the level is out of range,
     * or the level equals the current cap (no further advancement).
     *
     * @param Level  The current character level (1-based).
     */
    UFUNCTION(BlueprintPure, Category = "XP Curve")
    int32 GetXPForLevel(int32 Level) const;

    /**
     * Returns the cumulative XP total at the start of the given level.
     * Useful for character page progress bars that show total XP earned.
     * Returns 0 if the table is unassigned or the row is missing.
     *
     * @param Level  The current character level (1-based).
     */
    UFUNCTION(BlueprintPure, Category = "XP Curve")
    int32 GetCumulativeXPAtLevel(int32 Level) const;

    /**
     * Returns the full XP curve row for the given level.
     * Returns a default-constructed FVXPCurveRow (all zeros) on failure.
     *
     * @param Level   The current character level (1-based).
     * @param OutRow  Filled with the row data if found.
     * @return        True if the row was found and OutRow is valid.
     */
    UFUNCTION(BlueprintCallable, Category = "XP Curve")
    bool GetXPCurveRow(int32 Level, FVXPCurveRow& OutRow) const;


    // ─────────────────────────────────────────────────────────────────────
    // TYPED GETTERS — Economy
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the gold drop multiplier for the given difficulty.
     * Returns 1.0 (no change) if the table is unassigned or the row is missing.
     * VLootManager multiplies the rolled gold amount by this value.
     *
     * @param Difficulty  Current game difficulty (from VDifficultySubsystem).
     */
    UFUNCTION(BlueprintPure, Category = "Economy")
    float GetGoldMultiplier(EVDifficulty Difficulty) const;

    /**
     * Returns the shop price multiplier for the given difficulty.
     * Returns 1.0 (no change) if the table is unassigned or the row is missing.
     * VShopWidget multiplies item base prices by this value before display.
     *
     * @param Difficulty  Current game difficulty (from VDifficultySubsystem).
     */
    UFUNCTION(BlueprintPure, Category = "Economy")
    float GetShopPriceMultiplier(EVDifficulty Difficulty) const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Converts a character level (int32) to the row name used in DT_XPCurve.
     * Format: "Level_1", "Level_2", ... "Level_30", "Level_50".
     *
     * @param Level  The character level (1-based).
     * @return       The DataTable row name for that level.
     */
    static FName LevelToRowName(int32 Level);

    /**
     * Converts a difficulty enum value to the row name used in difficulty tables.
     * WovenPath → "WovenPath", Unveiled → "Unveiled", Nullborn → "Nullborn".
     *
     * @param Difficulty  The difficulty enum value.
     * @return            The DataTable row name for that difficulty.
     */
    static FName DifficultyToRowName(EVDifficulty Difficulty);
};
