#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VTypes.h"           // for EVPetState, EVTrailSlot
#include "VPetCompanionActor.generated.h"

// Forward declarations — full headers in .cpp.
class UVPetData;
class UVOverworldFollowSubsystem;
class UVLeyLineSubsystem;
class UPaperFlipbookComponent;
class UNiagaraComponent;
class USphereComponent;
class AVProtagonist;


/**
 * AVPetCompanionActor
 *
 * The in-world cosmetic pet companion. Reads configuration from a UVPetData asset
 * and follows the protagonist using the shared breadcrumb trail managed by
 * VOverworldFollowSubsystem.
 *
 * BEHAVIOR MODEL (Breadcrumb Trail)
 * ───────────────────────────────────
 * The protagonist pushes their world position into a shared position history every
 * frame (via VOverworldFollowSubsystem::UpdateTrail()). This actor reads its
 * assigned slot's position from that history — so it naturally follows the exact
 * path the player walked, curving around corners without any NavMesh dependency.
 *
 * The assigned slot is set by VPetFollowerSubsystem after spawning:
 *   Kenai → EVTrailSlot::PetSlot0 (index 165 in history — ≈2.8s behind)
 *   Diesel → EVTrailSlot::PetSlot1 (index 220 in history — ≈3.7s behind)
 *
 * STATE MACHINE
 * ─────────────
 *  Inactive  → Following   (on BeginPlay, if protagonist exists)
 *  Following → Idle        (protagonist stationary for PetIdleTimeoutSeconds)
 *  Idle      → Following   (protagonist starts moving again)
 *  Any state → teleport    (distance > PetTeleportDistanceThreshold — snaps location,
 *                           does NOT change state; actor just resets position)
 *
 * C++ RESPONSIBILITIES
 * ─────────────────────
 * • Drive the state machine and breadcrumb follow movement.
 * • Play voice of art-direction to Blueprint via BlueprintImplementableEvents.
 * • Apply Nullrift flicker to Kenai's sprite when corruption is at Stage 3+.
 * • Teleport to protagonist when too far behind to catch up.
 *
 * BLUEPRINT RESPONSIBILITIES (BP_Pet_Kenai, BP_Pet_Diesel)
 * ──────────────────────────────────────────────────────────
 * • Set sprite flipbook, attach Niagara particle system, configure dynamic material.
 * • Play sit-down / stand-up animation on idle state transitions.
 * • All visual responses live in Blueprint; C++ drives the logic.
 *
 * GDD reference:       valdruun_companion_pets.md
 * ARCHITECTURE.md ref: § Pets module
 */
UCLASS()
class VALDRUUN_API AVPetCompanionActor : public AActor
{
    GENERATED_BODY()

public:

    AVPetCompanionActor();

    // Called every frame — drives state machine, trail follow, and Nullrift visual.
    virtual void Tick(float DeltaTime) override;

    /**
     * Called by VPetFollowerSubsystem immediately after spawning to inject this
     * actor's pet configuration and trail slot assignment. Must be called before
     * the first Tick produces visible results.
     *
     * Steps:
     *   1. Caches PetData and MyTrailSlot.
     *   2. Sets CurrentState to Following (if protagonist is valid).
     *   3. Fires OnPetInitialized(Data) for Blueprint visual setup.
     *
     * @param InPetData  The data asset for this pet. Logs error and returns if null.
     * @param InTrailSlot  Which trail slot this pet occupies (PetSlot0 or PetSlot1).
     */
    UFUNCTION(BlueprintCallable, Category = "Pet")
    void InitializeFromData(UVPetData* InPetData, EVTrailSlot InTrailSlot);

    // ─────────────────────────────────────────────────────────────────────
    // STATE — readable from Blueprint for animation logic
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The pet's current overworld behavior state.
     * Blueprint reads this to select the correct animation (walk vs. sit vs. idle).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Pet")
    EVPetState CurrentState = EVPetState::Inactive;

    /**
     * The data asset this pet was initialized from.
     * Blueprint can read species, glow color, particle system, etc. from here.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Pet")
    TObjectPtr<UVPetData> PetData;

    /**
     * Which slot this pet occupies in the shared breadcrumb trail.
     * Set by VPetFollowerSubsystem::SpawnPetActor() via InitializeFromData().
     * PetSlot0 = Kenai, PetSlot1 = Diesel.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Pet")
    EVTrailSlot MyTrailSlot = EVTrailSlot::PetSlot0;


protected:

    virtual void BeginPlay() override;

    // ─────────────────────────────────────────────────────────────────────
    // COMPONENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Simple scene component as the root — no collision on the root itself.
     * Collision (if needed for interaction) lives on InteractionSphere.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> RootScene;

    /**
     * Paper2D flipbook component for the pixel-art sprite.
     * Billboard mode (always faces the camera) — HD-2D standard.
     * Blueprint's OnPetInitialized sets the flipbook asset from PetData.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UPaperFlipbookComponent> SpriteComponent;

    /**
     * Niagara particle component for tail wisps (Kenai) or spectral markings (Diesel).
     * Created at runtime in InitializeFromData() if PetData->TrailParticleSystem is set.
     * Null if no particle effect is configured for this pet.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UNiagaraComponent> ParticleComponent;

    /**
     * Sphere trigger for future "pet" interaction (future feature — hook only).
     * Currently a stub with radius PetInteractionRadius. Blueprint can bind to
     * OnComponentBeginOverlap to detect player proximity for a "pet" button prompt.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USphereComponent> InteractionSphere;


private:

    // ─────────────────────────────────────────────────────────────────────
    // FOLLOW STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Cached protagonist reference — set in BeginPlay via GetFirstPlayerController()->GetPawn().
     * Weak pointer so we don't prevent GC if the protagonist is replaced during level transition.
     */
    UPROPERTY()
    TWeakObjectPtr<AVProtagonist> CachedProtagonist;

    /**
     * How long the protagonist has been approximately stationary (seconds).
     * Increments each tick when the protagonist hasn't moved significantly.
     * Resets to 0 when protagonist movement is detected.
     * When >= PetIdleTimeoutSeconds, the state transitions to Idle.
     */
    float StationaryTimer = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Move the pet toward its breadcrumb trail target this tick.
     * Only runs when CurrentState == EVPetState::Following.
     *
     * Target = VOverworldFollowSubsystem::GetTrailPosition(MyTrailSlot) + PetData->FollowOffset.
     * Uses FMath::VInterpTo for smooth position lerp (no CharacterMovementComponent on pets).
     * If distance > PetTeleportDistanceThreshold: teleports to target and logs a warning.
     */
    void TickFollowMovement(float DeltaTime);

    /**
     * Evaluate state transitions between Following and Idle.
     * Called every tick after movement.
     *
     * Rules:
     *   - Protagonist moving: reset StationaryTimer, ensure Following state.
     *   - Protagonist still:  increment StationaryTimer.
     *   - StationaryTimer >= PetIdleTimeoutSeconds AND state is Following: → Idle.
     *   - StationaryTimer resets AND state is Idle: → Following.
     */
    void TickStateMachine(float DeltaTime);

    /**
     * Snap the pet to the protagonist's current location.
     * Used when the pet falls more than PetTeleportDistanceThreshold behind.
     * Logs a Warning so designers can identify geometry that causes traps.
     */
    void TeleportToProtagonist();

    /**
     * Apply Nullrift visual flicker to Kenai's sprite when corruption is high.
     * Only runs when PetData->bFlickersNearNullrift == true (skipped entirely for Diesel).
     *
     * Stage 3 (NullriftLevel >= 0.75): sine-wave alpha flicker at PetNullriftFlickerAmplitude.
     * Stage 4 (NullriftLevel >= 1.0):  flicker amplitude doubled (Kenai is very uncomfortable).
     * Below Stage 3: alpha = 1.0 (no flicker).
     *
     * Applied via the sprite's dynamic material instance SetScalarParameterValue("Opacity", ...).
     */
    void TickNullriftVisual();

    /**
     * Returns true if the protagonist has moved a meaningful distance this tick.
     * Used by TickStateMachine to determine whether to reset StationaryTimer.
     * "Meaningful" = more than CompanionFollowAcceptanceRadius from the previous position.
     */
    bool IsProtagonistMoving() const;

    /**
     * The protagonist's world position last time IsProtagonistMoving() was evaluated.
     * Stored per-frame to detect delta movement.
     */
    FVector LastProtagonistLocation = FVector::ZeroVector;


protected:
    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS — implement these in BP_Pet_Kenai / BP_Pet_Diesel
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired immediately after InitializeFromData() completes.
     * Blueprint should:
     *   1. Set the SpriteComponent flipbook from PetData->OverworldFlipbook.
     *   2. Create and attach the Niagara component from PetData->TrailParticleSystem.
     *   3. Set the MarkingGlowIntensity on the sprite's dynamic material instance.
     *
     * @param Data  The data asset just applied to this pet.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Pet")
    void OnPetInitialized(UVPetData* Data);

    /**
     * Fired when the pet transitions from Following to Idle (sit down).
     * Blueprint plays the sit-down animation on the sprite flipbook.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Pet")
    void OnPetEnteredIdle();

    /**
     * Fired when the pet transitions from Idle back to Following (stand up).
     * Blueprint plays the stand-up / walk-start animation on the sprite flipbook.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Pet")
    void OnPetResumedFollowing();
};
