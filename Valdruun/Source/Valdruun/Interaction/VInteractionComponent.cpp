#include "VInteractionComponent.h"

// IVInteractable  -  the interface contract we check actors against.
#include "Interaction/IVInteractable.h"

// AVValdruunPlayerController  -  we bind to its OnInteract delegate
// and pass it as the Interactor argument to Execute_Interact.
#include "Input/VPlayerController.h"

// VGameConstants  -  InteractionSearchRadius.
#include "VGameConstants.h"

// UGameplayStatics::GetAllActorsWithInterface  -  finds all IVInteractable actors in the level.
#include "Kismet/GameplayStatics.h"

// APlayerController and GetWorld() helpers.
#include "GameFramework/PlayerController.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVInteractionComponent::UVInteractionComponent()
{
    // We must tick to continuously check for the nearest interactable.
    PrimaryComponentTick.bCanEverTick    = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void UVInteractionComponent::BeginPlay()
{
    Super::BeginPlay();

    // Find the owning player controller and bind to its Interact input delegate.
    // We use the first player controller since Valdruun is single-player.
    APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);

    if (VPC)
    {
        // When the player presses Interact (bound in IMC_Exploration), HandleInteractInput fires.
        VPC->OnInteract.AddDynamic(this, &UVInteractionComponent::HandleInteractInput);
        CachedController = VPC;
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInteractionComponent [%s]: BeginPlay  -  could not find AVValdruunPlayerController. "
                 "Interaction input will not be bound. "
                 "Ensure PlayerControllerClass is set to BP_VPlayerController in Project Settings."),
            *GetOwner()->GetName());
    }
}

void UVInteractionComponent::TickComponent(
    float                        DeltaTime,
    ELevelTick                   TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // Find the nearest valid interactable this frame.
    AActor* NearestActor = FindNearestInteractable();

    // Check if the result changed from the previous frame.
    const AActor* PreviousActor = CurrentInteractable.Get();

    if (NearestActor != PreviousActor)
    {
        CurrentInteractable = NearestActor;

        if (NearestActor)
        {
            // A new interactable entered range  -  show the prompt.
            // GetInteractPromptText() calls the interface method via Execute_ (UE5 pattern).
            const FText PromptText = IVInteractable::Execute_GetInteractPromptText(NearestActor);
            OnInteractableFound(NearestActor, PromptText);
        }
        else
        {
            // No interactable in range  -  hide the prompt.
            OnInteractableLost();
        }
    }
}


// =============================================================================
// QUERY
// =============================================================================

bool UVInteractionComponent::HasInteractableInRange() const
{
    return CurrentInteractable.IsValid();
}

FText UVInteractionComponent::GetCurrentPromptText() const
{
    if (!CurrentInteractable.IsValid())
    {
        return FText::GetEmpty();
    }

    // Execute_ prefix is UE5's way to safely call a BlueprintNativeEvent interface method.
    return IVInteractable::Execute_GetInteractPromptText(CurrentInteractable.Get());
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

AActor* UVInteractionComponent::FindNearestInteractable() const
{
    if (!GetOwner() || !GetWorld())
    {
        return nullptr;
    }

    // Collect all actors in the level that implement IVInteractable.
    // This is a simple O(n) search across all interactable actors.
    // In a typical level this list is small (< ~30 actors), so performance is fine.
    // If the level has a very large number of interactables a spatial query would
    // be more efficient  -  flag this for optimization if needed (Phase 56 or later).
    TArray<AActor*> InteractableActors;
    UGameplayStatics::GetAllActorsWithInterface(
        GetWorld(),
        UVInteractable::StaticClass(),
        InteractableActors);

    const FVector OwnerLocation = GetOwner()->GetActorLocation();
    const float   RadiusSq      = ValdruunConstants::InteractionSearchRadius
                                 * ValdruunConstants::InteractionSearchRadius;

    AActor* Nearest       = nullptr;
    float   NearestDistSq = FLT_MAX;

    for (AActor* Actor : InteractableActors)
    {
        if (!Actor)
        {
            continue;
        }

        // Distance check  -  must be within the search radius.
        const float DistSq = FVector::DistSquared(OwnerLocation, Actor->GetActorLocation());
        if (DistSq > RadiusSq)
        {
            continue;
        }

        // Availability check  -  respects the actor's own CanInteract logic
        // (e.g. already-opened chests, actors mid-dialogue, locked doors).
        if (!CachedController.IsValid())
        {
            continue;
        }

        const bool bCanInteract = IVInteractable::Execute_CanInteract(Actor, CachedController.Get());
        if (!bCanInteract)
        {
            continue;
        }

        // Keep the nearest qualifying actor.
        if (DistSq < NearestDistSq)
        {
            NearestDistSq = DistSq;
            Nearest       = Actor;
        }
    }

    return Nearest;
}

void UVInteractionComponent::HandleInteractInput()
{
    // Only fire if there is a valid interactable and controller.
    if (!CurrentInteractable.IsValid())
    {
        return;
    }

    if (!CachedController.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVInteractionComponent [%s]: HandleInteractInput  -  CachedController is invalid. "
                 "Cannot call Interact."),
            *GetOwner()->GetName());
        return;
    }

    // Execute_Interact is UE5's safe way to call a BlueprintNativeEvent interface method
    // from C++. It dispatches to the Blueprint or C++ implementation on the target actor.
    IVInteractable::Execute_Interact(CurrentInteractable.Get(), CachedController.Get());
}
