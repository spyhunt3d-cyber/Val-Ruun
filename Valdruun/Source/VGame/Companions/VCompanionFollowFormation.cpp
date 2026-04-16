#include "Companions/VCompanionFollowFormation.h"
#include "Characters/VProtagonist.h"
#include "NavigationSystem.h"           // UNavigationSystemV1
#include "Blueprint/AIBlueprintHelperLibrary.h"  // SimpleMoveToLocation
#include "VGameConstants.h"

using namespace ValdruunConstants;

// ─────────────────────────────────────────────────────────────────────────────
// CONSTRUCTION
// ─────────────────────────────────────────────────────────────────────────────

UVCompanionFollowFormation::UVCompanionFollowFormation()
{
    // Tick is driven by AVCompanion::Tick() directly — do NOT enable primary tick
    // here. Enabling it would cause a double-tick every frame.
    // COMPONENT_TICK_DISCIPLINE: off at construction, no SetComponentTickEnabled needed.
    PrimaryComponentTick.bCanEverTick = false;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}


// ─────────────────────────────────────────────────────────────────────────────
// INITIALIZATION
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionFollowFormation::InitializeForProtagonist(
    AVProtagonist* Protagonist, int32 InPartySlot)
{
    if (!Protagonist)
    {
        UE_LOG(LogTemp, Error,
            TEXT("VCompanionFollowFormation::InitializeForProtagonist — protagonist is null."));
        return;
    }

    CachedProtagonist = Protagonist;

    // Clamp slot to [0, 1] — the formation spec only defines two offsets.
    if (InPartySlot > 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VCompanionFollowFormation::InitializeForProtagonist — "
                 "slot index %d exceeds maximum of 1. Clamped to 1."),
            InPartySlot);
        PartySlotIndex = 1;
    }
    else
    {
        PartySlotIndex = FMath::Max(0, InPartySlot);
    }

    // Reset transient state on re-initialization (e.g. after returning from bench).
    NavFailTimer          = 0.0f;
    FollowLagAccumulator  = 0.0f;
    bProtagonistWasMoving = false;
}

void UVCompanionFollowFormation::Deinitialize()
{
    // Explicitly clear the weak pointer so the next call to TickFollow() bails
    // early if called before the component is removed.
    CachedProtagonist = nullptr;
    NavFailTimer      = 0.0f;
}


// ─────────────────────────────────────────────────────────────────────────────
// FORMATION CONTROL
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionFollowFormation::SetFormationType(EVFormationType NewType)
{
    if (NewType == CurrentFormationType)
    {
        return; // No-op — avoid spurious delegate broadcasts
    }

    CurrentFormationType = NewType;
    OnFormationTypeChanged.Broadcast(NewType);
}

bool UVCompanionFollowFormation::IsEmergencyTeleportPending() const
{
    // A teleport is "pending" once we've been failing for more than half the timeout.
    return NavFailTimer > (FollowFormationTeleportSeconds * 0.5f);
}


// ─────────────────────────────────────────────────────────────────────────────
// TICK ENTRY POINT
// ─────────────────────────────────────────────────────────────────────────────

void UVCompanionFollowFormation::TickFollow(float DeltaTime)
{
    // Bail immediately if the protagonist has been GC'd (e.g. level transition).
    AVProtagonist* Protagonist = CachedProtagonist.Get();
    if (!Protagonist)
    {
        return;
    }

    // ── Auto narrow-corridor detection ────────────────────────────────────
    // Switch to SingleFile when in a corridor narrower than the threshold.
    // Only switch Loose → SingleFile automatically; never auto-switch back
    // (Blueprint or SetFormationType() handles that manually).
    if (CurrentFormationType == EVFormationType::Loose && DetectNarrowCorridor())
    {
        SetFormationType(EVFormationType::SingleFile);
    }

    // ── Follow lag ────────────────────────────────────────────────────────
    const bool bIsProtagonistMoving = !Protagonist->GetVelocity().IsNearlyZero();

    if (bIsProtagonistMoving)
    {
        FollowLagAccumulator += DeltaTime;
    }
    else
    {
        // Protagonist stopped — reset lag accumulator.
        FollowLagAccumulator = 0.0f;

        // Detect transition from moving → stopped so the companion can
        // idle-snap to face the protagonist's forward direction.
        if (bProtagonistWasMoving)
        {
            // Set companion facing to protagonist's forward direction.
            // Blueprint animation already handles idle idle-align via rotation
            // but we snap the actor rotation here for correctness.
            AActor* Owner = GetOwner();
            if (Owner)
            {
                Owner->SetActorRotation(Protagonist->GetActorRotation());
            }
        }
    }

    bProtagonistWasMoving = bIsProtagonistMoving;

    // Only follow once the lag has built up enough to confirm intentional movement.
    if (!bIsProtagonistMoving || FollowLagAccumulator < FollowFormationFollowLagSeconds)
    {
        return;
    }

    // ── Navigation move ───────────────────────────────────────────────────
    const FVector WorldTarget = GetTargetFormationOffset();

    // Check if we're already close enough to the target (arrival tolerance).
    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    const float DistanceSq = FVector::DistSquared(Owner->GetActorLocation(), WorldTarget);
    if (DistanceSq <= FMath::Square(FollowFormationArrivalTolerance))
    {
        // Already at the target — reset nav-fail timer since we're positioned correctly.
        NavFailTimer = 0.0f;
        return;
    }

    // Request a NavMesh path via AIBlueprintHelperLibrary (same as VNPCNavigationComponent).
    AController* OwnerController = Cast<APawn>(Owner) ? Cast<APawn>(Owner)->GetController() : nullptr;
    if (OwnerController)
    {
        UAIBlueprintHelperLibrary::SimpleMoveToLocation(OwnerController, WorldTarget);
        // Path requested successfully — reset the nav-fail counter.
        NavFailTimer = 0.0f;
    }
    else
    {
        // No controller found (e.g. AI controller not assigned yet) — accumulate fail time.
        NavFailTimer += DeltaTime;

        if (NavFailTimer >= FollowFormationTeleportSeconds)
        {
            // Emergency teleport: snap companion directly to formation position.
            // This fires when NavMesh has been unavailable for too long —
            // log a Warning so designers can check for missing NavMesh volumes.
            UE_LOG(LogTemp, Warning,
                TEXT("VCompanionFollowFormation::TickFollow — NavMesh failure for %.1f s on "
                     "companion %s. Emergency-teleporting to formation target."),
                NavFailTimer,
                *GetOwner()->GetName());

            Owner->SetActorLocation(WorldTarget, /*bSweep=*/false);
            NavFailTimer = 0.0f;
        }
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

FVector UVCompanionFollowFormation::GetTargetFormationOffset() const
{
    AVProtagonist* Protagonist = CachedProtagonist.Get();
    if (!Protagonist)
    {
        return FVector::ZeroVector;
    }

    // Build the local-space offset for this slot in the current formation.
    // Positive Y = protagonist's right, negative Y = protagonist's left.
    // Negative X = behind the protagonist.
    FVector LocalOffset = FVector::ZeroVector;

    switch (CurrentFormationType)
    {
    case EVFormationType::SingleFile:
        // Stack directly behind.
        LocalOffset.X = -(PartySlotIndex == 0
            ? FollowFormationSingleSlot0Behind
            : FollowFormationSingleSlot1Behind);
        LocalOffset.Y = 0.0f;
        break;

    case EVFormationType::Loose:
    case EVFormationType::VFormation: // VFormation reserved — behaves as Loose.
    default:
        // Spread left/right behind the protagonist.
        LocalOffset.X = -(PartySlotIndex == 0
            ? FollowFormationLooseSlot0Behind
            : FollowFormationLooseSlot1Behind);
        // Slot 0 is to the right (+Y), slot 1 is to the left (-Y).
        LocalOffset.Y = (PartySlotIndex == 0)
            ?  FollowFormationLooseSlot0Right
            : -FollowFormationLooseSlot1Left;
        break;
    }

    // Convert local offset to world space using the protagonist's rotation matrix.
    // This ensures offsets rotate correctly as the protagonist turns.
    const FRotationMatrix RotMatrix(Protagonist->GetActorRotation());
    const FVector WorldOffset = RotMatrix.TransformVector(LocalOffset);

    return Protagonist->GetActorLocation() + WorldOffset;
}

bool UVCompanionFollowFormation::DetectNarrowCorridor() const
{
    AVProtagonist* Protagonist = CachedProtagonist.Get();
    if (!Protagonist)
    {
        return false;
    }

    UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld());
    if (!NavSys)
    {
        return false;
    }

    // Project two lateral test points from the protagonist's position.
    // If either point falls off the NavMesh at half the narrow threshold radius,
    // the corridor is too narrow for Loose formation.
    const float TestRadius = FollowFormationNavNarrowThreshold * 0.5f;
    const FVector ProtagonistPos = Protagonist->GetActorLocation();

    // Right test point (+Y in protagonist local space).
    const FRotationMatrix RotMatrix(Protagonist->GetActorRotation());
    const FVector RightOffset = RotMatrix.TransformVector(FVector(0.0f,  TestRadius, 0.0f));
    const FVector LeftOffset  = RotMatrix.TransformVector(FVector(0.0f, -TestRadius, 0.0f));

    FNavLocation RightNavLoc, LeftNavLoc;
    const bool bRightOnNav = NavSys->ProjectPointToNavigation(
        ProtagonistPos + RightOffset, RightNavLoc, FVector(TestRadius, TestRadius, 200.0f));
    const bool bLeftOnNav  = NavSys->ProjectPointToNavigation(
        ProtagonistPos + LeftOffset,  LeftNavLoc,  FVector(TestRadius, TestRadius, 200.0f));

    // If either side fails to project to NavMesh, the corridor is narrow.
    return !bRightOnNav || !bLeftOnNav;
}
