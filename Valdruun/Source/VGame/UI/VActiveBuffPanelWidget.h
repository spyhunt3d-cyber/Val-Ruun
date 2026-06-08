#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../VTypes.h"
#include "VActiveBuffPanelWidget.generated.h"

class AVBaseCharacter;
class UVStatusEffectManager;


/**
 * Display data for one active status-effect row in the debuff section.
 * VActiveBuffPanelWidget builds one of these per active effect and passes
 * the full array to Blueprint.
 *
 * Phase 70.
 */
USTRUCT(BlueprintType)
struct FVStatusEffectDisplayEntry
{
    GENERATED_BODY()

    /** Which status effect this entry represents. */
    UPROPERTY(BlueprintReadOnly, Category = "Status Display")
    EVStatusEffect EffectType = EVStatusEffect::None;

    /** Localized display name: "Bleed", "Slow", "Nullrift Corruption", etc. */
    UPROPERTY(BlueprintReadOnly, Category = "Status Display")
    FText EffectName;

    /**
     * How many turns remain before this effect expires.
     * 0 = permanent (NullriftStack) or until cleansed.
     * Blueprint shows a turn counter badge when > 0.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Display")
    int32 TurnsRemaining = 0;

    /**
     * Stack count — only meaningful for NullriftStack (1–5).
     * Always 0 for all other effects.
     * Blueprint renders a 0–5 fill bar for this field.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Display")
    int32 StackCount = 0;

    /**
     * True if this entry is a NullriftStack.
     * Blueprint switches the entire row display mode: bar instead of timer.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Display")
    bool bIsNullriftStack = false;

    /**
     * True when the stack/severity of this effect warrants a warning.
     * Set on NullriftStack when StackCount >= 3 (approaching full corruption).
     * Blueprint applies warning coloring (deep amber → red at 5 stacks).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Display")
    bool bIsWarning = false;

    /**
     * True when this effect represents full Nullrift Corruption (5 stacks).
     * Blueprint overlays a "FULLY CORRUPTED" label and crimson border.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Display")
    bool bIsFullyCorrupted = false;

    /**
     * Name of the item or skill that can clear this effect.
     * Empty if the effect must expire naturally.
     *
     * Known clearing items (GDD § 3.6):
     *   NullriftStack → "Nullward Tonic"
     *   Bleed         → "Wound Serum"
     *   Poison        → "Antidote Vial"
     *   Burn          → "Aqua Compress"
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Display")
    FText ClearingItemName;

    /**
     * Tint color for this row's icon and name text.
     * NullriftStack: scales from amber (#D4A017) at 1 stack → crimson (#8B0000) at 5.
     * All other debuffs: a fixed red/purple per effect category.
     * Blueprint applies this as a text tint or icon color parameter.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Status Display")
    FLinearColor RowColor = FLinearColor(1.0f, 0.3f, 0.2f, 1.0f);
};


/**
 * Display data for one active buff row in the positive-buff section.
 * Populated by VActiveBuffPanelWidget::RefreshBuffPanel() (Phase 98),
 * which iterates VBuffStackManager::ActiveBuffs and filters for bIsDebuff == false.
 * Blueprint receives this via OnBuffPanelDataReady.
 */
USTRUCT(BlueprintType)
struct FVActiveBuffEntry
{
    GENERATED_BODY()

    /** Display name of the buff (e.g. "Primal Surge", "Bloodrite Ward"). */
    UPROPERTY(BlueprintReadOnly, Category = "Buff Display")
    FText BuffName;

    /**
     * Turns remaining before the buff expires.
     * 0 = permanent passive (e.g. racial bonuses shown as info rows).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buff Display")
    int32 TurnsRemaining = 0;

    /**
     * Which character or skill applied this buff (display name).
     * "Passive" for racial bonuses. Companion name for ally buffs.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Buff Display")
    FText SourceName;

    /** Tint color: green (#4AE556) for standard buffs, amber for racial passives. */
    UPROPERTY(BlueprintReadOnly, Category = "Buff Display")
    FLinearColor RowColor = FLinearColor(0.4f, 0.9f, 0.5f, 1.0f);
};


/**
 * UVActiveBuffPanelWidget
 *
 * Tab 4 content panel in VCharacterPageWidget — shows all active positive buffs
 * and all active debuffs/status effects on a character.
 *
 * TWO SECTIONS:
 *   Top:    Active Buffs — positive effects (racial passives, skill buffs)
 *           Phase TODO: VBuffStackManager does not yet exist. The buff section
 *           will be empty until that system is implemented. Blueprint should
 *           show "No active buffs" when the array is empty.
 *   Bottom: Active Debuffs / Status Effects — all 14 EVStatusEffect types.
 *
 * NULLRIFT SPECIAL TREATMENT:
 *   NullriftStack is the only stacking effect (1–5 stacks).
 *   It is displayed with a 0/5 fill bar rather than a timer.
 *   3+ stacks: amber warning color.
 *   5 stacks: crimson "FULLY CORRUPTED" overlay.
 *
 * CLEARING ITEMS:
 *   Certain effects show the name of the item that clears them so the
 *   player knows what to use from inventory (GDD § 3.6).
 *
 * Phase 70.
 */
UCLASS(Abstract)
class VGAME_API UVActiveBuffPanelWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate both buff and debuff sections for a character.
     * Call when the character page tab opens or when status effects change.
     *
     * @param Character  The character to display. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Buff Panel")
    void PopulateForCharacter(AVBaseCharacter* Character);

    /**
     * Refresh both sections from the cached character.
     * Call after a buff/debuff change while the panel is open (e.g. after
     * a turn ends and VStatusEffectManager ticks effects).
     * No-op if PopulateForCharacter was never called.
     */
    UFUNCTION(BlueprintCallable, Category = "Buff Panel")
    void RefreshFromCharacter();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the character currently has at least one active status effect.
     * Blueprint uses this to decide whether to show a "No effects active" placeholder.
     */
    UFUNCTION(BlueprintPure, Category = "Buff Panel")
    bool HasAnyActiveEffects() const;

    /**
     * Returns the current Nullrift stack count (0–5).
     * Blueprint binds this to the Nullrift bar fill directly.
     */
    UFUNCTION(BlueprintPure, Category = "Buff Panel")
    int32 GetNullriftStacks() const;

    /**
     * Returns the maximum Nullrift stacks (always 5 per GDD § 3.6).
     * Used by Blueprint as the bar's max value.
     */
    UFUNCTION(BlueprintPure, Category = "Buff Panel")
    int32 GetNullriftMaxStacks() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after PopulateForCharacter() or RefreshFromCharacter() completes.
     * Blueprint creates one row widget per entry in each array.
     *
     * @param Buffs    Active positive buffs (may be empty — Phase TODO).
     * @param Debuffs  Active status effects, one entry per effect type active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Buff Panel")
    void OnBuffPanelDataReady(const TArray<FVActiveBuffEntry>& Buffs,
                              const TArray<FVStatusEffectDisplayEntry>& Debuffs);

    /**
     * Fires when NullriftStack data is ready.
     * Called separately from OnBuffPanelDataReady so Blueprint can
     * update the dedicated Nullrift bar without rebuilding the full list.
     *
     * @param CurrentStacks    Active stack count (0–5).
     * @param MaxStacks        Always 5.
     * @param bIsWarning       True when CurrentStacks >= 3.
     * @param bIsFullyCorrupted True when CurrentStacks == 5.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Buff Panel")
    void OnNullriftDataReady(int32 CurrentStacks, int32 MaxStacks,
                             bool bIsWarning, bool bIsFullyCorrupted);


private:

    /** Cached character — used for RefreshFromCharacter(). */
    UPROPERTY()
    TWeakObjectPtr<AVBaseCharacter> CachedCharacter;

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build the display entries for all active status effects on the character.
     * Iterates VStatusEffectManager::ActiveEffects, skips None entries, and
     * converts each to an FVStatusEffectDisplayEntry with the right color,
     * name, clearing item, and Nullrift fields.
     */
    TArray<FVStatusEffectDisplayEntry> BuildDebuffEntries(
        const UVStatusEffectManager* SEM) const;

    /**
     * Returns the localized display name for a status effect type.
     * e.g. EVStatusEffect::Bleed → "Bleed", EVStatusEffect::NullriftStack → "Nullrift Corruption"
     */
    static FText GetEffectDisplayName(EVStatusEffect Effect);

    /**
     * Returns the name of the item that clears this effect, or an empty FText
     * if the effect cannot be manually cleared (must expire by timer).
     *
     * Based on GDD § 3.6:
     *   NullriftStack → "Nullward Tonic"
     *   Bleed         → "Wound Serum"
     *   Poison        → "Antidote Vial"
     *   Burn          → "Aqua Compress"
     *   Frozen        → "Ember Salve"
     */
    static FText GetClearingItemName(EVStatusEffect Effect);

    /**
     * Returns the color tint for a status effect row icon and label.
     * NullriftStack color scales with stack count (1=amber → 5=crimson).
     * Other effects use a fixed color per damage type.
     *
     * @param Effect      The effect type.
     * @param StackCount  Stack count (only meaningful for NullriftStack).
     */
    static FLinearColor GetEffectRowColor(EVStatusEffect Effect, int32 StackCount);

    /**
     * Returns the max Nullrift stacks (NullriftMaxStacks constant).
     * Centralizes the constant access in one place.
     */
    static int32 GetMaxNullriftStacks();
};
