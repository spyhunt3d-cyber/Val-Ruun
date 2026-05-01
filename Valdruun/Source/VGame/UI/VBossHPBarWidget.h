#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "VBossHPBarWidget.generated.h"

class AVBossCharacter;

/**
 * UVBossHPBarWidget
 *
 * Full-width boss HP bar anchored to the bottom of the screen.
 * Unlike VEnemyHPBarWidget (which rides on the enemy actor via UWidgetComponent),
 * this widget is added directly to the player viewport by VHUD Blueprint
 * at the start of a boss encounter and removed when combat ends.
 *
 * Shows: boss name, full-width HP bar, phase transition dots (one per phase),
 * Null Shield icon row, and a stagger flash overlay.
 *
 * LAYOUT (WBP_BossHPBar — fill-width × 72h — anchored BottomCenter, Y offset −8)
 * ──────────────────────────────────────────────────────────────────────────────
 * Root: Canvas Panel (fill-width × 72h)
 *   ├─ [Background Blur] BGBlur        (fill — BlurStrength 3.0 — stronger than enemy bar)
 *   ├─ [Vertical Box] ContentCol       (fill)
 *   │   ├─ [Horizontal Box] HeaderRow  (fill × 24h)
 *   │   │   ├─ [Text Block] BossNameLabel   (fill — font Title 16 — left aligned)
 *   │   │   ├─ [Horizontal Box] PhaseDotsRow (size-to-content — centered)
 *   │   │   │   └─ (dynamic dot images — 1 per phase; filled = current, hollow = future)
 *   │   │   └─ [Horizontal Box] ShieldIconRow (size-to-content — right aligned)
 *   │   │       └─ (dynamic shield icons — element-colored; greyed when broken)
 *   │   └─ [Progress Bar] HPBar        (fill × 24h — dark red gradient — no rounding)
 *   └─ [Border] StaggerFlash           (fill — ZOrder 10 — hidden; orange pulse on stagger)
 *
 * VHUD BLUEPRINT RESPONSIBILITY
 * ──────────────────────────────
 * 1. Bind to UVBattleManager::OnBattleStateChanged.
 * 2. When NewState == Initializing AND GetBattleBossCharacter() != null:
 *    a. Create WBP_BossHPBar widget.
 *    b. Add to viewport at ZOrder BossHPBarWidgetZOrder (16).
 *    c. Call InitFromBoss(GetBattleBossCharacter()).
 *    d. Call SetTotalPhases(N) where N = boss's phase count (read from DataAsset in editor).
 * 3. Bind to UVBattleManager::OnBossHPChanged.
 *    → On fire: call UpdateBossHP(CurrentHP, MaxHP).
 * 4. When NewState == Idle:
 *    a. Call OnBossBarHidden() on the widget (Blueprint plays outro animation).
 *    b. At animation end → RemoveFromParent().
 *
 * GDD reference: § 3.2 — Boss Phases, § 3.1 — Break System
 * Phase 100 — VBossHPBarWidget
 */
UCLASS(Abstract, BlueprintType)
class VGAME_API UVBossHPBarWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bind this bar to the boss actor for the current encounter.
     * Call once, immediately after adding this widget to the viewport.
     *
     * Caches OwnerBoss, BossDisplayName, and TotalShieldLayers, then fires
     * OnBossBarShown (play intro animation), OnBossHPUpdated (snap to full HP),
     * OnBossShieldsChanged (draw all shield icons), and OnBossPhaseChanged
     * (set phase dots — Phase 1 filled, all others hollow).
     *
     * TotalPhases starts at 0 — call SetTotalPhases() after InitFromBoss()
     * with the count from the boss's PhaseDataAssets.Num() + 1.
     *
     * Logs a Warning and returns early if Boss is null.
     *
     * @param Boss  The boss actor for this encounter. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Boss|HUD")
    void InitFromBoss(AVBossCharacter* Boss);

    /**
     * Set total phase count after InitFromBoss().
     * Blueprint reads the PhaseDataAssets array count from the boss's DataAsset
     * in the editor and passes it here (PhaseDataAssets.Num() + 1 = total phases).
     * Fires OnBossPhaseChanged to redraw dots.
     *
     * @param InTotalPhases  Total phase count including Phase 1 (always >= 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Boss|HUD")
    void SetTotalPhases(int32 InTotalPhases);


    // ─────────────────────────────────────────────────────────────────────
    // RUNTIME UPDATE CALLS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Animate the boss HP bar to the new value.
     * Called by VHUD Blueprint whenever UVBattleManager::OnBossHPChanged broadcasts.
     * Clamps percent to [0, 1] and fires OnBossHPUpdated.
     *
     * @param NewCurrentHP  Boss current HP after damage resolution.
     * @param NewMaxHP      Boss max HP.
     */
    UFUNCTION(BlueprintCallable, Category = "Boss|HUD")
    void UpdateBossHP(float NewCurrentHP, float NewMaxHP);

    /**
     * Advance the phase indicator dots to the next phase.
     * Called by VHUD Blueprint when it detects a phase transition
     * (via VBattleManager::OnTurnStarted or VBossDialogueComponent::OnBossDialogueLine).
     * Fires OnBossPhaseChanged so Blueprint fills the new current dot.
     *
     * @param NewPhaseIndex  Zero-based new phase index (0 = Phase 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Boss|HUD")
    void NotifyPhaseTransition(int32 NewPhaseIndex);

    /**
     * Update the shield icon row after a layer breaks.
     * Called by VHUD Blueprint when VBattleManager::NotifyBreakCompleted fires on the boss.
     * Fires OnBossShieldsChanged so Blueprint greys out one more icon.
     * Pass 0 when all layers are gone (stagger — call SetBossStaggered(true) next).
     *
     * @param RemainingLayers  Shield layers still active after this break.
     */
    UFUNCTION(BlueprintCallable, Category = "Boss|HUD")
    void NotifyShieldLayerBroken(int32 RemainingLayers);

    /**
     * Toggle the stagger flash overlay.
     * Called when all boss shields are depleted (true) or the stagger window ends (false).
     * Fires OnBossStaggerStateChanged.
     *
     * @param bIsStaggered  True while the boss stagger window is active.
     */
    UFUNCTION(BlueprintCallable, Category = "Boss|HUD")
    void SetBossStaggered(bool bIsStaggered);


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTATION EVENTS
    // Implement all of these in WBP_BossHPBar.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Animate the HP bar fill.
     * Blueprint: set HPBar.Percent = NormalizedPercent.
     * Recommended: lerp ~0.4 s with slight overshoot for drama.
     *
     * @param CurrentHP         Raw HP (for text label if shown).
     * @param MaxHP             Max HP.
     * @param NormalizedPercent CurrentHP / MaxHP clamped [0, 1]. Use directly for ProgressBar.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Boss|HUD")
    void OnBossHPUpdated(float CurrentHP, float MaxHP, float NormalizedPercent);

    /**
     * Redraw the phase dot row.
     * Blueprint: clear PhaseDotsRow children; add TotalPhases dot images;
     * fill dots 0..NewPhaseIndex (current + past phases), hollow the rest.
     *
     * @param NewPhaseIndex  Zero-based current phase (0 = Phase 1).
     * @param TotalPhases    Total phase count; 0 if not yet set via SetTotalPhases().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Boss|HUD")
    void OnBossPhaseChanged(int32 NewPhaseIndex, int32 InTotalPhases);

    /**
     * Rebuild the shield icon row.
     * Blueprint: clear ShieldIconRow; add RemainingLayers colored icons + greyed broken icons.
     *
     * @param RemainingLayers  Active layers.
     * @param TotalLayers      Total layers set at initialization.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Boss|HUD")
    void OnBossShieldsChanged(int32 RemainingLayers, int32 TotalLayers);

    /**
     * Show / hide the stagger flash overlay.
     * Blueprint: play StaggerFlashAnim (orange repeating pulse) when true; stop when false.
     * Boss stagger is more dramatic — recommended: also briefly shake BossNameLabel.
     *
     * @param bIsStaggered  True while stagger window is active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Boss|HUD")
    void OnBossStaggerStateChanged(bool bIsStaggered);

    /**
     * Play the bar intro animation.
     * Fired at the end of InitFromBoss() after all data is cached.
     * Blueprint: slide up from bottom (Y: +72 → 0) over 0.4 s, or fade in.
     *
     * @param BossName  Pre-localized boss display name for the label.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Boss|HUD")
    void OnBossBarShown(const FText& BossName);

    /**
     * Play the bar outro animation.
     * VHUD Blueprint calls this before RemoveFromParent() when combat ends.
     * Blueprint: slide back down or fade out over 0.4 s, then call RemoveFromParent()
     * at the END of the animation (bind to OnAnimationFinished).
     *
     * IMPORTANT: Do NOT call RemoveFromParent() from C++ — let Blueprint own the lifetime
     * via the outro animation so the sequence plays completely.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Boss|HUD")
    void OnBossBarHidden();


    // ─────────────────────────────────────────────────────────────────────
    // READ-ONLY CACHED DATA
    // ─────────────────────────────────────────────────────────────────────

    /** Weak ref to the boss actor. Blueprint reads this for threshold-based VFX gating. */
    UPROPERTY(BlueprintReadOnly, Category = "Boss|HUD")
    TWeakObjectPtr<AVBossCharacter> OwnerBoss;

    /** Boss display name — set by InitFromBoss. Shown in BossNameLabel. */
    UPROPERTY(BlueprintReadOnly, Category = "Boss|HUD")
    FText BossDisplayName;

    /** Total shield layers at initialization. Blueprint uses this to render all icon slots. */
    UPROPERTY(BlueprintReadOnly, Category = "Boss|HUD")
    int32 TotalShieldLayers = 0;

    /**
     * Total number of phases this boss has.
     * Set by SetTotalPhases() after InitFromBoss(). Default 0 = unknown (no dots drawn).
     * For Archons: 3 on standard, 3+ in NG+.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Boss|HUD")
    int32 TotalPhases = 0;

    /** Current zero-based phase index. Updated by NotifyPhaseTransition(). Blueprint reads for gating. */
    UPROPERTY(BlueprintReadOnly, Category = "Boss|HUD")
    int32 CurrentPhaseIndex = 0;

    /** True while the boss is in the stagger window. Blueprint reads for additional UI gating. */
    UPROPERTY(BlueprintReadOnly, Category = "Boss|HUD")
    bool bIsBossStaggered = false;
};
