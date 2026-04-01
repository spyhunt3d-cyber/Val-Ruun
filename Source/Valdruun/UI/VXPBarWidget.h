#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VXPBarWidget.generated.h"

// Forward declarations
class UTexture2D;


// =============================================================================
// FVCharacterXPData
// =============================================================================

/**
 * FVCharacterXPData
 *
 * Snapshot of a single character's XP state immediately before and immediately
 * after a battle. The battle manager Blueprint populates this by reading each
 * character's XP values before granting combat XP, then again after all enemies
 * are defeated and VExperienceManager has finished processing.
 *
 * StartNormalizedXP and EndNormalizedXP are both in [0.0, 1.0]:
 *   - 0.0 = bar empty (just leveled up)
 *   - 1.0 = bar full (about to level up)
 *
 * When NewLevel > OldLevel, EndNormalizedXP is the fill within the NEW level,
 * not the old one. The animation resets the bar to 0.0 for each level crossed.
 */
USTRUCT(BlueprintType)
struct FVCharacterXPData
{
    GENERATED_BODY()

    /**
     * Internal character ID matching VExperienceManager's registry key.
     * Used by VCombatRewardsWidget to match NotifyXPBarComplete calls to the
     * correct bar group (active vs. benched).
     */
    UPROPERTY(BlueprintReadWrite, Category = "XP Data")
    FName CharacterID;

    /** Display name shown above the XP bar row (e.g. "Keth", "Seriva"). */
    UPROPERTY(BlueprintReadWrite, Category = "XP Data")
    FText CharacterDisplayName;

    /**
     * Portrait texture for the bar row icon slot.
     * Null for the protagonist while still in shadow form (before character creation).
     * Blueprint draws a silhouette placeholder when this is null.
     */
    UPROPERTY(BlueprintReadWrite, Category = "XP Data")
    TObjectPtr<UTexture2D> PortraitTexture = nullptr;

    /** Character level at the start of this battle. */
    UPROPERTY(BlueprintReadWrite, Category = "XP Data")
    int32 OldLevel = 1;

    /**
     * Character level after all combat XP was granted.
     * May equal OldLevel (no level-up) or be greater (one or more level-ups).
     */
    UPROPERTY(BlueprintReadWrite, Category = "XP Data")
    int32 NewLevel = 1;

    /**
     * XP bar fill at battle start, normalized [0.0, 1.0] within OldLevel's band.
     * Snapshot taken BEFORE VExperienceManager granted any XP for this battle.
     */
    UPROPERTY(BlueprintReadWrite, Category = "XP Data")
    float StartNormalizedXP = 0.0f;

    /**
     * XP bar fill at battle end, normalized [0.0, 1.0] within NewLevel's band.
     * Snapshot taken AFTER VExperienceManager finished granting all combat XP.
     * When NewLevel > OldLevel, this is the partial fill in the new higher level.
     */
    UPROPERTY(BlueprintReadWrite, Category = "XP Data")
    float EndNormalizedXP = 0.0f;

    /**
     * True = active party member — received 100% of combat XP.
     * False = benched companion — received BenchXPMultiplier (50%) of combat XP.
     *
     * VCombatRewardsWidget separates bars into two display groups based on this flag,
     * shown sequentially: active party first, then benched companions.
     */
    UPROPERTY(BlueprintReadWrite, Category = "XP Data")
    bool bIsActive = true;
};


// =============================================================================
// UVXPBarWidget
// =============================================================================

/**
 * UVXPBarWidget
 *
 * Reusable animated XP bar — one instance per character in the post-combat
 * rewards screen. Displays portrait, name, level, and an animating progress bar.
 *
 * ANIMATION FLOW
 * ──────────────
 * 1. InitializeForCharacter() — stores snapshot, snaps bar to StartNormalizedXP,
 *    fires OnXPBarDataReady (Blueprint sets name, portrait, level label).
 * 2. NativeTick lerps CurrentBarFill toward the current target at constant speed
 *    (1 full bar width per CombatRewardsXPBarFillSeconds = 1.2 s).
 * 3. If NewLevel > OldLevel:
 *    - Bar fills from StartNormalizedXP → 1.0 (filling the old level).
 *    - Fires OnLevelUpThresholdCrossed(NewLevel) — Blueprint updates level number.
 *    - Resets bar to 0.0 and targets 1.0 for each additional intermediate level.
 *    - On the final level boundary: targets EndNormalizedXP (partial fill).
 * 4. On reaching the final target: fires OnXPBarAnimationComplete.
 *    Blueprint calls VCombatRewardsWidget::NotifyXPBarComplete(CharacterID) here.
 *
 * SKIP
 * ────
 * SkipToEnd() fires all pending OnLevelUpThresholdCrossed events immediately,
 * snaps the bar to EndNormalizedXP, and fires OnXPBarAnimationComplete.
 * Called by VCombatRewardsWidget::SkipAllAnimations() on hold-to-skip threshold.
 *
 * GDD reference: § 5.1 — XP and leveling
 * Phase 30 — Combat Rewards Screen
 */
UCLASS(Abstract)
class VALDRUUN_API UVXPBarWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes this bar with a character's pre/post-battle XP snapshot.
     * Snaps the bar to StartNormalizedXP (no animation on entry) and begins
     * interpolating toward the target. Fires OnXPBarDataReady immediately.
     *
     * @param InData  Snapshot populated by the battle manager Blueprint.
     */
    UFUNCTION(BlueprintCallable, Category = "XP Bar")
    void InitializeForCharacter(const FVCharacterXPData& InData);

    /**
     * Immediately completes all remaining animation.
     * Fires any pending OnLevelUpThresholdCrossed events, snaps the bar to
     * EndNormalizedXP, and fires OnXPBarAnimationComplete.
     * Called by VCombatRewardsWidget when the player holds to skip.
     */
    UFUNCTION(BlueprintCallable, Category = "XP Bar")
    void SkipToEnd();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns true once the fill animation has reached its final target. */
    UFUNCTION(BlueprintPure, Category = "XP Bar")
    bool IsAnimationComplete() const { return bAnimationComplete; }

    /**
     * Current bar fill [0.0, 1.0]. Blueprint binds this to a UProgressBar Percent.
     * Updated each tick by NativeTick; Blueprint should NOT cache this value.
     */
    UFUNCTION(BlueprintPure, Category = "XP Bar")
    float GetCurrentBarFill() const { return CurrentBarFill; }

    /** Returns the full data snapshot this bar was initialized with. */
    UFUNCTION(BlueprintPure, Category = "XP Bar")
    const FVCharacterXPData& GetCharacterData() const { return CachedData; }

    /**
     * Returns true if this bar represents a benched companion.
     * Blueprint uses this to add a "50% rate" label or dimming to the row.
     */
    UFUNCTION(BlueprintPure, Category = "XP Bar")
    bool IsBenchedCompanion() const { return bInitialized && !CachedData.bIsActive; }


protected:

    /** Drives the bar fill interpolation each frame. No-ops when animation is done. */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired once when InitializeForCharacter is called.
     * Blueprint: set name text, portrait image, level number to Data.OldLevel,
     * and play any entry animation (slide in from below, fade, etc.).
     *
     * @param Data  Full XP snapshot for this character.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "XP Bar")
    void OnXPBarDataReady(const FVCharacterXPData& Data);

    /**
     * Fired each time the bar fills to 1.0 and the character crosses a level boundary.
     * For multi-level-ups this fires once per level crossed (e.g. three level-ups fire
     * this three times). The bar is already reset to 0.0 before the next tick runs.
     *
     * Blueprint: update level number display to NewLevel, play flash/glow animation.
     *
     * @param NewLevel  The level the character has just reached.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "XP Bar")
    void OnLevelUpThresholdCrossed(int32 NewLevel);

    /**
     * Fired once when the bar animation reaches its final value (EndNormalizedXP).
     *
     * Blueprint: play a "settle" animation on the bar, then call
     *   VCombatRewardsWidget::NotifyXPBarComplete(CachedData.CharacterID)
     * so the rewards screen knows this bar is done and can advance the section.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "XP Bar")
    void OnXPBarAnimationComplete();


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Full snapshot stored at InitializeForCharacter time — available for all queries. */
    FVCharacterXPData CachedData;

    /** Current interpolated bar fill [0.0, 1.0] — advanced each tick by NativeTick. */
    float CurrentBarFill = 0.0f;

    /**
     * The fill value the bar is currently moving toward.
     * Starts at 1.0 if a level-up occurred (fill the old level to the top first).
     * Starts at EndNormalizedXP if no level-up occurred.
     * Resets each time a level boundary is crossed to allow the next fill segment.
     */
    float TargetBarFill = 0.0f;

    /** True once the animation has completed and OnXPBarAnimationComplete has fired. */
    bool bAnimationComplete = false;

    /** True once InitializeForCharacter has been called at least once. */
    bool bInitialized = false;

    /**
     * Number of level-up crossing events already fired via OnLevelUpThresholdCrossed.
     * Range: [0, NewLevel - OldLevel].
     * Used to determine how many more boundary fills remain before the final partial fill.
     */
    int32 LevelUpsSignaled = 0;
};
