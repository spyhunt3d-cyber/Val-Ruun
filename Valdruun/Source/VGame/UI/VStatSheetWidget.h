#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../VTypes.h"
#include "VStatBreakdownWidget.h"
#include "VStatSheetWidget.generated.h"

class AVBaseCharacter;
class UVClassBase;
class UVHalfRaceComponent;

/**
 * Display data for one stat row in the stat sheet.
 * VStatSheetWidget builds one of these per stat and fires them to Blueprint.
 *
 * Phase 70.
 */
USTRUCT(BlueprintType)
struct FVStatRowData
{
    GENERATED_BODY()

    /** Which stat this row represents. */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Row")
    EVCharacterStatID StatID = EVCharacterStatID::None;

    /** Short display name: "HP", "ATK", etc. */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Row")
    FText StatName;

    /**
     * The final modified stat value (from GetStatWithModifiers).
     * This is what Blueprint shows as the bold headline number.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Row")
    float FinalValue = 0.0f;

    /**
     * Normalized fill level for the stat bar (0.0–1.0).
     * Computed as FinalValue / ExpectedMaxAtLevel30.
     * The "expected max" is the S-tier growth ceiling so the bar
     * shows the character's position relative to their theoretical best.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Row")
    float BarFillNormalized = 0.0f;

    /**
     * The growth grade for this stat on the character's class (S/A/B/C/D).
     * Blueprint shows this as a letter badge next to the stat bar so the
     * player can see which stats their class favors.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Stat Row")
    EVStatGrowthGrade GrowthGrade = EVStatGrowthGrade::C;
};


/**
 * UVStatSheetWidget
 *
 * The left panel in Tab 1 of VCharacterPageWidget.
 * Shows all 7 stats (HP, MP, ATK, DEF, SPD, MAG, RES) with a progress bar
 * and growth grade per stat. Tapping a stat row expands VStatBreakdownWidget.
 *
 * Also shows the protagonist's half-race passive status (primary always active,
 * secondary shows "Awakens at Level 15" if not yet unlocked).
 *
 * Phase 70.
 */
UCLASS(Abstract)
class VALDRUUN_API UVStatSheetWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the stat sheet for a specific character.
     * Call once when the character page opens, and again if stats change.
     *
     * @param Character   The character to display. Must not be null.
     * @param InClassBase The character's class DataAsset (for growth grades).
     *                    Null = all growth grades shown as B (unknown).
     */
    UFUNCTION(BlueprintCallable, Category = "Stat Sheet")
    void PopulateForCharacter(AVBaseCharacter* Character, UVClassBase* InClassBase);

    /**
     * Refresh stat values from the current character state.
     * Call this after a level-up or equipment change while the page is open.
     * Cheaper than PopulateForCharacter() — reuses the cached character and class.
     */
    UFUNCTION(BlueprintCallable, Category = "Stat Sheet")
    void RefreshStats();

    /**
     * Handle the player tapping a stat row to expand the breakdown panel.
     * If the same stat is tapped again, the breakdown collapses.
     *
     * @param StatID  The stat that was tapped.
     */
    UFUNCTION(BlueprintCallable, Category = "Stat Sheet")
    void HandleStatRowTapped(EVCharacterStatID StatID);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the stat that is currently expanded in the breakdown panel.
     * EVCharacterStatID::None if no breakdown is shown.
     * Blueprint uses this to highlight the active row.
     */
    UFUNCTION(BlueprintPure, Category = "Stat Sheet")
    EVCharacterStatID GetExpandedStat() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after PopulateForCharacter() or RefreshStats() finishes building
     * all 7 stat rows. Blueprint creates one stat row widget per entry.
     *
     * @param StatRows  All 7 stat rows in display order (HP, MP, ATK, DEF, SPD, MAG, RES).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Stat Sheet")
    void OnStatRowsReady(const TArray<FVStatRowData>& StatRows);

    /**
     * Fires when the player taps a stat row and the breakdown should expand.
     * Blueprint animates the VStatBreakdownWidget panel open and calls
     * BreakdownWidget->PopulateForStat(CachedCharacter, StatID).
     *
     * @param StatID  The stat to expand the breakdown for.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Stat Sheet")
    void OnBreakdownRequested(EVCharacterStatID StatID);

    /**
     * Fires when the same stat is tapped again and the breakdown should collapse.
     * Blueprint calls BreakdownWidget->Collapse() and plays the close animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Stat Sheet")
    void OnBreakdownDismissed();

    /**
     * Fires with the protagonist's racial passive data so Blueprint can show
     * the "Primary Passive: Active" and "Secondary Passive: Unlocks at Lv15"
     * indicators below the stat rows.
     *
     * Only fires if the character has a UVHalfRaceComponent (protagonist only).
     *
     * @param PrimaryRace         The primary race (always active after creation).
     * @param SecondaryRace       The half-race chosen at creation.
     * @param bSecondaryActive    True if the secondary passive has activated (Lv15+).
     * @param bHasHalfRaceComp    False for companions — Blueprint hides the passive section.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Stat Sheet")
    void OnRacialPassiveDataReady(EVRaceType PrimaryRace,
                                  EVHalfRaceType SecondaryRace,
                                  bool bSecondaryActive,
                                  bool bHasHalfRaceComp);


private:

    /** Cached character for RefreshStats() calls. */
    UPROPERTY()
    TWeakObjectPtr<AVBaseCharacter> CachedCharacter;

    /** Cached class base for growth grade display. Null = show unknown grades. */
    UPROPERTY()
    TObjectPtr<UVClassBase> CachedClassBase;

    /** Which stat currently has the breakdown expanded (None = collapsed). */
    UPROPERTY()
    EVCharacterStatID ExpandedStatID = EVCharacterStatID::None;

    /**
     * Build the FVStatRowData for one stat.
     *
     * @param Character  The character to read stats from.
     * @param StatID     Which stat to build the row for.
     * @param ClassBase  The class DataAsset for growth grade lookup (may be null).
     * @return           Populated FVStatRowData ready for Blueprint.
     */
    static FVStatRowData BuildStatRow(AVBaseCharacter* Character,
                                       EVCharacterStatID StatID,
                                       UVClassBase* ClassBase);

    /**
     * Returns the S-tier growth ceiling value at Level 30 for the given stat.
     * Used to compute the normalized bar fill.
     * Formula: BaseStartValue + (S-grade growth × LevelCapStandard).
     */
    static float GetSGradeCeilingAtCap(EVCharacterStatID StatID);

    /**
     * Returns the growth grade for a stat from a class's StatGrowthProfile.
     * Returns EVStatGrowthGrade::B (average) if ClassBase is null.
     */
    static EVStatGrowthGrade GetGrowthGradeForStat(EVCharacterStatID StatID,
                                                     UVClassBase* ClassBase);
};
