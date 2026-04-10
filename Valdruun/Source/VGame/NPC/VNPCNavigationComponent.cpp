#include "VNPCNavigationComponent.h"

#include "VNPCCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"                         // UNavigationSystemV1
#include "Blueprint/AIBlueprintHelperLibrary.h"       // SimpleMoveToLocation
#include "Kismet/GameplayStatics.h"                   // GetAllActorsWithTag
#include "Engine/World.h"
#include "Engine/TargetPoint.h"

// VAnimationStateComponent lives in Characters/
#include "Characters/VAnimationStateComponent.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVNPCNavigationComponent::UVNPCNavigationComponent()
{
    // Tick is enabled only while a move is in progress to check arrival.
    // All other time the component is idle and not ticking.
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVNPCNavigationComponent::BeginPlay()
{
    Super::BeginPlay();

    // Cache the owner as AVNPCCharacter for fast access in movement functions.
    CachedOwner = Cast<AVNPCCharacter>(GetOwner());

    if (!CachedOwner)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VNPCNavigationComponent [%s]: BeginPlay  -  owner is not "
                    "AVNPCCharacter. Navigation will be disabled."),
               *GetOwner()->GetName());
        return;
    }

    // Set the NPC's walk speed from this component's WalkSpeed property.
    // This overrides the CharacterMovement default so every NPC walks at the
    // designer-set pace rather than the character's default run speed.
    if (UCharacterMovementComponent* MoveComp =
            CachedOwner->GetCharacterMovement())
    {
        MoveComp->MaxWalkSpeed = WalkSpeed;

        // Enable RVO avoidance so NPCs navigate around each other naturally.
        // Designers still need to set bUseRVOAvoidance = true in the BP defaults
        // for crowd behaviour to activate — this just ensures the speed is ready.
        MoveComp->bUseRVOAvoidance = true;
    }
}

void UVNPCNavigationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Clean up any active move so we don't leave the movement component in
    // a moving state after the actor is destroyed.
    StopNavigation();

    Super::EndPlay(EndPlayReason);
}

void UVNPCNavigationComponent::TickComponent(
    float DeltaTime,
    ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // Tick is only enabled while bIsMoving is true. Check if we've arrived.
    if (!bIsMoving || bIsPaused || !CachedOwner)
    {
        return;
    }

    // Calculate flat distance (ignore height differences so NPCs don't "miss"
    // their destination on uneven terrain).
    const FVector OwnerLoc = CachedOwner->GetActorLocation();
    const FVector Delta    = PendingDestination - OwnerLoc;
    const float   Distance = FVector(Delta.X, Delta.Y, 0.0f).Size();

    if (Distance <= ArrivalTolerance)
    {
        OnArrived();
    }
}


// =============================================================================
// MOVEMENT INTERFACE
// =============================================================================

void UVNPCNavigationComponent::MoveToSchedulePosition(const FVScheduleSlot& Slot)
{
    // If the slot has no destination, the NPC should stay in place.
    if (Slot.LocationTag == NAME_None)
    {
        return;
    }

    // Don't restart a move to the same destination we're already heading to.
    if (bIsMoving && PendingDestinationTag == Slot.LocationTag)
    {
        return;
    }

    // Find the world-space location for this tag.
    FVector Destination = FVector::ZeroVector;
    if (!FindLocationForTag(Slot.LocationTag, Destination))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VNPCNavigationComponent [%s]: MoveToSchedulePosition  -  "
                    "no actor found with tag '%s'. "
                    "Place a Target Point or Actor with this tag in the level."),
               *GetOwner()->GetName(), *Slot.LocationTag.ToString());
        return;
    }

    // Store the new destination for tick-based arrival check and pause/resume.
    PendingDestination    = Destination;
    PendingDestinationTag = Slot.LocationTag;

    // If the NavMesh can't find a path, teleport the NPC to avoid it getting
    // stuck in the wrong place indefinitely. A warning tells the designer which
    // NavMesh area needs a rebuild or adjustment.
    if (!HasNavPathTo(Destination))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VNPCNavigationComponent [%s]: MoveToSchedulePosition  -  "
                    "no nav path to tag '%s' (loc: %s). "
                    "Teleporting NPC. Rebuild NavMesh in this zone to fix."),
               *GetOwner()->GetName(), *Slot.LocationTag.ToString(),
               *Destination.ToString());

        CachedOwner->SetActorLocation(Destination, /*bSweep=*/false);
        OnArrived();
        return;
    }

    // Start the walk.
    BeginMove(Destination);
}

void UVNPCNavigationComponent::PauseNavigation()
{
    if (!bIsMoving)
    {
        return;
    }

    bIsPaused = true;

    // Tell the movement component to stop immediately so the NPC stands still
    // during the dialogue rather than drifting toward its destination.
    if (CachedOwner)
    {
        CachedOwner->GetCharacterMovement()->StopMovementImmediately();
        SetWalkingAnimation(false);
    }

    UE_LOG(LogTemp, Verbose,
           TEXT("VNPCNavigationComponent [%s]: PauseNavigation  -  "
                "dialogue started; NPC stopped at current location. "
                "Destination '%s' preserved for resume."),
           *GetOwner()->GetName(), *PendingDestinationTag.ToString());
}

void UVNPCNavigationComponent::ResumeNavigation()
{
    // Nothing to resume if we weren't paused or had no active destination.
    if (!bIsPaused || PendingDestinationTag == NAME_None)
    {
        return;
    }

    bIsPaused = false;

    // If a valid pending destination still exists, restart the move.
    if (PendingDestination != FVector::ZeroVector && CachedOwner)
    {
        BeginMove(PendingDestination);

        UE_LOG(LogTemp, Verbose,
               TEXT("VNPCNavigationComponent [%s]: ResumeNavigation  -  "
                    "dialogue ended; resuming move to '%s'."),
               *GetOwner()->GetName(), *PendingDestinationTag.ToString());
    }
}

void UVNPCNavigationComponent::StopNavigation()
{
    if (!CachedOwner)
    {
        return;
    }

    // Halt character movement immediately.
    if (UCharacterMovementComponent* MoveComp = CachedOwner->GetCharacterMovement())
    {
        MoveComp->StopMovementImmediately();
    }

    bIsMoving = false;
    bIsPaused = false;
    PendingDestination    = FVector::ZeroVector;
    PendingDestinationTag = NAME_None;

    // Disable arrival-check tick until the next move begins.
    SetComponentTickEnabled(false);
    SetWalkingAnimation(false);
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

bool UVNPCNavigationComponent::FindLocationForTag(
    FName LocationTag, FVector& OutLocation) const
{
    UWorld* World = GetWorld();
    if (!World || LocationTag == NAME_None)
    {
        return false;
    }

    // Search all actors in the world for one whose Tags array contains LocationTag.
    // Designers place invisible Target Points (or any actor) with the correct tag
    // at each NPC anchor position in the city level.
    TArray<AActor*> FoundActors;
    UGameplayStatics::GetAllActorsWithTag(World, LocationTag, FoundActors);

    if (FoundActors.Num() == 0)
    {
        return false;
    }

    // Use the first match. If multiple actors share the tag, the NPC always goes
    // to the same one (deterministic). Log if there are multiple matches so the
    // designer can clean up ambiguous tags.
    if (FoundActors.Num() > 1)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VNPCNavigationComponent [%s]: FindLocationForTag  -  "
                    "tag '%s' matched %d actors. Using the first one. "
                    "Make location tags unique per anchor point."),
               *GetOwner()->GetName(), *LocationTag.ToString(), FoundActors.Num());
    }

    OutLocation = FoundActors[0]->GetActorLocation();
    return true;
}

bool UVNPCNavigationComponent::HasNavPathTo(const FVector& Destination) const
{
    if (!CachedOwner)
    {
        return false;
    }

    UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!NavSys)
    {
        // If there's no navigation system at all, fall back to teleport.
        return false;
    }

    // FindPathToLocationSynchronously returns a valid path object even on failure;
    // check the IsValid flag on the result to confirm a path actually exists.
    const ANavigationData* NavData = NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);
    if (!NavData)
    {
        return false;
    }

    FPathFindingQuery Query(CachedOwner, *NavData,
                            CachedOwner->GetActorLocation(), Destination);
    const FPathFindingResult Result = NavSys->FindPathSync(Query);

    return Result.IsSuccessful();
}

void UVNPCNavigationComponent::BeginMove(const FVector& Destination)
{
    if (!CachedOwner)
    {
        return;
    }

    bIsMoving = true;
    bIsPaused = false;

    // UAIBlueprintHelperLibrary::SimpleMoveToLocation works on any ACharacter
    // with a CharacterMovementComponent. It uses the NavMesh path internally.
    UAIBlueprintHelperLibrary::SimpleMoveToLocation(
        CachedOwner->GetController(), Destination);

    // Enable tick so we can detect arrival in TickComponent.
    SetComponentTickEnabled(true);

    // Tell the animation component to switch to walking state.
    SetWalkingAnimation(true);
}

void UVNPCNavigationComponent::OnArrived()
{
    if (CachedOwner)
    {
        // Snap the NPC exactly to the destination. SimpleMoveToLocation stops
        // within ArrivalTolerance, which could leave a small positional gap.
        // The snap keeps anchored NPCs at their exact authored positions.
        CachedOwner->SetActorLocation(PendingDestination, /*bSweep=*/false);
    }

    bIsMoving = false;
    SetComponentTickEnabled(false);
    SetWalkingAnimation(false);

    // Broadcast so VNPCScheduleExecutor and Blueprint listeners know the NPC arrived.
    const FName ArrivedTag = PendingDestinationTag;
    OnMoveCompleted.Broadcast(ArrivedTag);

    UE_LOG(LogTemp, Verbose,
           TEXT("VNPCNavigationComponent [%s]: OnArrived  -  "
                "reached destination tag '%s'."),
           *GetOwner()->GetName(), *ArrivedTag.ToString());
}

void UVNPCNavigationComponent::SetWalkingAnimation(bool bWalking)
{
    if (!CachedOwner)
    {
        return;
    }

    // VAnimationStateComponent is the animation driver for all characters.
    // We set MovementSpeed to WalkSpeed (or 0) so DetermineCurrentState()
    // resolves to Walk or Idle on the next UpdateFromCharacter() call.
    // Blueprint calls UpdateFromCharacter() at turn events — for world NPCs
    // we write MovementSpeed directly and expect Blueprint to call it.
    UVAnimationStateComponent* AnimComp =
        CachedOwner->FindComponentByClass<UVAnimationStateComponent>();

    if (!AnimComp)
    {
        // VAnimationStateComponent is optional for NPCs — not all NPC types
        // have it (generic ambient NPCs may be static meshes, not Spine rigs).
        return;
    }

    // Write MovementSpeed — DetermineCurrentState() picks Walk if > WalkSpeedThreshold.
    // We use the actual WalkSpeed value so the threshold check always passes cleanly.
    AnimComp->MovementSpeed = bWalking ? WalkSpeed : 0.0f;
}
