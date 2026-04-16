#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/IVInteractable.h"
#include "World/VExamineData.h"
#include "VExamineSystem.generated.h"

// ------------------------------------------------------------------
// Delegate — declared before UCLASS (UHT ordering requirement)
// ------------------------------------------------------------------

/**
 * Fired when a player successfully examines an object.
 * bHasCompanionComment is true when the companion is active and has a comment.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FVOnExamineTriggered,
    FName,  ExamineID,
    FText,  DisplayText,
    bool,   bHasCompanionComment);

// ------------------------------------------------------------------

/**
 * AVExamineSystem
 * Placeable world actor that players can examine for lore and flavour text.
 * Implements IVInteractable — VInteractionComponent finds it and shows a prompt.
 *
 * Design notes:
 * - Chapter gate: hidden if current chapter < RequiredChapter in ExamineData.
 * - Alternate text: shown when AlternateRequiredFlag is set in quest flags.
 * - Companion comment: shown when the specified companion is in the active party.
 * - Auto-dismiss: Blueprint calls EnableAutoAdvance on VLoreItemReaderWidget for single-page entries.
 *
 * To place in the world:
 *   1. Drag BP_VExamineSystem into the level.
 *   2. Assign ExamineData in the Details panel.
 *   3. The interact prompt "Examine" appears automatically via VInteractionComponent.
 */
UCLASS()
class VGAME_API AVExamineSystem : public AActor, public IVInteractable
{
    GENERATED_BODY()

public:

    AVExamineSystem();

    // ------------------------------------------------------------------
    // Configuration
    // ------------------------------------------------------------------

    /** Data asset defining the text content and gates for this examine point. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Examine")
    TObjectPtr<UVExamineData> ExamineData;

    // ------------------------------------------------------------------
    // Events
    // ------------------------------------------------------------------

    /** Broadcast when the player examines this object. Blueprint binds to show popup. */
    UPROPERTY(BlueprintAssignable, Category = "Examine|Events")
    FVOnExamineTriggered OnExamineTriggered;

    // ------------------------------------------------------------------
    // IVInteractable interface
    // ------------------------------------------------------------------

    /** Returns "Examine" prompt text. VInteractionComponent calls this to populate the HUD prompt. */
    virtual FText GetInteractPromptText_Implementation() const override;

    /**
     * Called by VInteractionComponent when the player confirms interaction.
     * Resolves display text, checks companion comment, fires OnExamineTriggered,
     * and fires the OnExaminePopupRequested BIE.
     */
    virtual void Interact_Implementation(APlayerController* PlayerController) override;

    /** Returns false if current chapter < ExamineData->RequiredChapter. */
    virtual bool CanInteract_Implementation(APlayerController* PlayerController) const override;

    // ------------------------------------------------------------------
    // Blueprint-implementable event
    // ------------------------------------------------------------------

    /**
     * Blueprint should create/show VLoreItemReaderWidget or a simple popup here.
     * For single-page entries, call VLoreItemReaderWidget::EnableAutoAdvance(ExamineAutoDismissSeconds).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Examine|Visual")
    void OnExaminePopupRequested(const FText& DisplayText, const FText& CompanionComment,
        bool bHasCompanionComment);

    // ------------------------------------------------------------------
    // UObject overrides
    // ------------------------------------------------------------------

    virtual void BeginPlay() override;

private:

    /**
     * Resolves which text to show based on quest flag state.
     * Returns AlternateText if AlternateRequiredFlag is set; otherwise ExamineText.
     */
    FText ResolveDisplayText() const;

    /**
     * Returns true when ExamineData->CompanionCommentCompanionID is in the active party.
     * VCompanionManager::GetActiveParty() is the authoritative check.
     */
    bool ShouldShowCompanionComment() const;
};
