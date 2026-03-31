#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"

// EVGameFlowState is defined here — we bind to OnFlowStateChanged which carries it.
#include "VGameFlowManager.h"

#include "VCameraManager.generated.h"

// Forward declarations — full headers included in .cpp.
class AVExplorationCamera;
class AVCombatCamera;
class UCameraShakeBase;


/**
 * AVCameraManager
 *
 * The player camera manager for Valdruun. Inherits from APlayerCameraManager
 * so UE5 automatically uses it as the active view authority for the
 * AVValdruunPlayerController.
 *
 * RESPONSIBILITIES
 * ─────────────────
 *  1. Spawns one AVExplorationCamera and one AVCombatCamera at BeginPlay.
 *  2. Listens to VGameFlowManager::OnFlowStateChanged to automatically
 *     transition the view target when entering/leaving Combat.
 *  3. Exposes a Notify API for game systems (BattleManager, VBreakSystem,
 *     VBurstSystem) to drive camera behavior without coupling to this class.
 *  4. Plays camera shakes (light/medium/heavy) with respect to the
 *     bReduceShake accessibility setting.
 *
 * SETUP IN PROJECT
 * ─────────────────
 *  1. Create BP_VCameraManager (Blueprint child of this class).
 *  2. In BP_VCameraManager's Class Defaults:
 *       - Assign ExplorationCameraClass → BP_VExplorationCamera
 *       - Assign CombatCameraClass      → BP_VCombatCamera
 *       - Assign all three ShakeClass_* properties to your UCameraShakeBase assets
 *  3. Open BP_VPlayerController's Class Defaults.
 *     Set PlayerCameraManagerClass → BP_VCameraManager.
 *
 * CAMERA SHAKES
 * ─────────────
 *  Three shake tiers — each maps to a UCameraShakeBase asset set in Blueprint:
 *    Light  (CameraShakeLightScale)  → heavy attacks landing
 *    Medium (CameraShakeMediumScale) → Stagger (all shields broken)
 *    Heavy  (CameraShakeHeavyScale)  → Burst Phase activation
 *
 *  All shakes are suppressed when bReduceShake is true (accessibility setting).
 *
 * ART DIRECTION
 * ─────────────
 *  Art Direction § 3: isometric 3/4, 55° angle, 60 FOV, 0.15s soft lag,
 *  moderate DOF, moderate camera shake, reduce/disable shake accessibility option.
 */
UCLASS()
class VALDRUUN_API AVCameraManager : public APlayerCameraManager
{
    GENERATED_BODY()

public:

    AVCameraManager();

protected:

    /**
     * Spawns the exploration and combat camera actors, then binds to
     * VGameFlowManager::OnFlowStateChanged for automatic camera transitions.
     */
    virtual void BeginPlay() override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION — set in Blueprint subclass (BP_VCameraManager)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The class to spawn for the exploration camera.
     * Set to BP_VExplorationCamera in the Blueprint subclass.
     * If null at BeginPlay, exploration camera features will not be available.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Setup")
    TSubclassOf<AVExplorationCamera> ExplorationCameraClass;

    /**
     * The class to spawn for the combat camera.
     * Set to BP_VCombatCamera in the Blueprint subclass.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Setup")
    TSubclassOf<AVCombatCamera> CombatCameraClass;


    // ─────────────────────────────────────────────────────────────────────
    // CAMERA SHAKE CLASSES — set in Blueprint subclass
    // ─────────────────────────────────────────────────────────────────────
    //
    // Each is a TSubclassOf<UCameraShakeBase>. The shake class defines
    // its own waveform, duration, and envelope. The manager controls only
    // the scale multiplier at play time (see VGameConstants CameraShake* values).

    /**
     * Shake played when a heavy attack lands.
     * Should be a short, subtle rumble (oscillation amplitude low).
     * Scale: CameraShakeLightScale (0.3).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Shakes")
    TSubclassOf<UCameraShakeBase> ShakeClass_HeavyAttack;

    /**
     * Shake played when an enemy is Staggered (all Null Shield layers broken).
     * Should be a medium-strength hit-pause-style shake.
     * Scale: CameraShakeMediumScale (0.65).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Shakes")
    TSubclassOf<UCameraShakeBase> ShakeClass_Stagger;

    /**
     * Shake played on Burst Phase activation.
     * Should be a dramatic, punchy shake — the most intense in the game.
     * Scale: CameraShakeHeavyScale (1.0).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Shakes")
    TSubclassOf<UCameraShakeBase> ShakeClass_BurstActivation;


    // ─────────────────────────────────────────────────────────────────────
    // ACCESSIBILITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * When true, all camera shakes are suppressed entirely.
     * Controlled by the player's accessibility settings (bReducedVisualEffects).
     * Updated by calling RefreshAccessibilitySettings() after settings change.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Camera|Accessibility")
    bool bReduceShake = false;

    /**
     * Read the current accessibility settings from VValdruunGameInstance
     * and update bReduceShake accordingly.
     * Call this after the player applies new settings via VSettingsWidget.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera|Accessibility")
    void RefreshAccessibilitySettings();


    // ─────────────────────────────────────────────────────────────────────
    // NOTIFY API
    // ─────────────────────────────────────────────────────────────────────
    //
    // Game systems call these functions to drive camera behavior.
    // The camera manager never polls game state — it is entirely event-driven.
    // The BattleManager is responsible for calling the appropriate Notify*
    // functions at the correct moments.

    /**
     * Call when an ATB+ encounter begins (before the first turn).
     * Transitions the view target from the exploration camera to the combat camera.
     * Also receives the battle center so the combat camera can position itself.
     *
     * @param BattleCenter  World-space center of the battle grid.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyCombatStarted(FVector BattleCenter);

    /**
     * Call when combat ends and the party returns to the overworld.
     * Transitions back to the exploration camera.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyCombatEnded();

    /**
     * Call each time a new character's ATB turn begins.
     * The combat camera will smoothly pan to focus on that character.
     *
     * @param NewActiveCharacter  The character whose turn is starting. May be null
     *                            to return the camera to the overview position.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyActiveCharacterChanged(AActor* NewActiveCharacter);

    /**
     * Call when a Burst Phase activates (VBurstSystem::TriggerBurstPhase).
     * Drives the dramatic push-in on the active character and plays the
     * heavy camera shake.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyBurstPhaseStarted();

    /**
     * Call when a Burst Phase ends (VBurstSystem::EndBurstPhase).
     * Returns the combat camera to its overview position.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyBurstPhaseEnded();

    /**
     * Call when a boss encounter begins.
     * Switches the combat camera to boss FOV to accommodate large sprites.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyBossEncounterStarted();

    /**
     * Call when a boss enters a new phase (AVBossCharacter threshold crossed).
     * Executes the pull-back then push-in cinematic beat.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyBossPhaseTransition();

    /**
     * Call when a heavy attack lands (dealt by protagonist or companion).
     * Plays the light camera shake.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyHeavyAttackLanded();

    /**
     * Call when VBreakSystem fires (all Null Shield layers depleted).
     * Plays the medium camera shake.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyStaggerOccurred();

    /**
     * Call when a level actor detects the protagonist entering a building.
     * Triggers the exploration camera's smooth interior transition.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyEnteredBuilding();

    /**
     * Call when a level actor detects the protagonist exiting a building.
     * Triggers the exploration camera's smooth exterior transition.
     */
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void NotifyExitedBuilding();


    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the combat camera is currently the active view target.
     * Useful for Blueprint to conditionally show combat-only UI elements.
     */
    UFUNCTION(BlueprintPure, Category = "Camera")
    bool IsInCombatCamera() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // SPAWNED CAMERA ACTORS
    // ─────────────────────────────────────────────────────────────────────

    /** The exploration camera actor. Follows the protagonist during overworld. */
    UPROPERTY()
    TObjectPtr<AVExplorationCamera> ExplorationCamera;

    /** The combat camera actor. Active during ATB+ encounters. */
    UPROPERTY()
    TObjectPtr<AVCombatCamera> CombatCamera;

    /** Tracks which camera is currently the active view target. */
    bool bCombatCameraActive = false;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Spawn both camera actors and call Initialize() on the exploration camera.
     * Called once from BeginPlay. If either class is null, logs an error
     * and skips that camera — the other remains functional.
     */
    void SpawnCameraActors();

    /**
     * Find VGameFlowManager from the game instance and bind HandleFlowStateChanged
     * to its OnFlowStateChanged delegate.
     */
    void BindToGameFlowManager();

    /**
     * Delegate handler — fires whenever VGameFlowManager changes state.
     * Routes Exploring ↔ Combat transitions to NotifyCombatStarted/Ended.
     *
     * @param OldState  The state being left.
     * @param NewState  The state being entered.
     */
    UFUNCTION()
    void HandleFlowStateChanged(EVGameFlowState OldState, EVGameFlowState NewState);

    /**
     * Internal helper to set the active view target with a blend.
     *
     * @param NewTarget      The actor to transition to.
     * @param BlendTime      How long the blend takes in seconds.
     * @param BlendFunction  EViewTargetBlendFunction — linear, cubic, etc.
     */
    void SetViewTargetWithBlend_Internal(
        AActor* NewTarget,
        float   BlendTime,
        EViewTargetBlendFunction BlendFunction = VTBlend_Cubic);
};
