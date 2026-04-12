#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "VTypes.h"
#include "Companions/VTacticalAdvisorSystem.h"   // FVCombatAdvisory — Phase 72
#include "VHUD.generated.h"

// Forward declarations — full headers in VHUD.cpp to keep compile times fast.
class AVBaseCharacter;
class UVMomentumGauge;


/**
 * AVHUD
 *
 * The game's central HUD class. Inherits AHUD so Unreal's player controller
 * can spawn and own it automatically.
 *
 * WHAT THIS HUD DISPLAYS (GDD § 3.1, art direction § 4)
 * ──────────────────────────────────────────────────────
 * Combat mode (shown when SetCombatContext() is called):
 *   • Party HP/MP bars       — segmented at 10% each; pulse red below 20% HP
 *   • Turn order queue       — scrolling row of portrait icons, sorted by SPD
 *   • Burst Bar              — per-character 0–100 gauge; golden glow at full
 *   • Momentum Gauge         — team-wide bar beneath all party HP bars
 *   • Enemy Null Shield gems — color-coded by EVElementType (art direction § 4)
 *   • Status effect icons    — per-character row of EVStatusEffect icons
 *
 * DESIGN PATTERN
 * ──────────────
 * C++ owns the data layer:
 *   • Binds delegates from VCombatComponent and VMomentumGauge in SetCombatContext()
 *   • Caches live combat state (turn index, momentum percent, party refs)
 *   • Calls BlueprintImplementableEvent draw hooks each frame from DrawHUD()
 *
 * Blueprint owns the visual layer:
 *   • Implements all Draw* BlueprintImplementableEvents
 *   • Binds per-character burst and stagger events in its own SetCombatContext override
 *   • Reads cached state from UPROPERTY fields on this class
 *
 * ELEMENT COLORS (art direction § 4)
 * ────────────────────────────────────
 * GetElementColor() maps EVElementType to display color for shield gem icons.
 * See the function comment for the full hex table.
 *
 * GDD reference:       §§ 3.1, 3.2, 3.4 — ATB+, Break, Momentum
 * ARCHITECTURE.md ref: § 9 — UI Foundation
 */
UCLASS()
class VGAME_API AVHUD : public AHUD
{
    GENERATED_BODY()

public:

    AVHUD();


    // ─────────────────────────────────────────────────────────────────────
    // AHUD LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called every frame. Routes to Blueprint draw hooks when combat is active.
     * All visual drawing is delegated to the Blueprint implementations of the
     * Draw* BlueprintImplementableEvent functions below.
     */
    virtual void DrawHUD() override;


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register all combatants for the current encounter.
     * Called by the battle manager at battle start, AFTER turn order is sorted.
     *
     * This function:
     *   1. Clears any previous combat context via ClearCombatContext().
     *   2. Caches party and enemy pointers.
     *   3. Binds OnTurnBegun from every combatant's VCombatComponent.
     *   4. Binds OnMomentumChanged from the shared VMomentumGauge.
     *
     * Per-character burst and stagger delegate binding (no-param delegates)
     * is handled in Blueprint's override of this event so Blueprint can
     * call the correct per-character BlueprintImplementableEvent hooks.
     *
     * @param PartyMembers         Active party (1–3 characters).
     * @param Enemies              All enemies in this encounter.
     * @param SortedTurnQueue      All combatants in turn order (highest SPD first).
     * @param SharedMomentumGauge  The single momentum gauge owned by the battle manager.
     */
    UFUNCTION(BlueprintCallable, Category = "HUD|Combat")
    void SetCombatContext(const TArray<AVBaseCharacter*>& PartyMembers,
                          const TArray<AVBaseCharacter*>& Enemies,
                          const TArray<AVBaseCharacter*>& SortedTurnQueue,
                          UVMomentumGauge* SharedMomentumGauge);

    /**
     * Clear all cached combat state and unbind all delegates.
     * Called by the battle manager when combat ends (victory, defeat, or escape).
     * Fires OnCombatEnded Blueprint event so the UI can hide the combat overlay.
     */
    UFUNCTION(BlueprintCallable, Category = "HUD|Combat")
    void ClearCombatContext();


    // ─────────────────────────────────────────────────────────────────────
    // ELEMENT COLOR LOOKUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Map an EVElementType to its display color for Null Shield gem icons.
     *
     * Color table (art direction § 4, hex values are authoritative):
     *   Ice     #A8D4F0 → FLinearColor(0.659, 0.831, 0.941)
     *   Fire    #E87030 → FLinearColor(0.910, 0.439, 0.188)
     *   Water   #3090A8 → FLinearColor(0.188, 0.565, 0.659)
     *   Earth   #906030 → FLinearColor(0.565, 0.376, 0.188)
     *   Air     #D8E8F0 → FLinearColor(0.847, 0.910, 0.941)
     *   Light   #F0D848 → FLinearColor(0.941, 0.847, 0.282)
     *   Shadow  #4A2870 → FLinearColor(0.290, 0.157, 0.439)
     *   Null    #E4E0E0 → FLinearColor(0.894, 0.878, 0.878)
     *   None    → White (physical / non-elemental)
     *
     * @param Element  The element type to look up.
     * @return         The matching FLinearColor.
     */
    UFUNCTION(BlueprintPure, Category = "HUD|Combat")
    static FLinearColor GetElementColor(EVElementType Element);


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT DRAW HOOKS
    // Blueprint implements these to render the visual combat HUD.
    // C++ fires them every frame from DrawHUD() when combat is active.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Redraw party HP/MP bars. Blueprint iterates CachedParty and reads
     * BaseStats.CurrentHP, MaxHP, CurrentMP, MaxMP from each character.
     * HP bars segment at 10% intervals and pulse danger red below 20% HP.
     * Danger color: #C83A1A (art direction § 4).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void DrawPartyBars();

    /**
     * Redraw the turn order queue. Blueprint iterates CachedTurnQueue and
     * highlights the portrait at ActiveTurnIndex. Queue updates live as
     * OnTurnBegun fires from each VCombatComponent.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void DrawTurnQueue();

    /**
     * Redraw Burst Bars for all party members. Blueprint calls
     * BurstSystem->GetBurstBarPercent() on each character in CachedParty.
     * Golden glow animates when a bar reaches 1.0 just before Burst Phase fires.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void DrawBurstBars();

    /**
     * Redraw the team Momentum Gauge. Blueprint reads CachedMomentumPercent
     * (0.0–1.0) which is kept current by OnMomentumUpdated().
     * Gauge is displayed beneath all three party HP bars (art direction § 4).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void DrawMomentumGauge();

    /**
     * Redraw enemy Null Shield layers. Blueprint iterates CachedEnemies, reads
     * BreakSystem->ShieldLayers on each, and renders a gem icon per layer
     * colored by GetElementColor(). Staggered enemies show a yellow border.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void DrawEnemyShields();

    /**
     * Redraw status effect icons on all combatants. Blueprint iterates all
     * characters in CachedParty and CachedEnemies, reads
     * StatusEffectManager->ActiveEffects, and draws a small icon per effect.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void DrawStatusEffects();

    /**
     * Fired when a party member's Burst Phase begins.
     * Blueprint activates the burst overlay and Music Layer 4.
     * (1.2-second fade-out on end — see OnBurstPhaseEnded.)
     *
     * @param BurstCharacter  The character whose Burst Phase just began.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void OnBurstPhaseStarted(AVBaseCharacter* BurstCharacter);

    /**
     * Fired when a party member's Burst Phase ends.
     * Blueprint fades out the burst overlay and begins the 1.2-second
     * Music Layer 4 fade-out (GDD § 10.1, art direction § 4).
     *
     * @param BurstCharacter  The character whose Burst Phase just ended.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void OnBurstPhaseEnded(AVBaseCharacter* BurstCharacter);

    /**
     * Fired when an enemy enters the Stagger state (all shields broken).
     * Blueprint plays the Break visual effect and adds the stagger indicator
     * (yellow border) to that enemy's shield display.
     *
     * @param StaggeredEnemy  The enemy that just entered Stagger.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void OnEnemyStaggered(AVBaseCharacter* StaggeredEnemy);

    /**
     * Fired by ClearCombatContext() when combat ends.
     * Blueprint hides the combat HUD overlay and restores the exploration HUD.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Combat")
    void OnCombatEnded();

    /**
     * Fired by ToggleCombatSpeed() when the combat speed cycles.
     * Blueprint updates the speed indicator button label and icon.
     *
     * @param NewMultiplier  The effective speed multiplier after the toggle
     *                       (1.0 / 1.5 / 2.0 / 3.0).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Speed")
    void OnCombatSpeedChanged(float NewMultiplier);


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT ADVISORY — Phase 72
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Show the Zone Intelligence combat advisory for the given zone.
     * Pulls a FVCombatAdvisory from VTacticalAdvisorSystem and fires
     * OnShowCombatAdvisory(Advisory) so Blueprint can animate in the
     * VCombatAdvisoryWidget at the start of dungeon Zone 0.
     *
     * NULLBORN GATE: On Nullborn (Hard) difficulty, this function is a no-op.
     * The advisory is aimed at Normal/Easy players — Nullborn players are
     * expected to know zone threats from prior experience. Blueprint callers
     * (AVDungeonZone::OnFirstRoomEntered handler) do NOT need to check
     * difficulty themselves; the gate is enforced here.
     *
     * If ZoneID is None, VTacticalAdvisorSystem is unavailable, or the zone
     * has no ThreatData (safe city, hub area), the call is silently skipped.
     *
     * Phase 72 — Zone Intelligence tactical advisory.
     *
     * @param ZoneID  The dungeon zone to generate an advisory for.
     *                Typically the DungeonID broadcast by AVDungeonZone::OnFirstRoomEntered.
     */
    UFUNCTION(BlueprintCallable, Category = "HUD|Advisory")
    void ShowCombatAdvisory(FName ZoneID);

    /**
     * Dismiss the active combat advisory (if any).
     * Called from Blueprint when the player presses the dismiss/close button
     * on the VCombatAdvisoryWidget, or when the auto-dismiss timer fires.
     *
     * No-op if no advisory is currently showing.
     * Fires OnDismissCombatAdvisory() so Blueprint can animate the widget out.
     *
     * Phase 72 — Zone Intelligence tactical advisory.
     */
    UFUNCTION(BlueprintCallable, Category = "HUD|Advisory")
    void DismissCombatAdvisory();

    /**
     * Fired when a combat advisory is ready to display.
     * Blueprint creates or populates a VCombatAdvisoryWidget and animates it in.
     *
     * @param Advisory  The combat advisory data (threat, elements, party match, briefing).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Advisory")
    void OnShowCombatAdvisory(const FVCombatAdvisory& Advisory);

    /**
     * Fired when DismissCombatAdvisory() is called.
     * Blueprint animates the VCombatAdvisoryWidget out and removes it.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Advisory")
    void OnDismissCombatAdvisory();


    // ─────────────────────────────────────────────────────────────────────
    // GAME SPEED TOGGLE (Phase 33 Patch B)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cycles the Combat speed context: 1× → 1.5× → 2× → 3× → 1× (wraps).
     *
     * Input bindings (handled by VPlayerController, which calls this function):
     *   Keyboard: F key
     *   Controller: Select + R1
     *
     * No-op if VGameSpeedManager is unavailable or a locked moment is active.
     * Fires OnCombatSpeedChanged(NewMultiplier) for Blueprint to update the label.
     *
     * NOTE: Speed cycling is disabled during Burst Phase and boss phase transitions
     * (VGameSpeedManager::IsSpeedLocked() returns true) — the button dims in Blueprint.
     */
    UFUNCTION(BlueprintCallable, Category = "HUD|Speed")
    void ToggleCombatSpeed();

    /**
     * Returns the current effective combat speed multiplier (1.0 / 1.5 / 2.0 / 3.0).
     * Blueprint reads this to set the initial label text when the HUD is created.
     * Returns 1.0 if VGameSpeedManager is unavailable.
     */
    UFUNCTION(BlueprintPure, Category = "HUD|Speed")
    float GetCurrentCombatSpeed() const;

    /**
     * Returns a short display label for the current combat speed.
     * Examples: "1×", "1.5×", "2×", "3×".
     * Blueprint binds this to the speed button's text block.
     */
    UFUNCTION(BlueprintPure, Category = "HUD|Speed")
    FText GetCombatSpeedLabelText() const;


    // ─────────────────────────────────────────────────────────────────────
    // CACHED COMBAT STATE
    // Read by Blueprint draw events every frame.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Active party members for this encounter (1–3 characters).
     * Set by SetCombatContext(). Read by DrawPartyBars() and DrawBurstBars().
     */
    UPROPERTY(BlueprintReadOnly, Category = "HUD|Combat")
    TArray<TObjectPtr<AVBaseCharacter>> CachedParty;

    /**
     * Enemies in the current encounter.
     * Set by SetCombatContext(). Read by DrawEnemyShields() and DrawStatusEffects().
     */
    UPROPERTY(BlueprintReadOnly, Category = "HUD|Combat")
    TArray<TObjectPtr<AVBaseCharacter>> CachedEnemies;

    /**
     * All combatants in turn order, highest SPD first.
     * Sorted by the battle manager before SetCombatContext() is called.
     * Read by DrawTurnQueue() to render the scrolling queue display.
     */
    UPROPERTY(BlueprintReadOnly, Category = "HUD|Combat")
    TArray<TObjectPtr<AVBaseCharacter>> CachedTurnQueue;

    /**
     * Index into CachedTurnQueue pointing to whose turn it currently is.
     * Updated by OnTurnBegun() when any combatant's turn begins.
     * DrawTurnQueue() highlights the portrait at this index.
     */
    UPROPERTY(BlueprintReadOnly, Category = "HUD|Combat")
    int32 ActiveTurnIndex = 0;

    /**
     * Weak pointer to the team-wide Momentum Gauge.
     * Set by SetCombatContext(). The gauge itself lives on the battle manager actor.
     * Blueprint can call this directly for additional queries (e.g. HasEnoughMomentum).
     */
    UPROPERTY(BlueprintReadOnly, Category = "HUD|Combat")
    TWeakObjectPtr<UVMomentumGauge> CachedMomentumGauge;

    /**
     * Normalized momentum value (0.0 = empty, 1.0 = full).
     * Updated by OnMomentumUpdated() whenever the gauge changes.
     * DrawMomentumGauge() reads this instead of dividing each frame.
     */
    UPROPERTY(BlueprintReadOnly, Category = "HUD|Combat")
    float CachedMomentumPercent = 0.0f;


private:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS (bound in SetCombatContext)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True while a combat advisory is showing.
     * Guards DismissCombatAdvisory() from being a no-op when nothing is displayed,
     * and prevents ShowCombatAdvisory() from stacking a second advisory on top.
     *
     * Phase 72 — Zone Intelligence tactical advisory.
     */
    bool bAdvisoryShowing = false;

    /**
     * Called when any combatant's turn begins (bound to VCombatComponent::OnTurnBegun).
     * Finds the character in CachedTurnQueue and updates ActiveTurnIndex
     * so DrawTurnQueue() can highlight the correct portrait immediately.
     *
     * @param Character  The combatant whose turn just started.
     */
    UFUNCTION()
    void HandleTurnBegun(AVBaseCharacter* Character);

    /**
     * Called when the team Momentum Gauge changes value.
     * Caches the normalized 0.0–1.0 percent in CachedMomentumPercent to avoid
     * a MaxValue division every frame inside DrawMomentumGauge().
     *
     * @param NewValue  The gauge value after the change.
     * @param MaxValue  The maximum gauge value (MomentumGaugeMax = 100.0).
     */
    UFUNCTION()
    void HandleMomentumChanged(float NewValue, float MaxValue);
};
