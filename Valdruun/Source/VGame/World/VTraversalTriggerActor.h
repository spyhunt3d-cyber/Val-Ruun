// VTraversalTriggerActor.h
// Phase 80 — Guided Traversal System
//
// VTraversalTriggerActor is placed at the entrance of every guided traversal
// path. It implements IVInteractable so the existing VInteractionComponent
// detects and prompts it automatically — no new interaction system needed.
//
// When the player presses Interact, this actor runs the gating checks
// (required item, chapter gate) and then calls VTraversalManager::StartTraversal().
// On failure, it fires a BlueprintImplementableEvent so Blueprint can display
// a "Locked" hint (e.g. "You need Climbing Spikes", "Blocked until Chapter 3").

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/IVInteractable.h"
#include "VTraversalTriggerActor.generated.h"

class AVTraversalPath;
class AVValdruunPlayerController;

/**
 * AVTraversalTriggerActor
 *
 * Placed at the base of cliffs, rope bridges, wind columns, etc.
 * Brenden attaches a sphere collision component in Blueprint and sets
 * PathToTraverse and any gate conditions in class defaults.
 *
 * Blueprint subclass: BP_VTraversalTrigger
 * Interaction prompt: automatically handled by VInteractionComponent.
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API AVTraversalTriggerActor : public AActor, public IVInteractable
{
    GENERATED_BODY()

public:

    AVTraversalTriggerActor();

    // ─────────────────────────────────────────────────────────────────────
    // IVInteractable interface
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by VInteractionComponent when the player presses Interact.
     * Runs gating checks, then calls VTraversalManager::StartTraversal().
     * Fires OnTraversalGateBlocked(Reason) if any check fails.
     */
    virtual void Interact_Implementation(AVValdruunPlayerController* PlayerController) override;

    /**
     * Returns the localized prompt string shown above the trigger.
     * Example: "Climb" or "Cross Bridge". Falls back to generic "Traverse" if
     * PathToTraverse is not assigned.
     */
    virtual FText GetInteractPromptText_Implementation() const override;

    /**
     * Returns true when the player is within range AND the path is assigned.
     * Does NOT check item/chapter gates here — those run inside Interact so the
     * player hears the reason they can't proceed, not just a silent rejection.
     */
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* PlayerController) const override;

    // ─────────────────────────────────────────────────────────────────────
    // Designer-set properties
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The VTraversalPath actor that this trigger starts.
     * Must be set by Brenden in the level editor; null = trigger is a no-op.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Trigger")
    TObjectPtr<AVTraversalPath> PathToTraverse;

    /**
     * Localized text shown in the interaction prompt widget.
     * If blank, defaults to "Traverse".
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Traversal|Trigger")
    FText PromptText;

    // ─────────────────────────────────────────────────────────────────────
    // Blueprint Events — wire in BP_VTraversalTrigger
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when the protagonist tries to use this trigger but is blocked.
     * Blueprint shows a localised hint: "You need Climbing Spikes" or
     * "This route is sealed until Chapter 3".
     *
     * @param BlockReason  Short string key: "MissingItem" or "ChapterLocked".
     * @param Detail       The missing item name or the required chapter index as text.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Traversal|Trigger")
    void OnTraversalGateBlocked(const FString& BlockReason, const FText& Detail);

private:

    // ─────────────────────────────────────────────────────────────────────
    // Internal helpers
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Checks whether the protagonist has the RequiredItemID in inventory.
     * Returns true if RequiredItemID == NAME_None (no gate).
     */
    bool CheckItemGate(AVValdruunPlayerController* PC) const;

    /**
     * Checks whether the current chapter index meets BlockedUntilChapter.
     * Returns true if BlockedUntilChapter == 0.
     */
    bool CheckChapterGate() const;
};
