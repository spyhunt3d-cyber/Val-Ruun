#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/IVInteractable.h"
#include "VInnInteractable.generated.h"

// Forward declarations — full headers in .cpp.
class AVValdruunPlayerController;


/**
 * EVInnType
 *
 * Controls the gold cost of resting at this inn.
 * Set in the editor for each placed AVInnInteractable actor.
 *
 * GDD § 7.4: "50g (hamlet) to 200g (capital) per night."
 */
UENUM(BlueprintType)
enum class EVInnType : uint8
{
    Hamlet  UMETA(DisplayName = "Hamlet Inn"),   // 50 gold — VGameConstants::InnRestCostHamlet
    Capital UMETA(DisplayName = "Capital Inn"),  // 200 gold — VGameConstants::InnRestCostCapital
};


/**
 * AVInnInteractable
 *
 * An inn NPC or counter the player can interact with to rest.
 *
 * REST SEQUENCE (GDD § 7.4)
 * ──────────────────────────
 *   1. Interact() fires — checks the party can afford the rest.
 *   2. OnRestConfirmationRequested(Cost) fires so Blueprint can show
 *      a "Rest for N gold? Yes/No" dialog.
 *   3. Player confirms → Blueprint calls ConfirmRest().
 *   4. ConfirmRest() performs all effects:
 *        a. Deduct gold via VInventoryComponent::SpendGold
 *        b. Fully restore HP/MP for protagonist + all active companions
 *        c. Restore all Waystone charges via VWaystoneSubsystem::RestoreCharges
 *        d. Advance time to morning (8 AM) via VTimeSubsystem::SetTimeOfDay
 *        e. Check for a campfire scene via VCampfireSystem::TriggerInnRest
 *        f. Trigger a VSaveManager auto-save at the auto-save slot
 *        g. Fire OnRestComplete so Blueprint can offer manual save and companion swap
 *
 * SETUP
 * ──────
 *   Place an AVInnInteractable actor in the level.
 *   Set InnType to Hamlet or Capital.
 *   Optionally assign a sprite/mesh for the inn counter visual.
 *   Implement OnRestConfirmationRequested and OnRestComplete in Blueprint
 *   (BP_VInnInteractable) to drive the UI.
 */
UCLASS()
class VALDRUUN_API AVInnInteractable : public AActor, public IVInteractable
{
    GENERATED_BODY()

public:

    AVInnInteractable();


    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Whether this is a hamlet (50g) or capital (200g) inn.
     * Used to calculate the rest cost in GetRestCost().
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inn")
    EVInnType InnType = EVInnType::Hamlet;


    // ─────────────────────────────────────────────────────────────────────
    // IVInteractable IMPLEMENTATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Entry point for the inn rest sequence.
     * Checks if the protagonist has enough gold for the rest.
     * If yes: fires OnRestConfirmationRequested so Blueprint shows the dialog.
     * If no:  fires OnCannotAffordRest so Blueprint shows an "insufficient gold" message.
     */
    virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;

    /**
     * Returns "Rest" — the short prompt shown near the inn counter.
     */
    virtual FText GetInteractPromptText_Implementation() const override;

    /**
     * Always true — the inn is always available (even if broke, the player should
     * see the prompt and get the "can't afford" message rather than no prompt at all).
     */
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;


    // ─────────────────────────────────────────────────────────────────────
    // REST CONFIRMATION API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by Blueprint when the player confirms the rest dialog.
     * Performs all rest effects (gold deduction, HP/MP restore, Waystones,
     * time advance, campfire check, auto-save) and then fires OnRestComplete.
     *
     * @param Interactor  The player controller that initiated the rest.
     *                    Must match the one passed to Interact().
     */
    UFUNCTION(BlueprintCallable, Category = "Inn")
    void ConfirmRest(AVValdruunPlayerController* Interactor);

    /**
     * Returns the gold cost for this inn based on InnType.
     * Blueprint can call this to display the cost in the confirm dialog.
     */
    UFUNCTION(BlueprintPure, Category = "Inn")
    int32 GetRestCost() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS (fired by C++, implemented in Blueprint)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the player interacts and CAN afford the rest.
     * Blueprint shows the "Rest for N gold? Yes / No" confirmation dialog.
     * The player must call ConfirmRest() to proceed.
     *
     * @param Cost  The gold cost to display in the dialog.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn")
    void OnRestConfirmationRequested(int32 Cost);

    /**
     * Fired when the player interacts but CANNOT afford the rest.
     * Blueprint shows a short message like "You don't have enough gold."
     *
     * @param Cost           Gold required.
     * @param PlayerHasGold  How much gold the player currently has.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn")
    void OnCannotAffordRest(int32 Cost, int32 PlayerHasGold);

    /**
     * Fired after all rest effects are applied (step 4g above).
     * Blueprint uses this to:
     *   - Play the "waking up" transition animation
     *   - Offer a manual save dialog
     *   - Open the companion swap screen if the player wants it
     *
     * @param bCampfireSceneTriggered  True if a campfire scene was queued.
     *                                 Blueprint should play that scene before
     *                                 returning control to the player.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Inn")
    void OnRestComplete(bool bCampfireSceneTriggered);
};
