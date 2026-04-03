#include "VNullAnchorActor.h"

#include "VNullAnchorManager.h"
#include "../Items/VInventoryComponent.h"
#include "../Save/VSaveManager.h"
#include "../VGameConstants.h"

#include "Engine/GameInstance.h"


// ---------------------------------------------------------------------------
// CONSTRUCTOR
// ---------------------------------------------------------------------------

AVNullAnchorActor::AVNullAnchorActor()
{
    // This actor does not tick  -  all state changes are event-driven via delegates.
    PrimaryActorTick.bCanEverTick = false;
}


// ---------------------------------------------------------------------------
// AACTOR OVERRIDES
// ---------------------------------------------------------------------------

void AVNullAnchorActor::BeginPlay()
{
    Super::BeginPlay();

    // Validate that AnchorID was set in the Details panel.
    if (AnchorID.IsNone())
    {
        UE_LOG(LogTemp, Error, TEXT("AVNullAnchorActor (%s): AnchorID is not set! "
            "Set AnchorID in the actor's Details panel to match a DA_Anchor_* asset."),
            *GetName());
        return;
    }

    // Cache subsystem references.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedAnchorManager = GI->GetSubsystem<UVNullAnchorManager>();
        CachedSaveManager   = GI->GetSubsystem<UVSaveManager>();
    }

    if (!CachedAnchorManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("AVNullAnchorActor (%s): VNullAnchorManager "
            "not found  -  interactions will not function."), *GetName());
        return;
    }

    // Bind to the manager's state-change delegate so Cascade-driven destruction
    // updates this actor's visuals even when the player is present in the zone.
    CachedAnchorManager->OnAnchorStateChanged.AddDynamic(
        this, &AVNullAnchorActor::HandleExternalStateChange);

    // Apply the correct visual state immediately for level reload compatibility
    // (the manager may already have a non-Unknown state loaded from save).
    EVAnchorState CurrentState = CachedAnchorManager->GetAnchorState(AnchorID);
    OnAnchorStateVisualChanged(CurrentState);
}

void AVNullAnchorActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Unbind the delegate to prevent callbacks after the actor is destroyed.
    if (CachedAnchorManager.IsValid())
    {
        CachedAnchorManager->OnAnchorStateChanged.RemoveDynamic(
            this, &AVNullAnchorActor::HandleExternalStateChange);
    }

    Super::EndPlay(EndPlayReason);
}


// ---------------------------------------------------------------------------
// IIVINTERACTABLE IMPLEMENTATION
// ---------------------------------------------------------------------------

void AVNullAnchorActor::Interact_Implementation(AVValdruunPlayerController* Interactor)
{
    if (!CachedAnchorManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("AVNullAnchorActor (%s): Cannot interact  -  "
            "VNullAnchorManager not available."), *GetName());
        return;
    }

    EVAnchorState State = CachedAnchorManager->GetAnchorState(AnchorID);

    switch (State)
    {
    case EVAnchorState::Unknown:
    case EVAnchorState::Located:
        // First contact with the anchor  -  advance to Discovered.
        AdvanceToDiscovered();
        break;

    case EVAnchorState::Discovered:
    case EVAnchorState::PartiallyWeakened:
        // Already found  -  open the examine/interaction menu.
        ShowAnchorMenu();
        break;

    case EVAnchorState::Destroyed:
        // CanInteract_Implementation returns false for Destroyed  -  this branch
        // is a safety fallback and should never be reached in normal play.
        UE_LOG(LogTemp, Verbose, TEXT("AVNullAnchorActor (%s): Interact called on "
            "Destroyed anchor  -  no-op."), *GetName());
        break;
    }
}

FText AVNullAnchorActor::GetInteractPromptText_Implementation() const
{
    if (!CachedAnchorManager.IsValid())
    {
        return FText::FromString(TEXT("Investigate Anchor"));
    }

    EVAnchorState State = CachedAnchorManager->GetAnchorState(AnchorID);

    switch (State)
    {
    case EVAnchorState::Unknown:
    case EVAnchorState::Located:
        return NSLOCTEXT("VNullAnchorActor", "Prompt_Investigate", "Investigate Anchor");

    case EVAnchorState::Discovered:
    case EVAnchorState::PartiallyWeakened:
        return NSLOCTEXT("VNullAnchorActor", "Prompt_Examine", "Examine Anchor");

    default:
        // Destroyed  -  CanInteract returns false; prompt is never shown.
        return FText::GetEmpty();
    }
}

bool AVNullAnchorActor::CanInteract_Implementation(AVValdruunPlayerController* Interactor) const
{
    // Misconfiguration guard  -  AnchorID must be set.
    if (AnchorID.IsNone())
    {
        return false;
    }

    if (!CachedAnchorManager.IsValid())
    {
        return false;
    }

    // Destroyed anchors are rubble  -  nothing left to interact with.
    EVAnchorState State = CachedAnchorManager->GetAnchorState(AnchorID);
    return State != EVAnchorState::Destroyed;
}


// ---------------------------------------------------------------------------
// USE RESONANCE DISC
// ---------------------------------------------------------------------------

void AVNullAnchorActor::UseResonanceDisc(UVInventoryComponent* PlayerInventory)
{
    if (!CachedAnchorManager.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("AVNullAnchorActor (%s): UseResonanceDisc  -  "
            "VNullAnchorManager not available."), *GetName());
        return;
    }

    EVAnchorState State = CachedAnchorManager->GetAnchorState(AnchorID);

    // Can only use the disc when the anchor is in the Discovered state.
    if (State != EVAnchorState::Discovered)
    {
        UE_LOG(LogTemp, Log, TEXT("AVNullAnchorActor (%s): UseResonanceDisc called "
            "on anchor in state %d  -  must be Discovered."),
            *GetName(), static_cast<int32>(State));
        OnResonanceDiscUseFailed(TEXT("wrong_state"));
        return;
    }

    // Check that the player actually has a Resonance Disc in their inventory.
    if (!PlayerInventory)
    {
        UE_LOG(LogTemp, Warning, TEXT("AVNullAnchorActor (%s): UseResonanceDisc  -  "
            "PlayerInventory is null."), *GetName());
        OnResonanceDiscUseFailed(TEXT("no_disc"));
        return;
    }

    // The Resonance Disc item ID is "ResonanceDisc"  -  matches the DA_Item convention.
    // Phase 48 will validate this against DT_Items; for now it's a known FName.
    const FName ResonanceDiscID = ValdruunConstants::ResonanceDiscItemID;
    if (!PlayerInventory->HasItem(ResonanceDiscID))
    {
        UE_LOG(LogTemp, Log, TEXT("AVNullAnchorActor (%s): UseResonanceDisc  -  "
            "player does not have a Resonance Disc."), *GetName());
        OnResonanceDiscUseFailed(TEXT("no_disc"));
        return;
    }

    // Consume one Resonance Disc from the player's inventory.
    PlayerInventory->RemoveItem(ResonanceDiscID, 1);

    // Advance the anchor's state  -  side effects (Nullrift reduction, quest flag)
    // are applied by VNullAnchorManager::HandleWeakenedTransition.
    CachedAnchorManager->SetAnchorState(AnchorID, EVAnchorState::PartiallyWeakened);

    // Fire the Blueprint VFX event.
    OnResonanceDiscUsed();
}

bool AVNullAnchorActor::CanUseResonanceDisc(UVInventoryComponent* PlayerInventory) const
{
    if (!CachedAnchorManager.IsValid() || !PlayerInventory)
    {
        return false;
    }

    // Must be exactly Discovered (not Weakened, which means it's already been used).
    EVAnchorState State = CachedAnchorManager->GetAnchorState(AnchorID);
    if (State != EVAnchorState::Discovered)
    {
        return false;
    }

    return PlayerInventory->HasItem(ValdruunConstants::ResonanceDiscItemID);
}

EVAnchorState AVNullAnchorActor::GetCurrentState() const
{
    if (!CachedAnchorManager.IsValid())
    {
        return EVAnchorState::Unknown;
    }
    return CachedAnchorManager->GetAnchorState(AnchorID);
}


// ---------------------------------------------------------------------------
// PRIVATE HELPERS
// ---------------------------------------------------------------------------

void AVNullAnchorActor::AdvanceToDiscovered()
{
    if (!CachedAnchorManager.IsValid()) return;

    // SetAnchorState fires OnAnchorStateChanged which routes back to
    // HandleExternalStateChange → OnAnchorStateVisualChanged.
    CachedAnchorManager->SetAnchorState(AnchorID, EVAnchorState::Discovered);

    // Fire the first-discovery Blueprint event for the discovery VFX sequence.
    // This is separate from OnAnchorStateVisualChanged so Blueprint can play
    // a one-shot cinematic hint without mixing it into the generic state handler.
    OnFirstDiscovery();
}

void AVNullAnchorActor::ShowAnchorMenu()
{
    EVAnchorState State = GetCurrentState();

    // Blueprint opens the examine UMG widget with the appropriate options.
    // The widget shows: Lore text, "Use Resonance Disc" button (if Discovered),
    // and "Close" button.
    OnShowAnchorMenu(State);
}

void AVNullAnchorActor::HandleExternalStateChange(FName ChangedAnchorID,
    EVAnchorState NewState)
{
    // This handler fires for ALL anchor state changes  -  filter to only this actor's ID.
    if (ChangedAnchorID != AnchorID)
    {
        return;
    }

    // Update visuals to match the new state. This path handles Cascade-driven
    // destruction that happens while the player is present in the zone.
    OnAnchorStateVisualChanged(NewState);
}
