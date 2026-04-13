// VTraversalTriggerActor.cpp
// Phase 80 — Guided Traversal System

#include "World/VTraversalTriggerActor.h"
#include "World/VTraversalPath.h"
#include "World/VTraversalManager.h"
#include "Characters/VProtagonist.h"
#include "Items/VInventoryComponent.h"
#include "World/VZoneManager.h"
#include "Input/VPlayerController.h"
#include "Engine/GameInstance.h"

AVTraversalTriggerActor::AVTraversalTriggerActor()
{
    // No per-frame logic — interaction is purely event-driven.
    PrimaryActorTick.bCanEverTick = false;
}

// ---------------------------------------------------------------------------
// IVInteractable — Interact_Implementation
// ---------------------------------------------------------------------------

void AVTraversalTriggerActor::Interact_Implementation(AVValdruunPlayerController* PlayerController)
{
    if (!IsValid(PathToTraverse))
    {
        UE_LOG(LogTemp, Warning, TEXT("VTraversalTriggerActor '%s': PathToTraverse is not set."),
            *GetName());
        return;
    }

    // Gate 1: Required item.
    if (!CheckItemGate(PlayerController))
    {
        // Fire Blueprint event so a hint widget can display "You need <Item>".
        const FText ItemName = FText::FromName(PathToTraverse->RequiredItemID);
        OnTraversalGateBlocked(TEXT("MissingItem"), ItemName);
        return;
    }

    // Gate 2: Chapter lock.
    if (!CheckChapterGate())
    {
        const FText ChapterText = FText::AsNumber(PathToTraverse->BlockedUntilChapter);
        OnTraversalGateBlocked(TEXT("ChapterLocked"), ChapterText);
        return;
    }

    // Both gates passed — start traversal.
    APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
    AVProtagonist* Protagonist = Cast<AVProtagonist>(Pawn);

    if (!Protagonist)
    {
        UE_LOG(LogTemp, Warning, TEXT("VTraversalTriggerActor '%s': Could not get AVProtagonist "
            "from PlayerController."), *GetName());
        return;
    }

    UVTraversalManager* TraversalManager = GetGameInstance()->GetSubsystem<UVTraversalManager>();
    if (!TraversalManager)
    {
        UE_LOG(LogTemp, Error, TEXT("VTraversalTriggerActor '%s': UVTraversalManager subsystem "
            "not found."), *GetName());
        return;
    }

    TraversalManager->StartTraversal(PathToTraverse, Protagonist);
}

// ---------------------------------------------------------------------------
// IVInteractable — GetInteractPromptText_Implementation
// ---------------------------------------------------------------------------

FText AVTraversalTriggerActor::GetInteractPromptText_Implementation() const
{
    // Use the designer-authored prompt if provided; otherwise fall back to generic.
    if (!PromptText.IsEmpty())
    {
        return PromptText;
    }

    // Default prompt based on path type for convenience — Brenden can always override.
    if (IsValid(PathToTraverse))
    {
        switch (PathToTraverse->PathType)
        {
            case EVTraversalPathType::Climb:         return NSLOCTEXT("Valdruun", "Traversal_Climb",        "Climb");
            case EVTraversalPathType::Descend:       return NSLOCTEXT("Valdruun", "Traversal_Descend",      "Descend");
            case EVTraversalPathType::RopeBridge:    return NSLOCTEXT("Valdruun", "Traversal_RopeBridge",   "Cross Bridge");
            case EVTraversalPathType::WindCurrent:   return NSLOCTEXT("Valdruun", "Traversal_WindCurrent",  "Ride Current");
            case EVTraversalPathType::MineLift:      return NSLOCTEXT("Valdruun", "Traversal_MineLift",     "Use Lift");
            case EVTraversalPathType::RootClimb:     return NSLOCTEXT("Valdruun", "Traversal_RootClimb",    "Climb Roots");
            case EVTraversalPathType::IceLedge:      return NSLOCTEXT("Valdruun", "Traversal_IceLedge",     "Traverse Ledge");
            case EVTraversalPathType::ShadowDescend: return NSLOCTEXT("Valdruun", "Traversal_ShadowDescend","Shadow Step");
            default:                                 break;
        }
    }

    return NSLOCTEXT("Valdruun", "Traversal_Default", "Traverse");
}

// ---------------------------------------------------------------------------
// IVInteractable — CanInteract_Implementation
// ---------------------------------------------------------------------------

bool AVTraversalTriggerActor::CanInteract_Implementation(AVValdruunPlayerController* PlayerController) const
{
    // The trigger is interactable as long as the path is assigned and valid.
    // Item and chapter gates are checked only inside Interact (after player presses the button)
    // so they can display a reason; here we just enable/disable the prompt.
    return IsValid(PathToTraverse);
}

// ---------------------------------------------------------------------------
// Private gate helpers
// ---------------------------------------------------------------------------

bool AVTraversalTriggerActor::CheckItemGate(AVValdruunPlayerController* PC) const
{
    // No item requirement — always passes.
    if (PathToTraverse->RequiredItemID == NAME_None)
    {
        return true;
    }

    // Resolve protagonist's inventory component.
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn)
    {
        return false;
    }

    UVInventoryComponent* Inventory = Pawn->FindComponentByClass<UVInventoryComponent>();
    if (!Inventory)
    {
        return false;
    }

    // HasItem checks the item stack count — 1 or more = pass.
    return Inventory->HasItem(PathToTraverse->RequiredItemID, 1);
}

bool AVTraversalTriggerActor::CheckChapterGate() const
{
    // No chapter requirement — always passes.
    if (PathToTraverse->BlockedUntilChapter <= 0)
    {
        return true;
    }

    // Check current chapter from VZoneManager (authoritative source per Phase 59 notes).
    const UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return false;
    }

    UVZoneManager* ZoneManager = GI->GetSubsystem<UVZoneManager>();
    if (!ZoneManager)
    {
        return true; // Fail open — don't block the player if manager is missing.
    }

    // GetCurrentChapter() returns 0-indexed chapter number.
    return ZoneManager->GetCurrentChapter() >= PathToTraverse->BlockedUntilChapter;
}
