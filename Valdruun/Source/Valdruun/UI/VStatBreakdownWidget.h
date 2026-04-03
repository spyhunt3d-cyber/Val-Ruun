#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../VTypes.h"
#include "VStatBreakdownWidget.generated.h"

class AVBaseCharacter;
class UVInventoryComponent;
class UVHalfRaceComponent;
class UVClassBase;

/**
 * One line in the stat breakdown calculation display.
 * VStatBreakdownWidget passes an array of these to Blueprint so it can render
 * each row of the breakdown (Base, Equipment, Buff, Mastery, Difficulty).
 *
 * Phase 70.
 */
USTRUCT(BlueprintType)
struct FVStatBreakdownLine
{
    GENERATED_BODY()

    /** Label shown in the left column, e.g. "Base Value", "Equipment Bonus", "Buff +15%". */
    UPROPERTY(BlueprintReadOnly, Category = "Breakdown")
    FText Label;

    /**
     * The numeric value for this line (may be negative for penalties).
     * Blueprint formats this as "+12" (bonuses) or "-8" (penalties) or "×1.5" (multipliers).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Breakdown")
    float Value = 0.0f;

    /**
     * True if this line is a multiplier (×) rather than an additive value (+).
     * Blueprint switches the format string based on this flag.
     * Example: difficulty modifier on party HP is a multiplier, not a flat add.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Breakdown")
    bool bIsMultiplier = false;

    /**
     * Color code for the text:
     *   - White:  base value (neutral)
     *   - Green:  bonuses (positive additive)
     *   - Red:    penalties (negative additive or multiplier < 1.0)
     *   - Amber:  multipliers (×) that are ≥ 1.0 (e.g. Class Mastery +15%)
     */
    UPROPERTY(BlueprintReadOnly, Category = "Breakdown")
    FLinearColor RowColor = FLinearColor::White;
};


/**
 * UVStatBreakdownWidget
 *
 * An expandable sub-panel within Tab 1 of VCharacterPageWidget.
 * Shows the player exactly how one stat's final value is computed.
 *
 * EXPANDED VIEW FOR ONE STAT:
 *   Base (class growth at current level):         +XX
 *   Equipment bonus (weapon ATK/DEF, etc.):       +XX
 *   Racial modifier (VHalfRaceComponent):         +XX
 *   Class Mastery (if Lv20+, +15% primary stat):  +XX%   [amber]
 *   Full Mastery (if Lv30+ and stat chosen):      +XX    [amber]
 *   Active buff modifier (Phase X TODO: VBuffStackManager):  +XX%
 *   Active debuff modifier (VStatusEffectManager):          -XX%
 *   Difficulty modifier (party HP only):                    ×X.X
 *   ──────────────────────────────────────────────────────────
 *   Final value:                                            XXX
 *
 * COLLAPSED: shows only the stat name and final value.
 * The user taps a stat row in VStatSheetWidget to expand/collapse this panel.
 *
 * Phase 70.
 */
UCLASS(Abstract)
class VALDRUUN_API UVStatBreakdownWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the breakdown panel for one specific stat.
     * Call this whenever the player taps a different stat row in VStatSheetWidget,
     * or when the character's stats change.
     *
     * This function builds the BreakdownLines array and fires OnBreakdownReady
     * so Blueprint can render each row.
     *
     * @param Character  The character whose stats are being shown. Must not be null.
     * @param StatID     Which of the 7 stats to break down.
     */
    UFUNCTION(BlueprintCallable, Category = "Stat Breakdown")
    void PopulateForStat(AVBaseCharacter* Character, EVCharacterStatID StatID);

    /**
     * Collapse the breakdown panel (hide it).
     * Called when the player taps the same stat row again or taps another widget.
     */
    UFUNCTION(BlueprintCallable, Category = "Stat Breakdown")
    void Collapse();

    /**
     * Returns the stat currently being shown.
     * VStatSheetWidget reads this to know which row to highlight.
     */
    UFUNCTION(BlueprintPure, Category = "Stat Breakdown")
    EVCharacterStatID GetCurrentStat() const;

    /**
     * True while the breakdown panel is visible (not collapsed).
     */
    UFUNCTION(BlueprintPure, Category = "Stat Breakdown")
    bool IsExpanded() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when PopulateForStat() has computed all breakdown lines.
     * Blueprint creates one row widget per entry in Lines.
     *
     * @param StatName    Display name of the stat (e.g. "ATK").
     * @param FinalValue  The fully-modified stat value shown at the bottom.
     * @param Lines       All breakdown lines to render, in top-to-bottom order.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Stat Breakdown")
    void OnBreakdownReady(const FText& StatName, float FinalValue,
                          const TArray<FVStatBreakdownLine>& Lines);

    /**
     * Fires when Collapse() is called. Blueprint plays the close animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Stat Breakdown")
    void OnBreakdownCollapsed();


private:

    /** The stat currently displayed. EVCharacterStatID::None when collapsed. */
    UPROPERTY()
    EVCharacterStatID CurrentStatID = EVCharacterStatID::None;

    /** True while the panel is visible. */
    bool bExpanded = false;

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the raw base stat value for the given stat from BaseStats.
     * Does NOT apply any modifiers.
     */
    static float GetBaseStatValue(const FVCharacterStats& Stats, EVCharacterStatID StatID);

    /**
     * Returns the display name for a stat ID (e.g. EVCharacterStatID::ATK → "ATK").
     */
    static FText GetStatDisplayName(EVCharacterStatID StatID);

    /**
     * Compute the equipment bonus for the given stat from the character's
     * currently equipped weapons. Reads VInventoryComponent::GetEquippedWeapon().
     *
     * Currently only ATK bonus from weapons is supported — expand as more
     * equipment slots are added in future phases.
     *
     * @param Character  The character to read equipment from.
     * @param StatID     The stat to sum equipment bonuses for.
     * @return           Total flat equipment bonus for this stat.
     */
    static float GetEquipmentBonus(AVBaseCharacter* Character, EVCharacterStatID StatID);

    /**
     * Compute the racial stat modifier applied by UVHalfRaceComponent.
     * Runs a secondary ApplyRacialModifiers pass on a zeroed stat struct and
     * reads the delta for the requested stat.
     *
     * Only valid for the protagonist (who has VHalfRaceComponent). Returns 0 for
     * any character that doesn't carry the component.
     *
     * @param Character  The character to check.
     * @param StatID     The stat to read the racial delta for.
     * @return           Flat racial bonus amount (may be 0.0 if no racial modifier applies).
     */
    static float GetRacialBonus(AVBaseCharacter* Character, EVCharacterStatID StatID);

    /**
     * Helper: append one breakdown line to OutLines with the correct color coding.
     * Green for positive, red for negative, amber for multipliers.
     *
     * @param OutLines     The array to append to.
     * @param Label        Row label text.
     * @param Value        Numeric value for this row.
     * @param bMultiplier  True if this is a × multiplier line.
     */
    static void AppendLine(TArray<FVStatBreakdownLine>& OutLines,
                           const FText& Label, float Value, bool bMultiplier = false);
};
