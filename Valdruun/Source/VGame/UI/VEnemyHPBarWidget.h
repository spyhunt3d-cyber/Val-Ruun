#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "VEnemyHPBarWidget.generated.h"

class AVEnemyCharacter;

/**
 * UVEnemyHPBarWidget
 *
 * Floating HP bar shown above each standard enemy during combat.
 * Hosted by a UWidgetComponent (EWidgetSpace::Screen) attached to
 * AVEnemyCharacter so UE5 projects it automatically — no manual 3D→2D math.
 *
 * C++ provides all data and calls; Blueprint implements all visuals.
 * Blueprint must NOT try to read enemy HP directly — always use the values
 * passed into the BIE parameters so the widget stays in sync with the
 * combat resolution order.
 *
 * LAYOUT (WBP_EnemyHPBar — 180 × 36 — matches EnemyHPBarDrawWidth/Height)
 * ─────────────────────────────────────────────────────────────────────────
 * Root: Canvas Panel (180 × 36)
 *   ├─ [Background Blur] BGBlur        (fill — BlurStrength 2.0 — dark readability)
 *   ├─ [Progress Bar] HPBar            (fill × 8h — BarColor per element: Ice=blue, Fire=orange, etc.)
 *   ├─ [Text Block] EnemyNameLabel     (fill × 14h — Body 11 — hidden at rest, shown on target)
 *   ├─ [Horizontal Box] ShieldRow      (fill × 12h — aligned right)
 *   │   └─ (dynamic icon children — one per shield layer; built in OnShieldLayersChanged)
 *   └─ [Border] StaggerFlash          (fill — ZOrder 10 — hidden; orange pulse on stagger)
 *
 * HOW TO SET UP
 * ─────────────
 * 1. Create WBP_EnemyHPBar as a UserWidget subclass of UVEnemyHPBarWidget (Abstract = true).
 * 2. Open each enemy Blueprint (BP_Enemy_X). On the HPBarWidgetComponent, set Widget Class = WBP_EnemyHPBar.
 *    Alternatively, set HPBarWidgetClass in the C++ enemy class default (via UPROPERTY EditAnywhere).
 * 3. Implement all six BIEs below in WBP_EnemyHPBar.
 *
 * GDD reference: § 3.1 — Break System, § 3.2 — Stagger
 * Phase 100 — VEnemyHPBarWidget
 */
UCLASS(Abstract, BlueprintType)
class VGAME_API UVEnemyHPBarWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bind this bar to a live enemy actor.
     * Call once, immediately after AVEnemyCharacter::BeginPlay() sets the widget class
     * on the HPBarWidgetComponent and retrieves the widget object reference.
     *
     * Caches OwnerEnemy, EnemyDisplayName, and TotalShieldLayers, then fires
     * OnHPUpdated and OnShieldLayersChanged so the initial snap-draw is clean
     * (no animation on first display).
     *
     * Logs a Warning and returns early if Enemy is null.
     *
     * @param Enemy  The enemy actor this bar tracks. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Enemy|HUD")
    void InitFromEnemy(AVEnemyCharacter* Enemy);


    // ─────────────────────────────────────────────────────────────────────
    // RUNTIME UPDATE CALLS
    // Called by AVEnemyCharacter after BaseStats.CurrentHP changes.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Refresh the HP bar fill.
     * Called by AVEnemyCharacter::RefreshHPBar() after any damage or heal.
     * Clamps the percent to [0, 1] and fires OnHPUpdated for Blueprint to animate.
     *
     * @param NewCurrentHP  Current HP value after the change.
     * @param NewMaxHP      Max HP (reads live value — difficulty can change it at runtime).
     */
    UFUNCTION(BlueprintCallable, Category = "Enemy|HUD")
    void UpdateHP(float NewCurrentHP, float NewMaxHP);

    /**
     * Notify that one Null Shield layer was just broken by VBreakSystem::TryBreakLayer().
     * Fires OnShieldLayersChanged so Blueprint can grey out or remove one icon from ShieldRow.
     * Pass 0 to signal that all layers are gone (stagger imminent — call SetStaggered next).
     *
     * @param RemainingLayers  Shield layers still active after this break.
     */
    UFUNCTION(BlueprintCallable, Category = "Enemy|HUD")
    void NotifyShieldLayerBroken(int32 RemainingLayers);

    /**
     * Toggle the stagger flash overlay.
     * Called by AVEnemyCharacter::NotifyHPBarStaggered() when VBreakSystem reports
     * all layers depleted (true) and when the stagger window ends (false).
     *
     * @param bIsStaggered  True while the stagger window is active.
     */
    UFUNCTION(BlueprintCallable, Category = "Enemy|HUD")
    void SetStaggered(bool bIsStaggered);

    /**
     * Toggle the target-lock highlight ring.
     * Called by VTargetLockSystem when the player changes target.
     * Only one enemy bar has this active at a time.
     *
     * @param bIsTargeted  True while this is the active target-lock target.
     */
    UFUNCTION(BlueprintCallable, Category = "Enemy|HUD")
    void SetTargetHighlight(bool bIsTargeted);


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTATION EVENTS
    // Implement these in WBP_EnemyHPBar.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Animate the HP bar fill.
     * Blueprint: set HPBar.Percent = NormalizedPercent.
     * Use a lerp animation (~0.25 s) for damage; snap instantly on InitFromEnemy.
     * Use NormalizedPercent for ProgressBar.Percent; use CurrentHP/MaxHP for label text.
     *
     * @param CurrentHP         Raw HP value (for label — e.g. "248 / 380").
     * @param MaxHP             Max HP.
     * @param NormalizedPercent CurrentHP / MaxHP already clamped to [0, 1]. Use directly.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|HUD")
    void OnHPUpdated(float CurrentHP, float MaxHP, float NormalizedPercent);

    /**
     * Rebuild the shield icon row.
     * Blueprint: clear ShieldRow children; add RemainingLayers icon widgets in the
     * current-layer element color; add (TotalLayers - RemainingLayers) greyed-out icons.
     * Use OutermostShieldElement (BlueprintReadOnly below) for icon tint.
     *
     * On InitFromEnemy: RemainingLayers == TotalLayers — snap, no animation.
     * On layer break: animate the next icon greying out.
     *
     * @param RemainingLayers  Active (unbroken) layer count.
     * @param TotalLayers      Total layers set at initialization.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|HUD")
    void OnShieldLayersChanged(int32 RemainingLayers, int32 TotalLayers);

    /**
     * Show / hide the stagger flash overlay.
     * Blueprint: play StaggerFlashAnim (orange repeating pulse) when bIsStaggered = true;
     * stop and hide StaggerFlash when false.
     *
     * @param bIsStaggered  True while stagger window is active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|HUD")
    void OnStaggerStateChanged(bool bIsStaggered);

    /**
     * Add / remove the target highlight ring.
     * Blueprint: show a bright-colored border outline when bIsTargeted = true; hide when false.
     * Ring color should contrast with element color (white or gold recommended).
     *
     * @param bIsTargeted  True while this is the player's active target.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|HUD")
    void OnTargetHighlightChanged(bool bIsTargeted);


    // ─────────────────────────────────────────────────────────────────────
    // READ-ONLY CACHED DATA (Blueprint reads for display logic)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Weak reference to the enemy this bar tracks.
     * Blueprint can read this but should NOT cache it outside the widget —
     * the enemy may be destroyed before the widget is GC'd.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Enemy|HUD")
    TWeakObjectPtr<AVEnemyCharacter> OwnerEnemy;

    /**
     * Total shield layers at the time InitFromEnemy() was called.
     * Used by Blueprint to draw the correct number of icon slots in ShieldRow.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Enemy|HUD")
    int32 TotalShieldLayers = 0;

    /**
     * Enemy display name — set by InitFromEnemy().
     * Blueprint shows this in EnemyNameLabel (hidden at rest, visible on target).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Enemy|HUD")
    FText EnemyDisplayName;

    /**
     * True while the enemy is in the stagger window.
     * Blueprint can read this to gate additional stagger-dependent UI (e.g. "STAGGER!" label).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Enemy|HUD")
    bool bIsCurrentlyStaggered = false;

    /**
     * True while this is the player's active target-lock target.
     * Blueprint reads this to keep target ring visible even after SetTargetHighlight().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Enemy|HUD")
    bool bIsCurrentlyTargeted = false;
};
