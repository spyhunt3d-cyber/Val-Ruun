#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VGameConstants.h"  // PostGameStatsWidgetZOrder
#include "VPostGameStatsWidget.generated.h"

// ─────────────────────────────────────────────────────────────────────────────
// Structs
// ─────────────────────────────────────────────────────────────────────────────

/**
 * A single row in the post-game stats screen.
 * Blueprint iterates the array from OnStatsReady to populate the display list.
 */
USTRUCT(BlueprintType)
struct FVStatDisplayRow
{
    GENERATED_BODY()

    /** Localized category header label — e.g. "Combat" or "Economy". */
    UPROPERTY(BlueprintReadOnly, Category = "Post-Game Stats")
    FText CategoryLabel;

    /** Localized stat label — e.g. "Enemies Defeated". */
    UPROPERTY(BlueprintReadOnly, Category = "Post-Game Stats")
    FText StatLabel;

    /** The integer value for this stat. */
    UPROPERTY(BlueprintReadOnly, Category = "Post-Game Stats")
    int32 Value = 0;

    /**
     * Optional name-value for stat rows that reference a named thing
     * (e.g. "Most Used Skill" — "Ashen Surge").
     * Empty when not applicable.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Post-Game Stats")
    FText NameValue;
};


/**
 * UVPostGameStatsWidget
 *
 * UUserWidget (Abstract) that presents end-game lifetime statistics after
 * the credits roll or when accessed from the Extras menu in NG+.
 *
 * STAT SOURCE
 * ────────────
 * All stat values are read from FVPostGameStatsData on FVProtagonistSaveData.
 * VCombatComponent, VCurrencyManager, and VQuestManager increment these counters
 * at runtime; this widget only reads them.
 *
 * SECTION LAYOUT
 * ───────────────
 * Stats are grouped into sections:
 *   1. Combat    — kills, damage, breaks, burst phases, crits
 *   2. Economy   — gold earned, items crafted, most expensive purchase
 *   3. Guild     — quests completed, rank achieved
 *   4. World     — zones visited, waystones used, hours played
 *   5. Story     — decisions made, companion approvals, endings seen
 *
 * Blueprint renders each section with a header row followed by stat rows.
 *
 * Phase 85 — Post-Game Stats Widget
 * GDD reference: § 6 — Extras / Statistics
 */
UCLASS(Abstract)
class VGAME_API UVPostGameStatsWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build and deliver the display row list from save data.
     * Fires OnStatsReady. Called automatically from NativeConstruct.
     */
    UFUNCTION(BlueprintCallable, Category = "Post-Game Stats")
    void RefreshStats();

    /**
     * Returns the total hours played as a formatted text string ("47h 12m").
     * Derived from the HoursPlayed counter on FVPostGameStatsData.
     */
    UFUNCTION(BlueprintPure, Category = "Post-Game Stats")
    FText GetFormattedPlayTime() const;

    /**
     * Returns true if this is a New Game+ completion (player has completed
     * the game at least once and started a new run). Blueprint uses this
     * to show an NG+ ribbon on the stats screen.
     */
    UFUNCTION(BlueprintPure, Category = "Post-Game Stats")
    bool IsNewGamePlus() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the stats list is ready to display.
     * Blueprint populates a scroll list from Rows. Rows are grouped by
     * CategoryLabel; Blueprint should insert a visual separator between groups.
     *
     * @param Rows  All stat rows ordered: Combat, Economy, Guild, World, Story.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Post-Game Stats")
    void OnStatsReady(const TArray<FVStatDisplayRow>& Rows);


private:

    // ─────────────────────────────────────────────────────────────────────
    // HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build the Combat section rows from save data.
     * Appends to OutRows.
     */
    void BuildCombatRows(const struct FVPostGameStatsData& Data,
                         TArray<FVStatDisplayRow>& OutRows) const;

    /**
     * Build the Economy section rows.
     * Appends to OutRows.
     */
    void BuildEconomyRows(const struct FVPostGameStatsData& Data,
                          TArray<FVStatDisplayRow>& OutRows) const;

    /**
     * Build the Guild section rows.
     * Appends to OutRows.
     */
    void BuildGuildRows(const struct FVPostGameStatsData& Data,
                        TArray<FVStatDisplayRow>& OutRows) const;

    /**
     * Build the World section rows.
     * Appends to OutRows.
     */
    void BuildWorldRows(const struct FVPostGameStatsData& Data,
                        TArray<FVStatDisplayRow>& OutRows) const;

    /**
     * Build the Story section rows.
     * Appends to OutRows.
     */
    void BuildStoryRows(const struct FVPostGameStatsData& Data,
                        TArray<FVStatDisplayRow>& OutRows) const;

    /**
     * Convenience factory: creates a simple int-value row.
     *
     * @param Category  Localized section header (pass the same FText for every row
     *                  in the same section so Blueprint can group by it).
     * @param Label     Localized stat label.
     * @param Value     The stat counter value.
     */
    static FVStatDisplayRow MakeRow(FText Category, FText Label, int32 Value);

    /**
     * Convenience factory: creates a named-value row (e.g. "Most Killed Enemy").
     *
     * @param Category   Localized section header.
     * @param Label      Localized stat label.
     * @param Value      Numeric component.
     * @param NameValue  Localized name component.
     */
    static FVStatDisplayRow MakeNamedRow(FText Category, FText Label,
                                         int32 Value, FText NameValue);
};
