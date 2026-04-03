#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VCombatCamera.generated.h"

// UCameraComponent — the actual UE5 camera with FOV and post-process settings.
class UCameraComponent;


/**
 * AVCombatCamera
 *
 * The camera active during ATB+ combat encounters.
 *
 * BEHAVIOR
 * ─────────
 *  Overview:
 *    Positioned to show all three battle rows (Vanguard, Mid, Rearguard) at once.
 *    Pulled back slightly further than the exploration camera
 *    (CameraCombatPullbackDistance) so the full field is visible.
 *
 *  Turn focus:
 *    When a character's ATB turn begins, the camera smoothly pans to focus
 *    on that character over CameraFocusBlendTime seconds. This draws the
 *    player's eye to the active unit without being distracting.
 *
 *  Burst Phase:
 *    On Burst Phase entry, the camera pushes in toward the active character
 *    (CameraBurstPushInDistance over CameraBurstPushInTime). This is the
 *    most dramatic camera move in standard combat.
 *    On Burst Phase end, it pulls back to the overview over CameraBurstPullBackTime.
 *
 *  Boss fights:
 *    FOV widens to CameraBossFightFOV to prevent large boss sprites from clipping.
 *    Phase transitions trigger a pull-back then push-in beat.
 *
 * SETUP
 * ──────
 *  Spawned by AVCameraManager::BeginPlay.
 *  VCameraManager calls InitializeForCombat(BattleCenter) when combat starts,
 *  then sets this actor as the PlayerController's view target.
 */
UCLASS()
class VALDRUUN_API AVCombatCamera : public AActor
{
    GENERATED_BODY()

public:

    AVCombatCamera();

protected:

    /**
     * Per-frame update for smooth camera movements:
     * turn focus interpolation, Burst Phase push-in/pull-back,
     * and boss phase transition beats.
     */
    virtual void Tick(float DeltaTime) override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // COMPONENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The UE5 camera component. FOV is set in InitializeForCombat()
     * (either CameraExplorationFOV for normal fights or CameraBossFightFOV).
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UCameraComponent> CameraComponent;


    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Position the combat camera to show the full battle grid and prepare
     * for the encounter.
     *
     * Called by AVCameraManager::NotifyCombatStarted() after the BattleManager
     * has placed all characters. The camera positions itself above and behind
     * BattleCenter, then pulls back by CameraCombatPullbackDistance.
     *
     * @param BattleCenter  The center of the battle grid in world space.
     *                      Typically the midpoint between all spawned combatants.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Camera")
    void InitializeForCombat(FVector BattleCenter);


    // ─────────────────────────────────────────────────────────────────────
    // TURN FOCUS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Smoothly pan the camera to focus on the character whose ATB turn has begun.
     * The pan takes CameraFocusBlendTime seconds and interpolates toward a
     * position that centers the character on screen.
     *
     * If Character is null, the camera returns to the overview position.
     * If a Burst Phase is active, the focus is overridden — Burst push-in takes
     * priority and focus is applied when the Burst ends.
     *
     * @param Character  The character whose turn is beginning.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Camera")
    void FocusOnCharacter(AActor* Character);


    // ─────────────────────────────────────────────────────────────────────
    // BURST PHASE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Begin the Burst Phase push-in.
     * Moves the camera CameraBurstPushInDistance closer to the active character
     * over CameraBurstPushInTime seconds.
     *
     * Called by AVCameraManager::NotifyBurstPhaseStarted().
     * Safe to call even if no character is currently focused — the push-in
     * applies toward the current view center in that case.
     */
    void StartBurstPushIn();

    /**
     * Begin the Burst Phase pull-back to the overview position.
     * Reverses the push-in over CameraBurstPullBackTime seconds.
     *
     * Called by AVCameraManager::NotifyBurstPhaseEnded().
     */
    void StartBurstPullBack();


    // ─────────────────────────────────────────────────────────────────────
    // BOSS FIGHT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Switch between standard and boss fight camera modes.
     * Boss mode widens the FOV to CameraBossFightFOV to accommodate large
     * boss sprites. Standard mode restores CameraExplorationFOV.
     *
     * Called by AVCameraManager::NotifyBossEncounterStarted().
     *
     * @param bIsBoss  True to enable boss FOV, false to restore standard FOV.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat Camera")
    void SetBossFightMode(bool bIsBoss);

    /**
     * Execute the boss phase transition camera beat:
     *   1. Pull back by CameraCombatPullbackDistance over CameraBossPhaseTransitionPullBackTime.
     *   2. Hold for a brief pause (see CameraBossPhaseTransitionPullBackTime).
     *   3. Push back in over CameraBossPhaseTransitionPushInTime.
     *
     * This creates a cinematic "breath" between boss phases. Called by
     * AVCameraManager::NotifyBossPhaseTransition().
     */
    void StartPhaseTransition();


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The world-space position the camera returns to between turns (the overview).
     * Set in InitializeForCombat() and used as the base for all offsets.
     */
    FVector BaseOverviewPosition = FVector::ZeroVector;

    /**
     * The character currently being focused. Null when in overview mode.
     * Set by FocusOnCharacter(). Used by StartBurstPushIn to compute direction.
     */
    TWeakObjectPtr<AActor> FocusTarget;

    /**
     * The world-space position the camera is currently interpolating toward.
     * Set by FocusOnCharacter() and updated during Burst push-in/pull-back.
     */
    FVector CurrentTargetPosition = FVector::ZeroVector;

    /**
     * The camera's current world position (updated each tick via VInterpTo).
     */
    FVector CurrentCameraPosition = FVector::ZeroVector;

    // ── Turn focus state ─────────────────────────────────────────────────

    /** True while interpolating toward a new focus target. */
    bool bIsFocusing = false;

    /** Progress of the focus interpolation (0.0–1.0). */
    float FocusProgress = 0.0f;

    /** Position the camera was at when FocusOnCharacter() was called. */
    FVector FocusStartPosition = FVector::ZeroVector;

    // ── Burst Phase state ────────────────────────────────────────────────

    /** True while the Burst Phase push-in is in progress. */
    bool bBurstPushInActive = false;

    /** True while the Burst Phase pull-back is in progress. */
    bool bBurstPullBackActive = false;

    /** Progress of the current Burst move (0.0–1.0). */
    float BurstMoveProgress = 0.0f;

    /** Position before the Burst push-in (used as the pull-back target). */
    FVector PreBurstPosition = FVector::ZeroVector;

    // ── Boss phase transition state ──────────────────────────────────────

    /** True while a boss phase transition beat is playing. */
    bool bPhaseTransitionActive = false;

    /** Progress of the transition's current stage (0.0–1.0). */
    float PhaseTransitionProgress = 0.0f;

    /**
     * Which stage of the phase transition we are in.
     *   0 = pulling back
     *   1 = pushing in
     */
    int32 PhaseTransitionStage = 0;

    /** Camera position at the start of the phase transition pull-back. */
    FVector PhaseTransitionStartPosition = FVector::ZeroVector;

    /** The furthest pulled-back position (halfway through the transition). */
    FVector PhaseTransitionPullBackPosition = FVector::ZeroVector;
};
