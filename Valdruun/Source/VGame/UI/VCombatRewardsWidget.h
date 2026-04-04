#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

// FVCharacterXPData — per-character XP snapshot struct + UVXPBarWidget class ref.
#include "UI/VXPBarWidget.h"

// FVLootResult — loot drop struct from VLootManager.
#include "Items/VLootManager.h"

// UVExperienceManager — for IsDisplayingLevelUp() in CanDismiss().
// Full include required (not forward-declare) because TObjectPtr<> UPROPERTY
// needs the complete type for Unreal reflection.
#include "Progression/VExperienceManager.h"

#include "VCombatRewardsWidget.generated.h"


// =============================================================================
// EVRewardsSection
// =============================================================================

/**
 * EVRewardsSection
 *
 * Ordered sections of the combat rewards screen.
 * Sections are revealed one at a time with CombatRewardsSectionStaggerSeconds
 * (0.3 s) gaps. Sections with no relevant data are skipped automatically
 * (e.g. UnveiledMarks skipped if 0 marks earned; XPBench skipped if all
 * companions were in the active party).
 *
 * Blueprint uses GetCurrentSection() to control which panels are visible
 * and to decide which entry animation to play on each reveal.
 */
UENUM(BlueprintType)
enum class EVRewardsSection : uint8
{
    /** Initial header — "VICTORY" fanfare, enemy name(s), difficulty banner. */
    Victory       UMETA(DisplayName = "Victory Header"),

    /** Itemised list of all items that dropped this battle. */
    Items         UMETA(DisplayName = "Items Collected"),

    /** Gold earned — animated count-up from 0 to total over CombatRewardsGoldCountUpSeconds. */
    Gold          UMETA(DisplayName = "Gold Earned"),

    /** Unveiled Marks earned — skipped entirely if 0 marks were dropped. */
    UnveiledMarks UMETA(DisplayName = "Unveiled Marks"),

    /**
     * Animated XP bars for the three active party members (protagonist + companions).
     * Skipped if no active XP data was provided (should not happen in normal play).
     */
    XPActive      UMETA(DisplayName = "Active Party XP Bars"),

    /**
     * Animated XP bars for benched companions (BenchXPMultiplier = 100% — same as active).
     * Skipped if no benched companions exist in the party roster.
     */
    XPBench       UMETA(DisplayName = "Benched Companion XP Bars"),

    /** Battle performance stats: turns, Breaks, chain reactions, Burst Phases. */
    BattleStats   UMETA(DisplayName = "Battle Statistics"),

    /** All sections revealed. Dismiss button enabled, "Press any button" prompt shown. */
    Complete      UMETA(DisplayName = "Complete — Dismiss Enabled")
};


// =============================================================================
// FVBattleStats
// =============================================================================

/**
 * FVBattleStats
 *
 * Performance counters for a single battle. These are NOT tracked by VCombatComponent
 * (which handles action economy state only) — the battle manager Blueprint is
 * responsible for incrementing these counters during combat by listening to:
 *   - VCombatComponent::OnTurnBegun (turn count)
 *   - VBreakSystem delegate (break count, Phase 3 system)
 *   - VChainReactionSystem::OnChainReactionDetected (chain count)
 *   - VBurstSystem delegate (burst count, Phase 3 system)
 *
 * The battle manager passes the final counts to ShowRewardsScreen() at battle end.
 *
 * GDD reference: § 3 — ATB+ Combat System overview
 */
USTRUCT(BlueprintType)
struct FVBattleStats
{
    GENERATED_BODY()

    /** Total turns taken by any character (party + enemies) over the entire battle. */
    UPROPERTY(BlueprintReadWrite, Category = "Battle Stats")
    int32 TurnsCompleted = 0;

    /**
     * Number of enemy Null Shield completions — all shield layers depleted on one enemy.
     * GDD § 3.2: depleting all layers causes Stagger (bonus damage + lost turn).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Battle Stats")
    int32 BreaksLanded = 0;

    /**
     * Number of chain reactions detected by VChainReactionSystem::OnChainReactionDetected.
     * Battle manager Blueprint increments this counter once per delegate broadcast.
     * GDD § 3.5: chains reward MomentumOnChain (10 momentum each).
     */
    UPROPERTY(BlueprintReadWrite, Category = "Battle Stats")
    int32 ChainReactionsTriggered = 0;

    /**
     * Number of Burst Phase activations (any party member filling their Burst Bar to 100).
     * GDD § 3.3: Burst Phase — all party acts freely for a limited window.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Battle Stats")
    int32 BurstPhasesUsed = 0;
};


// =============================================================================
// UVCombatRewardsWidget
// =============================================================================

/**
 * UVCombatRewardsWidget
 *
 * Post-combat rewards screen shown immediately after every battle ends.
 * Orchestrates a staggered animated reveal of all battle rewards in sequence.
 *
 * REVEAL SEQUENCE
 * ───────────────
 * Victory → Items → Gold (count-up) → Unveiled Marks → XP bars (active party)
 * → XP bars (benched companions) → Battle stats → Dismiss prompt
 *
 * Each section waits CombatRewardsSectionStaggerSeconds (0.3 s) before revealing
 * the next. XP bar sections wait for all bars to complete (not a timer) before
 * advancing. Sections with no data are silently skipped.
 *
 * ENTRY POINT
 * ───────────
 * Battle manager Blueprint calls ShowRewardsScreen() AFTER VLootManager has
 * processed all enemy deaths. XP is already granted at this point — the XP bar
 * animation is a cosmetic replay of what VExperienceManager calculated.
 *
 * XP BAR LIFECYCLE
 * ────────────────
 * OnActiveXPBarsReady / OnBenchXPBarsReady fires → Blueprint creates
 * VXPBarWidget instances via CreateWidget, calls InitializeForCharacter(),
 * adds them to the panel, and binds OnXPBarAnimationComplete → calls
 * NotifyXPBarComplete(CharacterID). When all bars in a group report completion,
 * VCombatRewardsWidget starts the stagger to the next section.
 *
 * HOLD TO SKIP
 * ────────────
 * Blueprint calls NotifySkipHeld(DeltaTime) every tick while the button is held.
 * GetSkipHoldProgress() [0–1] drives a progress indicator. At threshold
 * (CombatRewardsSkipHoldSeconds = 1.0 s), OnSkipAnimationsTriggered fires —
 * Blueprint jumps all panels to final state and calls SkipToEnd() on each bar.
 *
 * DISMISS
 * ───────
 * TryDismiss() passes CanDismiss(). CanDismiss() requires:
 *   (1) bAllSectionsComplete == true, AND
 *   (2) VExperienceManager::IsDisplayingLevelUp() == false
 * Level-up widgets auto-queue in VExperienceManager; the player must confirm each
 * before dismissing the rewards screen.
 *
 * GDD reference: § 5.1 — XP/Leveling; GDD technical "VBattleRewardScreen"
 * Phase 30 — Combat Rewards Screen
 */
UCLASS(Abstract)
class VGAME_API UVCombatRewardsWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // ENTRY POINT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes and begins the rewards screen animation sequence.
     *
     * Call this after all enemies are dead and VLootManager has processed drops.
     * Do NOT call VLootManager::ClearBattleLoot() before calling this — gold and
     * marks totals are read from LootResults, but the manager should not be cleared
     * until after the screen is dismissed.
     *
     * @param Stats        Battle performance counters from the battle manager Blueprint.
     * @param LootResults  All per-enemy loot results (from VLootManager::GetBattleLootSummary()).
     * @param XPData       Per-character XP snapshots; bIsActive separates active vs. benched.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Rewards")
    void ShowRewardsScreen(const FVBattleStats& Stats,
                           const TArray<FVLootResult>& LootResults,
                           const TArray<FVCharacterXPData>& XPData);


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER INPUT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint every tick while "Hold to Skip" is held.
     * Accumulates DeltaTime into SkipHoldProgress. When SkipHoldProgress
     * reaches CombatRewardsSkipHoldSeconds (1.0 s), SkipAllAnimations() fires.
     * No-op if skip was already triggered or all sections are complete.
     *
     * @param DeltaTime  Frame delta time from the Blueprint Tick event.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Rewards")
    void NotifySkipHeld(float DeltaTime);

    /**
     * Called by Blueprint when the "Hold to Skip" button is released before
     * the threshold was reached. Resets SkipHoldProgress to 0 so the player
     * must re-hold from the beginning.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Rewards")
    void NotifySkipReleased();

    /**
     * Requests dismissal of the rewards screen.
     * No-op (silently ignored) if CanDismiss() is false — animations still running
     * or a level-up widget is being shown. Blueprint should call this on confirm input.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Rewards")
    void TryDismiss();

    /**
     * Called by Blueprint's VXPBarWidget after each bar's OnXPBarAnimationComplete event.
     * Tracks progress through the active-party or bench-companion bar groups.
     * When all bars in a group finish, the next section stagger begins.
     *
     * Blueprint wires this by calling: RewardsWidget->NotifyXPBarComplete(CharacterID)
     * inside the VXPBarWidget's OnXPBarAnimationComplete Blueprint implementation.
     *
     * @param CharacterID  The CharacterID from the FVCharacterXPData for this bar.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Rewards")
    void NotifyXPBarComplete(FName CharacterID);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true when all sections are complete AND no level-up widget is showing.
     * Blueprint uses this to enable the dismiss button and show the "Press any button" prompt.
     */
    UFUNCTION(BlueprintPure, Category = "Combat Rewards")
    bool CanDismiss() const;

    /**
     * Hold-to-skip progress [0.0, 1.0]. Blueprint drives a radial or linear
     * progress indicator on the skip button while it is held.
     */
    UFUNCTION(BlueprintPure, Category = "Combat Rewards")
    float GetSkipHoldProgress() const;

    /**
     * The section currently being animated in. Blueprint uses this to control
     * which screen panels are visible.
     */
    UFUNCTION(BlueprintPure, Category = "Combat Rewards")
    EVRewardsSection GetCurrentSection() const { return CurrentSection; }

    /**
     * Current gold display value for the Gold section count-up.
     * Blueprint binds this to the gold text block each tick while bGoldCountUpActive.
     * Counts from 0 up to CachedTotalGold over CombatRewardsGoldCountUpSeconds (1.5 s).
     */
    UFUNCTION(BlueprintPure, Category = "Combat Rewards")
    int32 GetDisplayGold() const { return DisplayGold; }

    /** Total Unveiled Marks earned this battle. Shown in the UnveiledMarks section. */
    UFUNCTION(BlueprintPure, Category = "Combat Rewards")
    int32 GetDisplayUnveiledMarks() const { return CachedTotalUnveiledMarks; }

    /** All loot results — Blueprint iterates this to build the Items panel list. */
    UFUNCTION(BlueprintPure, Category = "Combat Rewards")
    const TArray<FVLootResult>& GetLootResults() const { return CachedLootResults; }

    /** Battle stats for the BattleStats panel. */
    UFUNCTION(BlueprintPure, Category = "Combat Rewards")
    const FVBattleStats& GetBattleStats() const { return CachedStats; }


protected:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    /**
     * Widget class for VXPBarWidget instances.
     * Assign in BP_VCombatRewardsWidget class defaults.
     * Blueprint creates instances via CreateWidget<UVXPBarWidget>(XPBarWidgetClass).
     */
    UPROPERTY(EditDefaultsOnly, Category = "Combat Rewards")
    TSubclassOf<UVXPBarWidget> XPBarWidgetClass;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired once when ShowRewardsScreen is called, before any section reveals.
     * Blueprint: play the victory fanfare, show enemy name(s), set background,
     * display difficulty banner. The Victory section header animates here.
     *
     * @param Stats  Battle performance data — may be shown in the header.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnRewardsScreenOpened(const FVBattleStats& Stats);

    /**
     * Fired each time a new section becomes active.
     * Blueprint: animate the corresponding panel sliding in, fading in, etc.
     * Called in order: Victory, Items, Gold, UnveiledMarks (if applicable),
     * XPActive (if applicable), XPBench (if applicable), BattleStats, Complete.
     *
     * @param Section  The section that just became active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnSectionRevealed(EVRewardsSection Section);

    /**
     * Fired when the Items section is ready to populate.
     * Blueprint: iterate Results and create one row widget per unique item
     * across all enemy loot results. Items with the same ItemID may be merged.
     *
     * @param Results  All per-enemy loot results from this battle.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnItemsReady(const TArray<FVLootResult>& Results);

    /**
     * Fired when the gold count-up animation completes (DisplayGold == CachedTotalGold).
     * Blueprint: play a coin "ding" animation on the gold row, then stop updating
     * the text block each tick (or continue binding — the value won't change).
     *
     * @param FinalGold  The final gold total (same as CachedTotalGold).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnGoldCountUpComplete(int32 FinalGold);

    /**
     * Fired when the XPActive section starts — Blueprint should build the active bars now.
     *
     * Blueprint for each entry in ActiveData:
     *   1. CreateWidget<UVXPBarWidget>(XPBarWidgetClass)
     *   2. Call InitializeForCharacter(Entry)
     *   3. Add to the active party XP panel
     *   4. Bind the bar's OnXPBarAnimationComplete → NotifyXPBarComplete(Entry.CharacterID)
     *
     * @param ActiveData  XP snapshots for active party members only (bIsActive = true).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnActiveXPBarsReady(const TArray<FVCharacterXPData>& ActiveData);

    /**
     * Fired when the XPBench section starts — Blueprint builds the bench bars.
     * Same pattern as OnActiveXPBarsReady. Blueprint should show a
     * "100% XP rate" label on the bench panel header (GDD § 5.1 updated: bench = BenchXPMultiplier = 1.0).
     *
     * @param BenchData  XP snapshots for benched companions only (bIsActive = false).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnBenchXPBarsReady(const TArray<FVCharacterXPData>& BenchData);

    /**
     * Fired when the BattleStats section is ready to populate.
     * Blueprint: fill in turns, Breaks, chains, and Burst Phase count labels.
     * Consider highlighting exceptional stats (e.g. 0 Bursts = dim label, 3+ = gold text).
     *
     * @param Stats  The same battle stats passed to ShowRewardsScreen.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnBattleStatsReady(const FVBattleStats& Stats);

    /**
     * Fired when all sections are complete and CanDismiss() returns true.
     * Blueprint: enable the dismiss/confirm button, play a pulsing
     * "Press any button to continue" animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnReadyToDismiss();

    /**
     * Fired when TryDismiss() succeeds.
     * Blueprint: play the screen close animation (slide out, fade to black, etc.),
     * then call RemoveFromParent() when the animation finishes.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnDismissConfirmed();

    /**
     * Fired when the "Hold to Skip" threshold is reached.
     * Blueprint: immediately show all panels in their final state, hide any in-progress
     * animations, and call SkipToEnd() on every VXPBarWidget instance in the panel.
     * OnReadyToDismiss fires immediately after this.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Combat Rewards")
    void OnSkipAnimationsTriggered();


private:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED DATA
    // ─────────────────────────────────────────────────────────────────────

    /** Passed in at ShowRewardsScreen time — shown in the BattleStats section. */
    FVBattleStats CachedStats;

    /** All per-enemy loot results from this battle. */
    TArray<FVLootResult> CachedLootResults;

    /** XP snapshots for active party members (bIsActive = true), separated at ShowRewardsScreen time. */
    TArray<FVCharacterXPData> ActiveXPData;

    /** XP snapshots for benched companions (bIsActive = false). */
    TArray<FVCharacterXPData> BenchXPData;

    /** Sum of GoldDropped across all loot results — target for the count-up animation. */
    int32 CachedTotalGold = 0;

    /** Sum of UnveiledMarksDropped across all loot results. 0 = skip UnveiledMarks section. */
    int32 CachedTotalUnveiledMarks = 0;


    // ─────────────────────────────────────────────────────────────────────
    // SECTION STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The section currently being displayed. Advances via AdvanceSection(). */
    EVRewardsSection CurrentSection = EVRewardsSection::Victory;

    /** Set to true when CurrentSection reaches Complete. Gates CanDismiss(). */
    bool bAllSectionsComplete = false;

    /**
     * True while NativeTick is counting down SectionStaggerCountdown.
     * When the countdown expires, AdvanceSection() fires.
     */
    bool bSectionTimerRunning = false;

    /** Countdown seconds remaining before the next section reveal (from CombatRewardsSectionStaggerSeconds). */
    float SectionStaggerCountdown = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // GOLD COUNT-UP STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Display value for the Gold section — counts up from 0 to CachedTotalGold.
     * Blueprint binds this to the gold text block via GetDisplayGold() each tick.
     */
    int32 DisplayGold = 0;

    /** True while the gold count-up animation is in progress. */
    bool bGoldCountUpActive = false;

    /** Elapsed seconds since gold count-up began — used to interpolate DisplayGold. */
    float GoldCountUpElapsed = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // XP BAR TRACKING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Number of active-party bars that have called NotifyXPBarComplete.
     * When this equals ActiveXPData.Num(), the section advances.
     */
    int32 ActiveXPBarsCompleted = 0;

    /**
     * Number of bench-companion bars that have called NotifyXPBarComplete.
     * When this equals BenchXPData.Num(), the section advances.
     */
    int32 BenchXPBarsCompleted = 0;


    // ─────────────────────────────────────────────────────────────────────
    // SKIP STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Accumulated hold time in seconds for the "Hold to Skip" gesture. */
    float SkipHoldProgress = 0.0f;

    /** True once SkipAllAnimations() has been called — prevents re-triggering. */
    bool bSkipTriggered = false;


    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM REFERENCE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached VExperienceManager reference — used in CanDismiss() to check
     * IsDisplayingLevelUp(). Cached in NativeConstruct to avoid a subsystem
     * lookup on every frame that the player holds down confirm.
     */
    UPROPERTY()
    TObjectPtr<UVExperienceManager> CachedExpManager;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Moves CurrentSection to the next value, fires OnSectionRevealed, and
     * handles all section-specific startup logic (starting gold count-up,
     * firing XP bar events, starting the stagger timer, etc.).
     * Automatically skips sections with no data.
     */
    void AdvanceSection();

    /**
     * Starts the stagger countdown — AdvanceSection fires when it expires.
     * Delay = CombatRewardsSectionStaggerSeconds (0.3 s).
     */
    void StartSectionStagger();

    /**
     * Starts the gold count-up animation from 0 to CachedTotalGold.
     * If CachedTotalGold is 0, fires OnGoldCountUpComplete(0) immediately
     * and starts the stagger to the next section.
     */
    void StartGoldCountUp();

    /**
     * Advances the gold count-up by DeltaTime each frame.
     * Called from NativeTick while bGoldCountUpActive is true.
     *
     * @param DeltaTime  Frame delta time from NativeTick.
     */
    void TickGoldCountUp(float DeltaTime);

    /**
     * Returns the next EVRewardsSection after the given one.
     * Used by AdvanceSection() to determine which section to move to.
     */
    static EVRewardsSection GetNextSection(EVRewardsSection Section);

    /**
     * Immediately jumps all pending animations to their final state and
     * advances directly to the Complete section.
     * Fires OnSkipAnimationsTriggered and OnReadyToDismiss.
     */
    void SkipAllAnimations();

    /** Returns true if all active-party bars have reported completion. */
    bool AreAllActiveXPBarsComplete() const;

    /** Returns true if all bench-companion bars have reported completion. */
    bool AreAllBenchXPBarsComplete() const;
};
