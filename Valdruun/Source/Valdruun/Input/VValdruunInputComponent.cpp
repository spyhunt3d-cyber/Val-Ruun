#include "VValdruunInputComponent.h"

// Enhanced Input subsystem lives on the Local Player  -  we need the ULocalPlayer
// and the UEnhancedInputLocalPlayerSubsystem to add/remove mapping contexts.
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "GameFramework/PlayerController.h"


// ─────────────────────────────────────────────────────────────────────────────
// MAPPING CONTEXT HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVValdruunInputComponent::AddMappingContext(
    APlayerController*         PlayerController,
    const UInputMappingContext* Context,
    int32                       Priority)
{
    // Guard: both parameters must be valid.
    if (!PlayerController)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVValdruunInputComponent::AddMappingContext  -  PlayerController is null."));
        return;
    }

    if (!Context)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVValdruunInputComponent::AddMappingContext  -  Context is null. "
                 "Check the VInputConfig DataAsset  -  ensure the relevant IMC_ slot is filled in."));
        return;
    }

    // Get the Enhanced Input subsystem from the player's Local Player object.
    // UEnhancedInputLocalPlayerSubsystem manages the stack of active mapping contexts.
    ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer();
    if (!LocalPlayer)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVValdruunInputComponent::AddMappingContext  -  "
                 "PlayerController has no LocalPlayer. Cannot add context."));
        return;
    }

    UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
        LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();

    if (!InputSubsystem)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVValdruunInputComponent::AddMappingContext  -  "
                 "UEnhancedInputLocalPlayerSubsystem not found on LocalPlayer."));
        return;
    }

    // Add the context. FModifyContextOptions::bForceImmediately ensures the context
    // is active on the very next input tick (important for combat-to-menu transitions
    // that need to be instant).
    FModifyContextOptions Options;
    Options.bForceImmediately = true;

    InputSubsystem->AddMappingContext(Context, Priority, Options);

    UE_LOG(LogTemp, Log,
        TEXT("UVValdruunInputComponent::AddMappingContext  -  added '%s' at priority %d."),
        *Context->GetName(), Priority);
}

void UVValdruunInputComponent::RemoveMappingContext(
    APlayerController*         PlayerController,
    const UInputMappingContext* Context)
{
    if (!PlayerController || !Context)
    {
        return; // Silent no-op for null inputs  -  callers don't need to guard.
    }

    ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer();
    if (!LocalPlayer)
    {
        return;
    }

    UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
        LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();

    if (!InputSubsystem)
    {
        return;
    }

    FModifyContextOptions Options;
    Options.bForceImmediately = true;

    InputSubsystem->RemoveMappingContext(Context, Options);

    UE_LOG(LogTemp, Log,
        TEXT("UVValdruunInputComponent::RemoveMappingContext  -  removed '%s'."),
        *Context->GetName());
}

void UVValdruunInputComponent::ClearAllMappingContexts(APlayerController* PlayerController)
{
    if (!PlayerController)
    {
        return;
    }

    ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer();
    if (!LocalPlayer)
    {
        return;
    }

    UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
        LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();

    if (!InputSubsystem)
    {
        return;
    }

    // Remove ALL active mapping contexts in one call.
    // Called before switching base contexts (e.g., Exploration → Combat)
    // to ensure no stale bindings remain active.
    InputSubsystem->ClearAllMappings();

    UE_LOG(LogTemp, Log,
        TEXT("UVValdruunInputComponent::ClearAllMappingContexts  -  all contexts cleared."));
}
