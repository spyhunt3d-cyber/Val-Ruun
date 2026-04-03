#include "VRaceSelectWidget.h"

#include "VCharacterCreationManager.h"
#include "Engine/GameInstance.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVRaceSelectWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the creation manager  -  all choice routing goes through it.
    CachedCreationManager = GetGameInstance()
        ->GetSubsystem<UVCharacterCreationManager>();

    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VRaceSelectWidget: VCharacterCreationManager not found. "
                    "Race selection will not function."));
        return;
    }

    // Bind to receive the auto-selected half-race after a race choice is committed.
    CachedCreationManager->OnHalfRaceAutoSelected.AddDynamic(
        this, &UVRaceSelectWidget::HandleHalfRaceAutoSelected);

    // Tell Blueprint to build the 8 race card grid.
    OnRaceListReady();
}

void UVRaceSelectWidget::NativeDestruct()
{
    // Unbind before destruction to prevent stale delegate callbacks.
    if (CachedCreationManager)
    {
        CachedCreationManager->OnHalfRaceAutoSelected.RemoveDynamic(
            this, &UVRaceSelectWidget::HandleHalfRaceAutoSelected);
    }

    Super::NativeDestruct();
}


// =============================================================================
// PLAYER INTERACTION
// =============================================================================

void UVRaceSelectWidget::NotifyRaceClicked(EVRaceType Race)
{
    if (!CachedCreationManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VRaceSelectWidget::NotifyRaceClicked  -  manager not cached. Ignoring."));
        return;
    }

    // Forward the selection to the manager, which sets the draft and fires delegates.
    CachedCreationManager->SetRaceChoice(Race);

    // Immediately tell Blueprint which race card should now appear highlighted.
    // OnHalfRaceReady fires separately via the delegate binding once the manager
    // computes the half-race variant.
    OnRaceSelected(Race);
}

EVHalfRaceType UVRaceSelectWidget::GetHalfRaceForRace(EVRaceType Race) const
{
    // Delegate to the static manager helper  -  same mapping, accessible without
    // a live manager reference (so Blueprint can call this on hover).
    return UVCharacterCreationManager::GetHalfRaceForRace(Race);
}

EVRaceType UVRaceSelectWidget::GetSelectedRace(bool& bOutRaceChosen) const
{
    if (!CachedCreationManager)
    {
        // Return a safe default if the manager isn't available.
        bOutRaceChosen = false;
        return EVRaceType::Rimvael;
    }

    const FVCreationDraft& D = CachedCreationManager->GetCurrentDraft();
    bOutRaceChosen = D.bRaceChosen;
    return D.PrimaryRace;
}


// =============================================================================
// PRIVATE HANDLERS
// =============================================================================

void UVRaceSelectWidget::HandleHalfRaceAutoSelected(EVHalfRaceType HalfRace)
{
    // Relay to Blueprint so it populates the Screen 2 confirmation panel
    // before the master widget transitions to that screen.
    OnHalfRaceReady(HalfRace);
}
