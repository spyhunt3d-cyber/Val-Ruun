#pragma once

#include "CoreMinimal.h"
#include "EnhancedInputComponent.h"
#include "VValdruunInputComponent.generated.h"

// Forward declaration — full header pulled into .cpp.
class UInputAction;
class UInputMappingContext;


/**
 * UVValdruunInputComponent
 *
 * Valdruun's custom Enhanced Input component. Replaces the default
 * UEnhancedInputComponent on VPlayerController.
 *
 * WHY A CUSTOM COMPONENT?
 * ────────────────────────
 * UEnhancedInputComponent::BindAction<> crashes if the action pointer is null
 * (e.g., the designer forgot to fill in a slot in the VInputConfig data asset).
 * This class wraps BindAction with a null-check so missing actions log a clear
 * error instead of crashing, making designer-side mistakes easier to diagnose.
 *
 * It also provides static helpers for adding/removing mapping contexts so
 * VPlayerController doesn't need to repeat the subsystem-lookup boilerplate.
 *
 * USAGE
 * ──────
 * In Project Settings → Input → Default Input Component Class → VValdruunInputComponent.
 * Or set InputComponentClass = UVValdruunInputComponent::StaticClass() in
 * AVValdruunPlayerController's constructor.
 *
 * GDD reference:       § 3.1 — ATB+ action economy
 * ARCHITECTURE.md ref: § 1 — Module dependencies (EnhancedInput)
 */
UCLASS(meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVValdruunInputComponent : public UEnhancedInputComponent
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SAFE ACTION BINDING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bind an input action to a member function, with a null-check on the action.
     *
     * Logs an error and skips the bind if Action is null (e.g., the designer
     * left the slot empty in VInputConfig). This prevents a hard crash and
     * gives a clear error message pointing to the missing asset.
     *
     * Template parameters:
     *   UserClass  — The class that owns the callback function.
     *   FuncType   — The member function pointer type (deduced automatically).
     *
     * @param Action      The input action to bind (from VInputConfig).
     * @param TriggerEvent When to fire: Started, Triggered, Completed, Canceled.
     * @param Object      The object whose member function will be called.
     * @param Func        Pointer to the member function on Object.
     */
    template<class UserClass, typename FuncType>
    void BindActionSafe(
        const UInputAction* Action,
        ETriggerEvent       TriggerEvent,
        UserClass*          Object,
        FuncType            Func)
    {
        // Guard: action must be set in the VInputConfig DataAsset.
        if (!Action)
        {
            UE_LOG(LogTemp, Error,
                TEXT("UVValdruunInputComponent::BindActionSafe — "
                     "Input action is null! Check the VInputConfig DataAsset in the editor "
                     "and ensure all required Input Action slots are filled in."));
            return;
        }

        // Delegate to the base class's typed BindAction.
        // ETriggerEvent controls when the callback fires relative to the hold/tap trigger.
        BindAction(Action, TriggerEvent, Object, Func);
    }


    // ─────────────────────────────────────────────────────────────────────
    // MAPPING CONTEXT HELPERS (static — callable without an instance)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Add a mapping context to the Enhanced Input subsystem for a player controller.
     *
     * The player controller's Local Player subsystem manages all active contexts.
     * Higher Priority values take precedence — see ValdruunConstants::InputPriority*.
     *
     * @param PlayerController  The controller that owns the input subsystem.
     * @param Context           The mapping context to activate.
     * @param Priority          Priority value (higher = takes precedence). Use
     *                          ValdruunConstants::InputPriorityExploration/Combat/Menu/Cutscene.
     */
    static void AddMappingContext(
        APlayerController*        PlayerController,
        const UInputMappingContext* Context,
        int32                      Priority);

    /**
     * Remove a mapping context from the Enhanced Input subsystem.
     *
     * No-op if the context is not currently active.
     *
     * @param PlayerController  The controller that owns the input subsystem.
     * @param Context           The mapping context to deactivate.
     */
    static void RemoveMappingContext(
        APlayerController*        PlayerController,
        const UInputMappingContext* Context);

    /**
     * Remove ALL active mapping contexts from the Enhanced Input subsystem.
     *
     * Used by VPlayerController before switching to a new base context (Combat,
     * Exploration, Cutscene) to ensure no stale contexts remain active.
     *
     * @param PlayerController  The controller to clear.
     */
    static void ClearAllMappingContexts(APlayerController* PlayerController);
};
