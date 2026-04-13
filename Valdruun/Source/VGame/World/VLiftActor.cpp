// VLiftActor.cpp
// Phase 80 — Guided Traversal System

#include "World/VLiftActor.h"
#include "World/VTraversalPath.h"
#include "World/VTraversalManager.h"
#include "Characters/VProtagonist.h"
#include "Input/VPlayerController.h"
#include "VGameConstants.h"

AVLiftActor::AVLiftActor()
{
    // Tick is enabled only while the lift is in motion (Ascending or Descending).
    // We set bCanEverTick = true so we CAN enable it at runtime, but it starts disabled.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
}

// ---------------------------------------------------------------------------
// Tick — only active while bLiftMoving
// ---------------------------------------------------------------------------

void AVLiftActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // Guard — should not be ticking if not moving, but defensive check costs nothing.
    if (!bLiftMoving)
    {
        SetActorTickEnabled(false);
        return;
    }

    // Advance progress.
    LiftProgress += DeltaTime / EffectiveMovementDuration;

    if (LiftProgress >= 1.0f)
    {
        LiftProgress = 1.0f;

        // Determine which state we just completed and arrive.
        const EVLiftState ArrivedState = (LiftState == EVLiftState::Ascending)
            ? EVLiftState::AtTop
            : EVLiftState::AtBottom;

        OnArrivalComplete(ArrivedState);
        return;
    }

    // Interpolate platform mesh position between start and end platforms.
    // Alpha is the same normalized progress value used for the spline in VTraversalManager.
    const FVector Start = (LiftState == EVLiftState::Ascending) ? BottomPosition : TopPosition;
    const FVector End   = (LiftState == EVLiftState::Ascending) ? TopPosition    : BottomPosition;

    SetActorLocation(FMath::Lerp(Start, End, LiftProgress));

    // Notify Blueprint for SFX, camera shake intensity, etc.
    OnLiftMovementTick.Broadcast(LiftProgress);
}

// ---------------------------------------------------------------------------
// ActivateLift
// ---------------------------------------------------------------------------

void AVLiftActor::ActivateLift(AVValdruunPlayerController* PC)
{
    // Guard: lift is already moving — player clicked twice or trigger misfired.
    if (bLiftMoving)
    {
        UE_LOG(LogTemp, Warning, TEXT("VLiftActor '%s': ActivateLift called while already moving."),
            *GetName());
        return;
    }

    // Guard: no path assigned.
    if (!IsValid(LiftPath))
    {
        UE_LOG(LogTemp, Warning, TEXT("VLiftActor '%s': LiftPath is not set."), *GetName());
        return;
    }

    // Determine direction from current state.
    const bool bAscending = (LiftState == EVLiftState::AtBottom);
    BeginMovement(bAscending ? EVLiftState::Ascending : EVLiftState::Descending, PC);
}

// ---------------------------------------------------------------------------
// BeginMovement — private
// ---------------------------------------------------------------------------

void AVLiftActor::BeginMovement(EVLiftState TargetState, AVValdruunPlayerController* PC)
{
    LiftState = TargetState;
    LiftProgress = 0.0f;
    bLiftMoving = true;

    const bool bAscending = (TargetState == EVLiftState::Ascending);
    EffectiveMovementDuration = ResolveMovementDuration(bAscending);

    // Enable Tick for this movement phase.
    SetActorTickEnabled(true);

    // Start protagonist traversal via VTraversalManager.
    // The spline in LiftPath matches the platform's visual travel path.
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    AVProtagonist* Protagonist = Cast<AVProtagonist>(Pawn);

    if (Protagonist)
    {
        UVTraversalManager* TraversalManager = GetGameInstance()->GetSubsystem<UVTraversalManager>();
        if (TraversalManager)
        {
            TraversalManager->StartTraversal(LiftPath, Protagonist);
        }
        else
        {
            UE_LOG(LogTemp, Error, TEXT("VLiftActor '%s': Could not find UVTraversalManager."),
                *GetName());
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VLiftActor '%s': ActivateLift called without a valid "
            "AVProtagonist — protagonist will not move along the spline."), *GetName());
    }

    OnLiftMovementStarted.Broadcast(LiftState, EffectiveMovementDuration);

    UE_LOG(LogTemp, Log, TEXT("VLiftActor '%s': Movement started — %s, Duration=%.2f"),
        *GetName(),
        bAscending ? TEXT("Ascending") : TEXT("Descending"),
        EffectiveMovementDuration);
}

// ---------------------------------------------------------------------------
// OnArrivalComplete — private
// ---------------------------------------------------------------------------

void AVLiftActor::OnArrivalComplete(EVLiftState ArrivedState)
{
    // Snap exactly to the platform position (eliminates float drift).
    const FVector SnapPos = (ArrivedState == EVLiftState::AtTop) ? TopPosition : BottomPosition;
    SetActorLocation(SnapPos);

    // Transition to the resting state.
    LiftState    = ArrivedState;
    bLiftMoving  = false;
    LiftProgress = 0.0f;

    // Stop ticking — the lift is idle.
    SetActorTickEnabled(false);

    OnLiftArrived.Broadcast(ArrivedState);

    UE_LOG(LogTemp, Log, TEXT("VLiftActor '%s': Arrived at %s."),
        *GetName(),
        (ArrivedState == EVLiftState::AtTop) ? TEXT("Top") : TEXT("Bottom"));
}

// ---------------------------------------------------------------------------
// ResolveMovementDuration — private
// ---------------------------------------------------------------------------

float AVLiftActor::ResolveMovementDuration(bool bAscending) const
{
    // Fallback duration if the path isn't set (shouldn't happen if ActivateLift guards properly).
    const float BaseDuration = IsValid(LiftPath)
        ? FMath::Max(LiftPath->TraversalDuration, 0.1f)
        : 5.0f;

    if (bAscending)
    {
        // Ascent is slower: divide duration by the multiplier (0.5 → 2× longer).
        // TraversalLiftAscendMultiplier = 0.5f
        return BaseDuration / ValdruunConstants::TraversalLiftAscendMultiplier;
    }
    else
    {
        // Descent is at base speed.
        // TraversalLiftDescendMultiplier = 1.0f (adjustable without recompile)
        return BaseDuration * ValdruunConstants::TraversalLiftDescendMultiplier;
    }
}
