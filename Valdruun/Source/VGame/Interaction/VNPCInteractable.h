#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/IVInteractable.h"
#include "VNPCInteractable.generated.h"

// Forward declarations — full headers in .cpp.
class UVDialogueData;
class UVAmbientDialogueBank;
class UVAmbientDialogueBankComponent;
class AVValdruunPlayerController;


/**
 * AVNPCInteractable
 *
 * A placeholder NPC actor the player can talk to.
 * Triggers a VDialogueData asset through VDialogueManager when interacted with.
 *
 * Phase 26 note:
 *   This is a simple interactable stub for Phase 18. The full NPC system
 *   (navigation, schedules, quest-giver logic) is implemented in Phase 26.
 *   At that point, VNPCInteractable will either be extended or replaced by
 *   the full Phase 26 NPC class which also implements IVInteractable.
 *
 * SETUP
 * ──────
 *   Place an AVNPCInteractable actor in the level.
 *   Assign DialogueAsset to the appropriate DA_Dialogue_ data asset.
 *   Optionally set NPCDisplayName (shown above the actor as a nameplate).
 *   Implement OnDialogueStarted and OnDialogueEnded in Blueprint if you
 *   want the NPC to play a "talking" animation during the conversation.
 */
UCLASS()
class VGAME_API AVNPCInteractable : public AActor, public IVInteractable
{
    GENERATED_BODY()

public:

    AVNPCInteractable();


    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The dialogue conversation to run when the player talks to this NPC.
     * Assign in the editor. If null, Interact() logs an error and does nothing.
     * For generic NPCs that only need one-liners, assign AmbientDialogueBank
     * instead and leave this null — no node tree needed.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
    TObjectPtr<UVDialogueData> DialogueAsset;

    /**
     * Optional ambient dialogue bank for generic NPCs (shopkeepers, guards, townsfolk).
     * If set, interaction plays a weighted-random one-liner via VBanterManager
     * rather than opening the full VDialogueManager screen.
     * If both are set, the ambient path runs first (checked before DialogueAsset).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
    TObjectPtr<UVAmbientDialogueBank> AmbientDialogueBankAsset;

    /**
     * Speaker ID used when broadcasting the ambient line through VBanterManager.
     * Should match the NPC archetype (e.g. "Guard_Selmyra", "Shopkeeper_Embral").
     * Only used when AmbientDialogueBankAsset is set.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
    FName AmbientSpeakerID = NAME_None;

    /**
     * The name shown in the prompt (e.g. "Talk to Elder Bram").
     * If empty, the prompt simply shows "Talk".
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC")
    FText NPCDisplayName;


    // ─────────────────────────────────────────────────────────────────────
    // IVInteractable IMPLEMENTATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Starts the dialogue by calling VDialogueManager::StartDialogue(DialogueAsset).
     * No-op (with logged error) if DialogueAsset is not assigned.
     * No-op if a dialogue is already active (VDialogueManager handles this internally).
     */
    virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;

    /**
     * Returns "Talk to [NPCDisplayName]" if a display name is set, otherwise "Talk".
     */
    virtual FText GetInteractPromptText_Implementation() const override;

    /**
     * Returns false (and hides the prompt) if a dialogue is already active,
     * preventing the player from double-starting a conversation.
     */
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired when VDialogueManager::StartDialogue is called successfully.
     * Blueprint can play a "talking" animation or turn the sprite to face the player.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "NPC")
    void OnDialogueStarted();

    /**
     * Fired when the dialogue ends (VDialogueManager::OnDialogueEnded).
     * Blueprint can return the NPC to its idle animation.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "NPC")
    void OnDialogueEnded();


private:

    /**
     * Bound to VDialogueManager::OnDialogueEnded in BeginPlay.
     * Fires the OnDialogueEnded Blueprint event.
     * DialogueID matches the FName declared in FOnDialogueEnded delegate.
     */
    UFUNCTION()
    void HandleDialogueEnded(FName DialogueID);

protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
