#include "VExplorationCamera.h"

// UCameraComponent  -  holds FOV, rotation, and post-process (DOF) settings.
#include "Camera/CameraComponent.h"

// VGameConstants  -  CameraExplorationPitchDegrees, CameraExplorationFOV,
// CameraFollowLagSpeed, CameraExplorationDOFFstop, CameraBuildingTransitionTime.
#include "VGameConstants.h"

// Standard UE5 math for smooth interpolation (VInterpTo, FMath::Lerp, etc.).
#include "Math/UnrealMathUtility.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVExplorationCamera::AVExplorationCamera()
{
    // This actor must tick every frame to follow the protagonist with lag.
    PrimaryActorTick.bCanEverTick    = true;
    PrimaryActorTick.bStartWithTickEnabled = true;

    // Create the camera component as the root.
    // UE5 uses this component's world transform when this actor is the view target.
    CameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComponent"));
    SetRootComponent(CameraComponent);

    // ── Fixed camera rotation ─────────────────────────────────────────────
    // The isometric 3/4 look is achieved by pitching the camera downward at 55°.
    // We set this as the actor's rotation; the camera component inherits it.
    // Yaw is 0 (facing +X). Designers can rotate the actor in Blueprint if the
    // level layout requires a different cardinal direction.
    SetActorRotation(FRotator(ValdruunConstants::CameraExplorationPitchDegrees, 0.0f, 0.0f));

    // ── FOV ──────────────────────────────────────────────────────────────
    CameraComponent->SetFieldOfView(ValdruunConstants::CameraExplorationFOV);

    // ── Depth of field (moderate) ─────────────────────────────────────────
    // Art Direction § 3: "moderate DOF, foreground elements slightly blurred,
    // focus plane at protagonist z-depth."
    //
    // We override the DOF settings in the camera's post-process.
    // FocalDistance is updated dynamically in Tick to track the protagonist.
    // Fstop controls the blur intensity: 5.6 = moderate (not cinematic-blur-strong).
    CameraComponent->PostProcessSettings.bOverride_DepthOfFieldFstop        = true;
    CameraComponent->PostProcessSettings.DepthOfFieldFstop                  = ValdruunConstants::CameraExplorationDOFFstop;
    CameraComponent->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
    CameraComponent->PostProcessSettings.DepthOfFieldFocalDistance          = 800.0f; // overwritten in Tick

    // Start with the exterior offset as the active target.
    ActiveTargetOffset = ExteriorFollowOffset;
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void AVExplorationCamera::BeginPlay()
{
    Super::BeginPlay();

    // Position the camera immediately at the correct initial offset.
    // If no protagonist is cached yet (Initialize hasn't been called), the
    // camera stays at world origin and will snap into place on the first tick
    // after Initialize() is called.
    if (CachedProtagonist.IsValid())
    {
        CurrentCameraPosition = CachedProtagonist->GetActorLocation() + ActiveTargetOffset;
        SetActorLocation(CurrentCameraPosition);
    }
}

void AVExplorationCamera::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // Nothing to do if the protagonist hasn't been assigned yet.
    if (!CachedProtagonist.IsValid())
    {
        return;
    }

    const FVector ProtagonistLocation = CachedProtagonist->GetActorLocation();

    // ── Building transition ────────────────────────────────────────────────
    // When entering or exiting a building, we interpolate ActiveTargetOffset
    // between the exterior and interior presets. Once the transition completes
    // we stop advancing TransitionProgress to avoid unnecessary computation.
    if (bIsTransitioning)
    {
        TransitionProgress = FMath::Min(1.0f,
            TransitionProgress + DeltaTime / ValdruunConstants::CameraBuildingTransitionTime);

        // Choose the target offset based on which direction we're transitioning.
        const FVector& ToOffset   = bTransitionToInterior ? InteriorFollowOffset : ExteriorFollowOffset;
        const FVector& FromOffset = bTransitionToInterior ? ExteriorFollowOffset : InteriorFollowOffset;

        // Lerp from the starting offset to the target offset over the transition.
        ActiveTargetOffset = FMath::Lerp(FromOffset, ToOffset, TransitionProgress);

        if (TransitionProgress >= 1.0f)
        {
            // Transition complete  -  snap to the final offset and stop updating.
            ActiveTargetOffset = ToOffset;
            bIsTransitioning   = false;
            TransitionProgress = 0.0f;
        }
    }

    // ── Soft follow lag ───────────────────────────────────────────────────
    // Each frame we move toward ProtagonistLocation + ActiveTargetOffset
    // using VInterpTo. The lag speed (≈ 6.67) gives the 0.15-second feel
    // specified in the art direction. The camera always catches up  -  it never
    // falls infinitely behind  -  but the delay reads as natural weight.
    const FVector DesiredPosition = ProtagonistLocation + ActiveTargetOffset;
    CurrentCameraPosition = FMath::VInterpTo(
        CurrentCameraPosition,
        DesiredPosition,
        DeltaTime,
        ValdruunConstants::CameraFollowLagSpeed);

    SetActorLocation(CurrentCameraPosition);

    // ── Depth-of-field focal distance ─────────────────────────────────────
    // The focus plane tracks the protagonist's Z depth so that characters on
    // the same horizontal plane as the protagonist are always sharp.
    // Foreground geometry (lower Z) falls outside the focus range and blurs.
    //
    // FocalDistance is the distance FROM THE CAMERA to the in-focus plane.
    const float DistanceToProtagonist = FVector::Dist(CurrentCameraPosition, ProtagonistLocation);
    CameraComponent->PostProcessSettings.DepthOfFieldFocalDistance = DistanceToProtagonist;
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void AVExplorationCamera::Initialize(APawn* ProtagonistPawn)
{
    if (!ProtagonistPawn)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVExplorationCamera::Initialize  -  called with a null pawn. "
                 "The exploration camera will not follow anything. "
                 "Ensure the protagonist pawn exists before calling Initialize()."));
        return;
    }

    // Cache the pawn as a weak pointer. We don't want to keep it alive if the
    // game destroys or replaces the pawn (e.g., respawn after death).
    CachedProtagonist = ProtagonistPawn;

    // Snap the camera to its starting position immediately so there is no
    // visible pop when this actor first becomes the view target.
    CurrentCameraPosition = ProtagonistPawn->GetActorLocation() + ActiveTargetOffset;
    SetActorLocation(CurrentCameraPosition);

    UE_LOG(LogTemp, Log,
        TEXT("AVExplorationCamera::Initialize  -  bound to protagonist '%s'. "
             "Starting position: %s."),
        *ProtagonistPawn->GetName(),
        *CurrentCameraPosition.ToString());
}


// =============================================================================
// BUILDING TRANSITIONS
// =============================================================================

void AVExplorationCamera::TransitionToInterior()
{
    // Ignore if we're already in an interior and not transitioning away from it.
    if (bTransitionToInterior && !bIsTransitioning)
    {
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("AVExplorationCamera::TransitionToInterior  -  starting interior transition."));

    bTransitionToInterior = true;
    bIsTransitioning      = true;
    TransitionProgress    = 0.0f;

    // The lerp in Tick will animate from ExteriorFollowOffset → InteriorFollowOffset.
}

void AVExplorationCamera::TransitionToExterior()
{
    // Ignore if we're already exterior and not transitioning away.
    if (!bTransitionToInterior && !bIsTransitioning)
    {
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("AVExplorationCamera::TransitionToExterior  -  starting exterior transition."));

    bTransitionToInterior = false;
    bIsTransitioning      = true;
    TransitionProgress    = 0.0f;

    // The lerp in Tick will animate from InteriorFollowOffset → ExteriorFollowOffset.
}
