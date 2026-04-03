#include "VCombatCamera.h"

// UCameraComponent  -  the actual UE5 camera with FOV and post-process settings.
#include "Camera/CameraComponent.h"

// VGameConstants  -  all camera timing and distance constants.
#include "VGameConstants.h"

// Standard UE5 math for smooth interpolation (VInterpTo, Lerp, etc.).
#include "Math/UnrealMathUtility.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVCombatCamera::AVCombatCamera()
{
    // The combat camera uses Tick for smooth focus interpolation and Burst moves.
    PrimaryActorTick.bCanEverTick         = true;
    PrimaryActorTick.bStartWithTickEnabled = true;

    // Create the camera component as the root.
    CameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComponent"));
    SetRootComponent(CameraComponent);

    // Start with the standard FOV. Boss fights widen this via SetBossFightMode().
    CameraComponent->SetFieldOfView(ValdruunConstants::CameraExplorationFOV);

    // The combat camera uses the same isometric pitch as the exploration camera.
    // The pull-back is achieved by moving the actor further along the view vector,
    // not by changing the angle.
    SetActorRotation(FRotator(ValdruunConstants::CameraExplorationPitchDegrees, 0.0f, 0.0f));
}


// =============================================================================
// TICK
// =============================================================================

void AVCombatCamera::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // ── Boss phase transition beat ─────────────────────────────────────────
    // Runs through a two-stage sequence: pull back → push in.
    // Takes priority over turn focus and Burst moves.
    if (bPhaseTransitionActive)
    {
        if (PhaseTransitionStage == 0)
        {
            // Stage 0: pulling back.
            PhaseTransitionProgress = FMath::Min(1.0f,
                PhaseTransitionProgress + DeltaTime / ValdruunConstants::CameraBossPhaseTransitionPullBackTime);

            CurrentCameraPosition = FMath::Lerp(
                PhaseTransitionStartPosition,
                PhaseTransitionPullBackPosition,
                PhaseTransitionProgress);

            if (PhaseTransitionProgress >= 1.0f)
            {
                // Pull-back complete  -  start the push-in.
                PhaseTransitionStage    = 1;
                PhaseTransitionProgress = 0.0f;
            }
        }
        else
        {
            // Stage 1: pushing back to the base overview.
            PhaseTransitionProgress = FMath::Min(1.0f,
                PhaseTransitionProgress + DeltaTime / ValdruunConstants::CameraBossPhaseTransitionPushInTime);

            CurrentCameraPosition = FMath::Lerp(
                PhaseTransitionPullBackPosition,
                BaseOverviewPosition,
                PhaseTransitionProgress);

            if (PhaseTransitionProgress >= 1.0f)
            {
                // Transition complete.
                CurrentCameraPosition    = BaseOverviewPosition;
                bPhaseTransitionActive   = false;
                PhaseTransitionStage     = 0;
                PhaseTransitionProgress  = 0.0f;
            }
        }

        SetActorLocation(CurrentCameraPosition);
        return; // Phase transition takes full control of the camera this frame.
    }

    // ── Burst Phase pull-back ─────────────────────────────────────────────
    if (bBurstPullBackActive)
    {
        BurstMoveProgress = FMath::Min(1.0f,
            BurstMoveProgress + DeltaTime / ValdruunConstants::CameraBurstPullBackTime);

        CurrentCameraPosition = FMath::Lerp(
            CurrentCameraPosition,
            PreBurstPosition,
            BurstMoveProgress);

        if (BurstMoveProgress >= 1.0f)
        {
            CurrentCameraPosition = PreBurstPosition;
            bBurstPullBackActive  = false;
            BurstMoveProgress     = 0.0f;
        }

        SetActorLocation(CurrentCameraPosition);
        return;
    }

    // ── Burst Phase push-in ───────────────────────────────────────────────
    if (bBurstPushInActive)
    {
        BurstMoveProgress = FMath::Min(1.0f,
            BurstMoveProgress + DeltaTime / ValdruunConstants::CameraBurstPushInTime);

        CurrentCameraPosition = FMath::Lerp(
            PreBurstPosition,
            CurrentTargetPosition,
            BurstMoveProgress);

        if (BurstMoveProgress >= 1.0f)
        {
            CurrentCameraPosition = CurrentTargetPosition;
            bBurstPushInActive    = false;
            BurstMoveProgress     = 0.0f;
        }

        SetActorLocation(CurrentCameraPosition);
        return;
    }

    // ── Turn focus interpolation ──────────────────────────────────────────
    // Smoothly moves the camera toward the active character's position
    // over CameraFocusBlendTime seconds when a new turn begins.
    if (bIsFocusing)
    {
        FocusProgress = FMath::Min(1.0f,
            FocusProgress + DeltaTime / ValdruunConstants::CameraFocusBlendTime);

        CurrentCameraPosition = FMath::Lerp(
            FocusStartPosition,
            CurrentTargetPosition,
            FocusProgress);

        if (FocusProgress >= 1.0f)
        {
            CurrentCameraPosition = CurrentTargetPosition;
            bIsFocusing           = false;
            FocusProgress         = 0.0f;
        }

        SetActorLocation(CurrentCameraPosition);
    }
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void AVCombatCamera::InitializeForCombat(FVector BattleCenter)
{
    // Build the overview position from the battle center.
    // We apply the same isometric offset as the exploration camera,
    // then pull back further by CameraCombatPullbackDistance along the
    // view vector to fit all 3 battle rows.
    //
    // The view vector at -55 degrees pitch points roughly in the direction
    // (cos55°, 0, -sin55°) ≈ (0.574, 0, -0.819) in local space.
    // To pull BACK we move in the OPPOSITE direction: (-0.574, 0, +0.819).
    // Since we always face +X with a -55° pitch, backward along the view axis
    // is computed from the actor's forward vector negated.
    //
    // Simpler approach used here: we use the standard exploration offset
    // and add the pullback along the negative-forward direction of the camera.
    const FVector BaseOffset       = FVector(-500.0f, 0.0f, 715.0f); // same as exploration exterior
    const FVector PullbackDir      = -GetActorForwardVector();        // away from battle center
    const FVector PullbackOffset   = PullbackDir * ValdruunConstants::CameraCombatPullbackDistance;

    BaseOverviewPosition  = BattleCenter + BaseOffset + PullbackOffset;
    CurrentCameraPosition = BaseOverviewPosition;
    CurrentTargetPosition = BaseOverviewPosition;

    SetActorLocation(CurrentCameraPosition);

    UE_LOG(LogTemp, Log,
        TEXT("AVCombatCamera::InitializeForCombat  -  positioned at %s for battle at %s."),
        *CurrentCameraPosition.ToString(), *BattleCenter.ToString());
}


// =============================================================================
// TURN FOCUS
// =============================================================================

void AVCombatCamera::FocusOnCharacter(AActor* Character)
{
    // Ignore if a Burst Phase is active  -  Burst push-in has priority.
    // The camera will return to focus logic after the Burst ends.
    if (bBurstPushInActive || bBurstPullBackActive)
    {
        // Cache the focus target for after Burst ends.
        FocusTarget = Character;
        return;
    }

    if (!Character)
    {
        // Null character = return to overview.
        FocusTarget           = nullptr;
        FocusStartPosition    = CurrentCameraPosition;
        CurrentTargetPosition = BaseOverviewPosition;
        bIsFocusing           = true;
        FocusProgress         = 0.0f;
        return;
    }

    // Compute the position that centers this character on screen.
    // We keep the same height and angle but shift horizontally toward the character.
    // The camera moves to OverviewPosition + (Character.XY - BattleCenter.XY)
    // so the character is approximately centered without moving off the battle grid.
    const FVector CharacterLoc    = Character->GetActorLocation();
    const FVector FocusShift      = FVector(CharacterLoc.X - BaseOverviewPosition.X,
                                            CharacterLoc.Y - BaseOverviewPosition.Y,
                                            0.0f) * 0.4f; // 40% shift  -  not a hard center

    FocusTarget           = Character;
    FocusStartPosition    = CurrentCameraPosition;
    CurrentTargetPosition = BaseOverviewPosition + FocusShift;
    bIsFocusing           = true;
    FocusProgress         = 0.0f;
}


// =============================================================================
// BURST PHASE
// =============================================================================

void AVCombatCamera::StartBurstPushIn()
{
    // Record where we were before the push-in so we can pull back to it later.
    PreBurstPosition = CurrentCameraPosition;

    // Push toward the focus target if one is set, otherwise toward the center.
    FVector PushTarget = BaseOverviewPosition;
    if (FocusTarget.IsValid())
    {
        // Compute a position closer to the focused character.
        const FVector ToCharacter = (FocusTarget->GetActorLocation() - CurrentCameraPosition).GetSafeNormal();
        PushTarget = CurrentCameraPosition + ToCharacter * ValdruunConstants::CameraBurstPushInDistance;
    }

    CurrentTargetPosition = PushTarget;
    BurstMoveProgress     = 0.0f;
    bBurstPushInActive    = true;
    bBurstPullBackActive  = false;   // Cancel any pull-back in progress.

    UE_LOG(LogTemp, Log, TEXT("AVCombatCamera::StartBurstPushIn  -  pushing %.0f cm toward active character."),
        ValdruunConstants::CameraBurstPushInDistance);
}

void AVCombatCamera::StartBurstPullBack()
{
    // Pull back to the position before the push-in.
    // CurrentCameraPosition lerps back to PreBurstPosition in Tick.
    BurstMoveProgress    = 0.0f;
    bBurstPullBackActive = true;
    bBurstPushInActive   = false;   // Cancel push-in if still running.

    UE_LOG(LogTemp, Log, TEXT("AVCombatCamera::StartBurstPullBack  -  returning to pre-burst overview."));
}


// =============================================================================
// BOSS FIGHT
// =============================================================================

void AVCombatCamera::SetBossFightMode(bool bIsBoss)
{
    // Widen FOV for boss fights so large sprites fit without clipping.
    const float TargetFOV = bIsBoss
        ? ValdruunConstants::CameraBossFightFOV
        : ValdruunConstants::CameraExplorationFOV;

    CameraComponent->SetFieldOfView(TargetFOV);

    UE_LOG(LogTemp, Log,
        TEXT("AVCombatCamera::SetBossFightMode  -  FOV set to %.1f degrees (%s)."),
        TargetFOV, bIsBoss ? TEXT("Boss") : TEXT("Standard"));
}

void AVCombatCamera::StartPhaseTransition()
{
    // Cancel any in-progress transition before starting a new one.
    if (bPhaseTransitionActive)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVCombatCamera::StartPhaseTransition  -  called while a transition is already active. "
                 "Restarting from current position."));
    }

    // The pull-back position is directly behind the current view at extra distance.
    const FVector PullDir              = -GetActorForwardVector();
    PhaseTransitionStartPosition       = CurrentCameraPosition;
    PhaseTransitionPullBackPosition    = CurrentCameraPosition
                                        + PullDir * ValdruunConstants::CameraCombatPullbackDistance;

    PhaseTransitionStage    = 0;
    PhaseTransitionProgress = 0.0f;
    bPhaseTransitionActive  = true;

    UE_LOG(LogTemp, Log, TEXT("AVCombatCamera::StartPhaseTransition  -  boss phase transition camera beat started."));
}
