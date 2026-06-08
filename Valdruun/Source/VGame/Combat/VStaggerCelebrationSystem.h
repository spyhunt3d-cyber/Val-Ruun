// VStaggerCelebrationSystem.h
//
// Phase 109 — Stagger Celebration System
//
// Manages the "payoff moment" when all Null Shield layers are broken.
// This system drives:
//   1. A brief time-dilation window (via the existing VGameSpeedManager locked-moment API)
//      so the celebration plays at 1× speed even when the player has set 3× combat.
//   2. A delegate that Blueprint listens to in order to spawn:
//        • Shield-shatter Niagara particles at the target location
//        • A radial-blur post-process pulse (via Material Parameter Collection)
//        • A brief screen-shake (via VCameraManager or Blueprint shake node)
//
// DESIGN: C++ owns timing and dispatch; Blueprint owns ALL visual effects.
// Never call Niagara or PostProcess systems from C++ — keep it in Blueprint.
//
// HOW IT CONNECTS
// ───────────────
// VBattleManager::NotifyBreakCompleted() (all shields gone) →
//   UVStaggerCelebrationSystem::TriggerCelebration(Target, NumShields, LastElement) →
//     VGameSpeedManager::NotifyLockedMomentStarted("StaggerCelebration")
//     OnStaggerCelebrationStarted.Broadcast(Target, NumShields, LastElement)
//     ← FTimerHandle fires after StaggerCelebrationDurationSeconds →
//     VGameSpeedManager::NotifyLockedMomentEnded("StaggerCelebration")
//     OnStaggerCelebrationEnded.Broadcast(Target)
//
// Blueprint VHUD binds OnStaggerCelebrationStarted to:
//   • Spawn NS_ShieldShatter at the target's world location
//   • Set MPC_CombatPostProcess RadialBlurIntensity = StaggerRadialBlurPeak
//   • Play a timeline that lerps RadialBlurIntensity back to 0 over ~0.4 s
//   • Play a brief camera shake

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"     // EVElementType
#include "VStaggerCelebrationSystem.generated.h"


// Forward declarations — full headers in .cpp only
class AVBaseCharacter;
class UVGameSpeedManager;


// =============================================================================
// DELEGATES
// =============================================================================

/**
 * Broadcast the moment all shields are broken and the celebration begins.
 *
 * Blueprint VHUD handler fires Niagara, radial blur, and camera shake here.
 *
 * @param Target          The character that was staggered (enemy or boss).
 * @param NumShieldsShattered  How many shield layers total were on this enemy
 *                             at battle start. Drives the scale of the VFX.
 * @param LastBreakElement    The element used to break the final layer.
 *                            Blueprint can tint particles to match the element color.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FVOnStaggerCelebrationStarted,
    AVBaseCharacter*, Target,
    int32,            NumShieldsShattered,
    EVElementType,    LastBreakElement
);

/**
 * Broadcast when the celebration window ends and combat resumes normal speed.
 * Blueprint VHUD uses this to clean up any lingering celebration UI state.
 *
 * @param Target  Same character reference as in OnStaggerCelebrationStarted.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FVOnStaggerCelebrationEnded,
    AVBaseCharacter*, Target
);


// =============================================================================
// STRUCT
// =============================================================================

/**
 * FVStaggerCelebrationParams
 *
 * Bundles all the data needed to trigger a celebration.
 * Passed to TriggerCelebration() so the call site only needs one argument.
 */
USTRUCT(BlueprintType)
struct VGAME_API FVStaggerCelebrationParams
{
    GENERATED_BODY()

    /** The character whose shields were just fully broken. */
    UPROPERTY(BlueprintReadOnly, Category = "Stagger Celebration")
    TObjectPtr<AVBaseCharacter> Target = nullptr;

    /**
     * Total number of shield layers that were on this enemy at battle start.
     * Drives VFX intensity — a 5-shield boss shatter should be bigger than a
     * 1-shield mob shatter.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Stagger Celebration")
    int32 TotalShieldCount = 1;

    /**
     * The element of the hit that broke the final shield layer.
     * Blueprint uses this to tint the particle burst to the element's color.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Stagger Celebration")
    EVElementType LastBreakElement = EVElementType::None;
};


// =============================================================================
// SUBSYSTEM
// =============================================================================

/**
 * UVStaggerCelebrationSystem
 *
 * UGameInstanceSubsystem that manages the stagger celebration window.
 *
 * LIFECYCLE
 * ─────────
 * Initialize() — caches VGameSpeedManager.
 * TriggerCelebration() — called by VBattleManager::NotifyBreakCompleted();
 *   starts the locked moment, broadcasts OnStaggerCelebrationStarted,
 *   sets a one-shot timer to end the window.
 * OnCelebrationTimerFired() — private; ends the locked moment, broadcasts
 *   OnStaggerCelebrationEnded.
 *
 * REENTRANCY
 * ──────────
 * If a second stagger fires while a celebration is already running (e.g. two
 * enemies broken in the same chain reaction), TriggerCelebration() will extend
 * the existing timer rather than starting a nested locked moment.
 * This prevents double-locking VGameSpeedManager.
 */
UCLASS()
class VGAME_API UVStaggerCelebrationSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /** Cache VGameSpeedManager. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Clear timer and end any active celebration on teardown. */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // TRIGGER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin the stagger celebration for the given target.
     *
     * Called by UVBattleManager::NotifyBreakCompleted() immediately after
     * all shields are depleted and stagger is confirmed.
     *
     * Thread-safe in the sense that calling this while a celebration is already
     * active will simply extend the timer window without double-locking.
     *
     * @param Params  Target, shield count, and break element.
     */
    UFUNCTION(BlueprintCallable, Category = "Stagger Celebration")
    void TriggerCelebration(const FVStaggerCelebrationParams& Params);

    /**
     * Force-end any active celebration immediately.
     *
     * Called by VBattleManager::ClearCombatState() so the lock is always
     * released when combat ends, even if the celebration timer hasn't fired yet.
     */
    UFUNCTION(BlueprintCallable, Category = "Stagger Celebration")
    void ForceEndCelebration();

    /**
     * Returns true while a stagger celebration window is active.
     * VBattleManager Blueprint can poll this to gate input during the window.
     */
    UFUNCTION(BlueprintPure, Category = "Stagger Celebration")
    bool IsCelebrationActive() const { return bCelebrationActive; }


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires the moment the celebration window starts.
     * Blueprint spawns NS_ShieldShatter, applies radial blur, plays screen shake.
     */
    UPROPERTY(BlueprintAssignable, Category = "Stagger Celebration")
    FVOnStaggerCelebrationStarted OnStaggerCelebrationStarted;

    /**
     * Fires when the celebration window ends and combat resumes full speed.
     * Blueprint cleans up any lingering UI state tied to the celebration.
     */
    UPROPERTY(BlueprintAssignable, Category = "Stagger Celebration")
    FVOnStaggerCelebrationEnded OnStaggerCelebrationEnded;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Cached subsystem — avoids repeated GetGameInstance()->GetSubsystem<> calls. */
    TObjectPtr<UVGameSpeedManager> CachedSpeedManager;

    /**
     * The target from the most recent TriggerCelebration() call.
     * Stored as a weak ptr because the enemy actor may be GC'd if the level
     * unloads during the celebration window (very unlikely but safe).
     */
    TWeakObjectPtr<AVBaseCharacter> ActiveCelebrationTarget;

    /** One-shot timer that ends the celebration after the configured duration. */
    FTimerHandle CelebrationTimerHandle;

    /**
     * True while the celebration window is active.
     * Prevents double-locking VGameSpeedManager if TriggerCelebration() is
     * called a second time before the first timer fires.
     */
    bool bCelebrationActive = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Timer callback — ends the locked moment and broadcasts
     * OnStaggerCelebrationEnded. Bound as a one-shot FTimerHandle.
     */
    void OnCelebrationTimerFired();
};
