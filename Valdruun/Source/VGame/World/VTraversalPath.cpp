// VTraversalPath.cpp
// Phase 80 — Guided Traversal System

#include "World/VTraversalPath.h"
#include "Components/SplineComponent.h"

AVTraversalPath::AVTraversalPath()
{
    // This actor is pure data — no game logic in Tick. Keep it disabled.
    PrimaryActorTick.bCanEverTick = false;

    // Root component must exist before attaching the spline.
    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    // PathSpline is the single source of truth for where the protagonist walks.
    // Brenden adds keypoints in the level editor. Start = trigger position; End = arrival.
    PathSpline = CreateDefaultSubobject<USplineComponent>(TEXT("PathSpline"));
    PathSpline->SetupAttachment(Root);
}

FVector AVTraversalPath::GetPositionAtProgress(float Alpha) const
{
    // Clamp to prevent out-of-spline sampling if the manager overshoots slightly.
    const float ClampedAlpha = FMath::Clamp(Alpha, 0.0f, 1.0f);

    // Distance-based sampling keeps linear visual speed constant regardless of how
    // many spline keyframes Brenden places and how unevenly he spaces them.
    const float SplineLength = PathSpline->GetSplineLength();
    const float Distance = ClampedAlpha * SplineLength;

    return PathSpline->GetWorldLocationAtDistanceAlongSpline(Distance);
}

bool AVTraversalPath::IsGalbornBonusPath() const
{
    // Only wind-related traversal types benefit from the Galeborn secondary passive.
    // Climbing paths, ice ledges, etc. are physically constrained — wind speed is irrelevant.
    return PathType == EVTraversalPathType::WindCurrent
        || PathType == EVTraversalPathType::RopeBridge;
}
