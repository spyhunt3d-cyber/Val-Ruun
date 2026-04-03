#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VExplorationCamera.generated.h"

// UCameraComponent — the actual UE5 camera with FOV, DOF, and post-process settings.
class UCameraComponent;


/**
 * AVExplorationCamera
 *
 * The isometric 3/4 camera active during the Exploring game flow state.
 *
 * BEHAVIOR
 * ─────────
 *  - Positioned at a fixed pitch of -55 degrees from horizontal with a 60-degree FOV.
 *  - Follows the protagonist each frame using VInterpTo (soft lag ≈ 0.15 seconds).
 *  - Depth of field is enabled: foreground elements are moderately blurred,
 *    focus plane is updated each tick to the protagonist's world Z depth.
 *  - When the protagonist enters or exits a building interior, the camera performs
 *    a smooth position/angle transition over CameraBuildingTransitionTime seconds.
 *
 * SETUP
 * ──────
 *  This actor is spawned by AVCameraManager::BeginPlay. After spawning,
 *  VCameraManager calls Initialize(ProtagonistPawn) to give the camera its target.
 *  AVCameraManager then calls APlayerController::SetViewTarget() passing this actor
 *  to make UE5 use its UCameraComponent as the active view.
 *
 * ART DIRECTION
 * ─────────────
 *  Art Direction § 3: isometric 3/4 perspective, 55° angle, 60 FOV,
 *  0.15s soft lag, moderate depth of field, foreground slightly blurred.
 */
UCLASS()
class VALDRUUN_API AVExplorationCamera : public AActor
{
    GENERATED_BODY()

public:

    AVExplorationCamera();

protected:

    virtual void BeginPlay() override;

    /**
     * Per-frame follow logic.
     * Interpolates the camera's world position toward the protagonist using
     * a lag speed derived from the 0.15-second art-direction spec.
     * Also updates the depth-of-field focal distance to the protagonist's Z.
     */
    virtual void Tick(float DeltaTime) override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // COMPONENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The UE5 camera component. Holds the FOV, DOF post-process settings,
     * and the rotation fixed at -55 degrees pitch.
     * View target: VCameraManager sets this actor as the PlayerController's
     * view target, which makes UE5 automatically use this component.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UCameraComponent> CameraComponent;


    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bind this camera to the protagonist pawn it will follow.
     * Called by AVCameraManager immediately after spawning this actor.
     *
     * Sets up the initial camera position above and behind the protagonist
     * using the isometric offset calculated from the 55-degree angle.
     *
     * @param ProtagonistPawn  The pawn to follow. Must not be null.
     */
    UFUNCTION(BlueprintCallable, Category = "Exploration Camera")
    void Initialize(APawn* ProtagonistPawn);


    // ─────────────────────────────────────────────────────────────────────
    // BUILDING TRANSITIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Trigger a smooth transition to interior camera settings.
     * Called by AVCameraManager::NotifyEnteredBuilding().
     *
     * The camera shifts its follow offset slightly downward and forward
     * to better frame interior spaces over CameraBuildingTransitionTime seconds.
     * If already transitioning, the current transition is cancelled and the
     * new direction starts from the current interpolated position.
     */
    UFUNCTION(BlueprintCallable, Category = "Exploration Camera")
    void TransitionToInterior();

    /**
     * Reverse the interior transition when the protagonist exits a building.
     * Called by AVCameraManager::NotifyExitedBuilding().
     */
    UFUNCTION(BlueprintCallable, Category = "Exploration Camera")
    void TransitionToExterior();


    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION (editor-tweakable offsets)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The camera's world-space offset from the protagonist in exterior areas.
     * Defaults are calculated from the 55-degree angle at a comfortable viewing
     * distance. Designers can tweak in the Blueprint subclass (BP_VExplorationCamera).
     *
     * X = forward offset, Z = height offset.
     * The 55-degree pitch means Z ≈ X * tan(55°) ≈ X * 1.428.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exploration Camera|Offsets")
    FVector ExteriorFollowOffset = FVector(-500.0f, 0.0f, 715.0f);

    /**
     * Follow offset used inside buildings.
     * Pulls in slightly closer and lowers the angle to frame interiors better.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exploration Camera|Offsets")
    FVector InteriorFollowOffset = FVector(-350.0f, 0.0f, 500.0f);


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The protagonist pawn this camera tracks.
     * Stored as a weak pointer so we don't prevent garbage collection
     * if the pawn is destroyed or replaced.
     */
    TWeakObjectPtr<APawn> CachedProtagonist;

    /**
     * The camera's current interpolated world position (updated each tick).
     * Starts at the protagonist's initial position + ExteriorFollowOffset.
     */
    FVector CurrentCameraPosition = FVector::ZeroVector;

    /**
     * The follow offset the camera is currently interpolating toward.
     * Switches between ExteriorFollowOffset and InteriorFollowOffset
     * during building transitions.
     */
    FVector ActiveTargetOffset = FVector::ZeroVector;

    /**
     * True while a building entry/exit transition is in progress.
     * Enables the offset interpolation logic in Tick.
     */
    bool bIsTransitioning = false;

    /**
     * Whether we are transitioning INTO an interior (true) or back to exterior (false).
     * Used in Tick to determine which target offset to lerp toward.
     */
    bool bTransitionToInterior = false;

    /**
     * Progress of the active building transition (0.0 = just started, 1.0 = complete).
     * Advanced each tick by DeltaTime / CameraBuildingTransitionTime.
     */
    float TransitionProgress = 0.0f;
};
