#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VInteractionComponent.generated.h"

// Forward declarations — full headers in .cpp.
class AVValdruunPlayerController;


/**
 * UVInteractionComponent
 *
 * Attached to AVProtagonist. Manages the full interaction flow:
 *   1. Scans nearby actors each tick to find the nearest IVInteractable.
 *   2. Shows an interaction prompt when one is in range.
 *   3. Calls Interact() on it when the player presses the Interact input.
 *
 * DETECTION
 * ──────────
 *   Each tick, UGameplayStatics::GetAllActorsWithInterface is used to find
 *   every IVInteractable in the level. The list is then filtered to actors
 *   within InteractionSearchRadius (VGameConstants — 150 cm by default).
 *   The nearest valid actor becomes the active interactable.
 *
 *   This approach is simple and correct for a level scale where the total
 *   number of interactable actors is small (< 100). For very large open-world
 *   levels a spatial grid or proximity trigger would be more efficient.
 *
 * PROMPT
 * ───────
 *   When a new interactable enters range, OnInteractableFound fires so Blueprint
 *   (BP_VProtagonist or the HUD) can show the prompt widget with the correct text.
 *   When the player moves out of range, OnInteractableLost fires to hide it.
 *
 * SETUP
 * ──────
 *   This component is created by AVProtagonist in its constructor.
 *   No manual setup is required — it binds to the PlayerController's OnInteract
 *   delegate automatically in BeginPlay.
 */
UCLASS(ClassGroup = "Valdruun", meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVInteractionComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVInteractionComponent();

protected:

    virtual void BeginPlay() override;

    /**
     * Scans for the nearest interactable within InteractionSearchRadius every frame.
     * Updates CurrentInteractable and fires prompt events when the result changes.
     */
    virtual void TickComponent(
        float                        DeltaTime,
        ELevelTick                   TickType,
        FActorComponentTickFunction* ThisTickFunction) override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if there is a valid interactable currently in range.
     * Blueprint can query this to conditionally show/hide UI elements.
     */
    UFUNCTION(BlueprintPure, Category = "Interaction")
    bool HasInteractableInRange() const;

    /**
     * Returns the prompt text of the current interactable, or an empty FText
     * if nothing is in range. Blueprint uses this to populate the prompt widget.
     */
    UFUNCTION(BlueprintPure, Category = "Interaction")
    FText GetCurrentPromptText() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS (fired by C++, implemented in Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the player enters range of an interactable for the first time
     * (or when the nearest interactable changes).
     * Blueprint shows the interaction prompt widget.
     *
     * @param Interactable  The actor the player can interact with.
     * @param PromptText    Short label to display (e.g. "Talk", "Open", "Rest").
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    void OnInteractableFound(AActor* Interactable, const FText& PromptText);

    /**
     * Fired when the player moves out of range of all interactables, or when
     * the active interactable becomes invalid (destroyed, already opened, etc.).
     * Blueprint hides the interaction prompt widget.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    void OnInteractableLost();


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The interactable actor the player is currently closest to.
     * Null when no interactable is in range.
     * Updated every tick by ScanForInteractable().
     */
    TWeakObjectPtr<AActor> CurrentInteractable;

    /**
     * Cached reference to the player controller. Set in BeginPlay and used
     * to call Execute_Interact on CurrentInteractable.
     */
    TWeakObjectPtr<AVValdruunPlayerController> CachedController;


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Scans all IVInteractable actors in the level and returns the nearest
     * one within InteractionSearchRadius that passes CanInteract().
     * Returns null if no valid interactable is found.
     */
    AActor* FindNearestInteractable() const;

    /**
     * Bound to AVValdruunPlayerController::OnInteract in BeginPlay.
     * Calls Execute_Interact on CurrentInteractable if one is in range.
     */
    UFUNCTION()
    void HandleInteractInput();
};
