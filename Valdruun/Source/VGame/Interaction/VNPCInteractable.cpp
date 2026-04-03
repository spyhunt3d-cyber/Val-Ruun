#include "VNPCInteractable.h"

// VDialogueManager  -  StartDialogue, IsDialogueActive, OnDialogueEnded delegate.
#include "Dialogue/VDialogueManager.h"

// UVDialogueData  -  the asset we pass to StartDialogue.
#include "Dialogue/VDialogueData.h"

// AVValdruunPlayerController  -  the Interactor argument type.
#include "Input/VPlayerController.h"

// GameInstance helpers for subsystem access.
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVNPCInteractable::AVNPCInteractable()
{
    // NPCs don't need to tick  -  interaction is event-driven.
    PrimaryActorTick.bCanEverTick = false;
}


// =============================================================================
// ENGINE LIFECYCLE
// =============================================================================

void AVNPCInteractable::BeginPlay()
{
    Super::BeginPlay();

    // Bind to VDialogueManager::OnDialogueEnded so we can fire our own Blueprint
    // event when the conversation wraps up (returns NPC to idle animation, etc.).
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVDialogueManager* DlgMgr = GI->GetSubsystem<UVDialogueManager>())
        {
            DlgMgr->OnDialogueEnded.AddDynamic(this, &AVNPCInteractable::HandleDialogueEnded);
        }
    }
}

void AVNPCInteractable::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Unbind from VDialogueManager to prevent the subsystem from calling
    // a delegate on a destroyed actor.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVDialogueManager* DlgMgr = GI->GetSubsystem<UVDialogueManager>())
        {
            DlgMgr->OnDialogueEnded.RemoveDynamic(this, &AVNPCInteractable::HandleDialogueEnded);
        }
    }

    Super::EndPlay(EndPlayReason);
}


// =============================================================================
// IVInteractable IMPLEMENTATION
// =============================================================================

void AVNPCInteractable::Interact_Implementation(AVValdruunPlayerController* Interactor)
{
    if (!DialogueAsset)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVNPCInteractable [%s]: Interact  -  DialogueAsset is not assigned. "
                 "Assign a UVDialogueData asset in the editor."),
            *GetName());
        return;
    }

    UGameInstance* GI = GetGameInstance();
    UVDialogueManager* DlgMgr = GI ? GI->GetSubsystem<UVDialogueManager>() : nullptr;

    if (!DlgMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVNPCInteractable [%s]: Interact  -  VDialogueManager not found. Cannot start dialogue."),
            *GetName());
        return;
    }

    // StartDialogue returns false if a dialogue is already active  -  no double-starts.
    const bool bStarted = DlgMgr->StartDialogue(DialogueAsset);

    if (bStarted)
    {
        // Tell Blueprint so it can play a talking animation or turn the NPC's sprite.
        OnDialogueStarted();
    }
}

FText AVNPCInteractable::GetInteractPromptText_Implementation() const
{
    // Show "Talk to [Name]" if a display name was set, otherwise just "Talk".
    if (!NPCDisplayName.IsEmpty())
    {
        return FText::Format(
            FText::FromString(TEXT("Talk to {0}")),
            NPCDisplayName);
    }

    return FText::FromString(TEXT("Talk"));
}

bool AVNPCInteractable::CanInteract_Implementation(AVValdruunPlayerController* Interactor) const
{
    // Hide the prompt while a dialogue is already in progress.
    // This prevents double-starting (VDialogueManager also guards against it,
    // but hiding the prompt is cleaner UX  -  the player shouldn't see "Talk" mid-conversation).
    if (UGameInstance* GI = GetGameInstance())
    {
        if (const UVDialogueManager* DlgMgr = GI->GetSubsystem<UVDialogueManager>())
        {
            return !DlgMgr->IsDialogueActive();
        }
    }

    return true;
}


// =============================================================================
// PRIVATE
// =============================================================================

void AVNPCInteractable::HandleDialogueEnded(FName DialogueID)
{
    // Any NPC in the level receives this broadcast when any dialogue ends.
    // We don't check which dialogue ended  -  for Phase 18 this is fine since
    // only one NPC can be talking at a time. Phase 26 can refine this if needed.
    OnDialogueEnded();
}
