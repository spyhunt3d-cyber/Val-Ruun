#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "IVInteractable.generated.h"

// Forward declaration — full header in the .cpp files that use the controller.
class AVValdruunPlayerController;


/**
 * UVInteractable / IVInteractable
 *
 * The interaction contract every interactable object must implement.
 * Any AActor that wants to respond to the player's Interact input
 * (pressing the interact button when in range) inherits from IVInteractable.
 *
 * IMPLEMENTORS (Phase 18)
 * ────────────────────────
 *   AVInnInteractable     — inn keeper, rest/save/companion-swap
 *   AVNPCInteractable     — NPC with dialogue asset
 *   AVChestInteractable   — loot chest, item grant + opened flag
 *   AVLeyBeaconInteractable — Waystone beacon, unlocks fast travel
 *
 * HOW IT WORKS
 * ─────────────
 *   VInteractionComponent (on VProtagonist) scans nearby actors each tick.
 *   When the player presses Interact, it calls Execute_Interact() on the
 *   nearest actor in range. All the game logic lives in the implementor.
 *
 * BLUEPRINT SUPPORT
 * ──────────────────
 *   All three methods are BlueprintNativeEvent — implementors can override
 *   them in C++ (via _Implementation suffix) or in Blueprint (via the
 *   event graph). C++ implementors provide the _Implementation default.
 */

// UVInteractable is the UObject half required by UE5's UInterface system.
// It holds no logic — the logic lives in the IVInteractable C++ interface below.
UINTERFACE(MinimalAPI, BlueprintType, Blueprintable)
class UVInteractable : public UInterface
{
    GENERATED_BODY()
};

/**
 * IVInteractable — the actual interface your C++ class inherits from.
 *
 * Usage:
 *   class VALDRUUN_API AMyActor : public AActor, public IVInteractable
 *   {
 *       virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;
 *       virtual FText GetInteractPromptText_Implementation() const override;
 *       virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;
 *   };
 */
class VALDRUUN_API IVInteractable
{
    GENERATED_BODY()

public:

    /**
     * Called when the player presses Interact while this actor is the nearest
     * interactable within VInteractionComponent's search radius.
     *
     * All gameplay effects (dialogue, rest, item grant, beacon unlock) happen here.
     * UI confirmation dialogs should be triggered by firing a BlueprintImplementableEvent
     * on the implementor — the C++ should handle post-confirmation logic.
     *
     * @param Interactor  The player controller that triggered the interaction.
     *                    Use this to reach the protagonist pawn, inventory,
     *                    and other systems via GetGameInstance()->GetSubsystem<>().
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void Interact(AVValdruunPlayerController* Interactor);

    /**
     * Returns the short prompt text shown by VInteractionComponent when the
     * player is in range. Keep this to one or two words.
     *
     * Examples: "Talk", "Rest", "Open", "Activate"
     *
     * Implementations may return context-sensitive text (e.g. a chest already
     * opened returns "Empty" instead of "Open").
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    FText GetInteractPromptText() const;

    /**
     * Returns whether this interactable is currently usable.
     * VInteractionComponent calls this before showing the prompt — if false,
     * the prompt is not shown and Interact() will not be called.
     *
     * Use this to hide already-opened chests, locked doors, or NPCs mid-dialogue.
     *
     * @param Interactor  The player controller — may be used to check inventory
     *                    state, quest flags, or party composition.
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    bool CanInteract(AVValdruunPlayerController* Interactor) const;
};
