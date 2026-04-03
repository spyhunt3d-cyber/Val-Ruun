#include "World/VDungeonCheckpointActor.h"
#include "World/VDungeonManager.h"        // UVDungeonManager  -  NotifyCheckpointActivated
#include "World/VWaystoneSubsystem.h"     // UVWaystoneSubsystem  -  IsBeaconUnlocked check
#include "Save/VSaveManager.h"            // UVSaveManager  -  MarkDirty + SaveToSlot


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVDungeonCheckpointActor::AVDungeonCheckpointActor()
{
    // Dungeon checkpoint actors do not need a tick  -  all logic is event-driven.
    // Blueprint handles visual updates (glow intensity, particle state) via its
    // own tick or timeline nodes, not this C++ actor's tick function.
    PrimaryActorTick.bCanEverTick = false;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void AVDungeonCheckpointActor::BeginPlay()
{
    Super::BeginPlay();

    // Validate that the designer set both required fields in the editor.
    // Without DungeonID and BeaconID, the checkpoint cannot do its job.
    if (DungeonID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonCheckpointActor: DungeonID is not set on actor '%s'. "
                 "Set DungeonID in the editor Details panel to match UVDungeonData::DungeonID."),
            *GetName());
    }
    if (BeaconID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonCheckpointActor: BeaconID is not set on actor '%s'. "
                 "Set a unique BeaconID matching the VWaystoneSubsystem beacon registry."),
            *GetName());
    }

    // Cache the subsystems we'll need throughout this actor's lifetime.
    // TWeakObjectPtr prevents dangling pointers if any subsystem is unregistered
    // unexpectedly during level streaming.
    const UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedDungeonManager    = GI->GetSubsystem<UVDungeonManager>();
        CachedSaveManager       = GI->GetSubsystem<UVSaveManager>();
        CachedWaystoneSubsystem = GI->GetSubsystem<UVWaystoneSubsystem>();
    }

    // Restore the beacon's activated state from the persistent Waystone registry.
    // If the player saved after activating this beacon in a previous session,
    // VWaystoneSubsystem will have the beacon in its UnlockedBeacons set.
    // We mirror that here so Blueprint can show the correct visual state at spawn.
    if (!BeaconID.IsNone() && CachedWaystoneSubsystem.IsValid())
    {
        bActivatedThisSession = CachedWaystoneSubsystem->IsBeaconUnlocked(BeaconID);
    }

    UE_LOG(LogTemp, Verbose,
        TEXT("VDungeonCheckpointActor: Actor '%s' initialized. DungeonID='%s', BeaconID='%s', "
             "AlreadyActivated=%s."),
        *GetName(),
        *DungeonID.ToString(),
        *BeaconID.ToString(),
        bActivatedThisSession ? TEXT("true") : TEXT("false"));
}


// =============================================================================
// IVInteractable IMPLEMENTATION
// =============================================================================

void AVDungeonCheckpointActor::Interact_Implementation(AVValdruunPlayerController* Interactor)
{
    // CanInteract_Implementation already validated DungeonID and BeaconID.
    // If we are here, both are valid.

    // Track whether this specific interaction is the first ever activation.
    const bool bIsFirstActivation = !bActivatedThisSession;

    if (bIsFirstActivation)
    {
        // First contact with this beacon  -  activate it.
        // VDungeonManager handles: VWaystoneSubsystem::UnlockBeacon, quest flag,
        // VSaveManager::MarkDirty, and broadcasting OnCheckpointActivated.
        // This actor does NOT call those directly to avoid redundant calls;
        // VDungeonManager is the single point of authority.
        if (CachedDungeonManager.IsValid())
        {
            CachedDungeonManager->NotifyCheckpointActivated(DungeonID, BeaconID);
        }
        else
        {
            // VDungeonManager is missing  -  log a warning but still activate locally
            // so the visual state is correct for this session. The player won't lose
            // progress permanently because VWaystoneSubsystem::UnlockBeacon also
            // writes directly if the subsystem is available.
            UE_LOG(LogTemp, Warning,
                TEXT("VDungeonCheckpointActor: '%s'  -  VDungeonManager not found at activation. "
                     "Checkpoint state may not persist across sessions."),
                *GetName());

            // Attempt direct unlock with VWaystoneSubsystem as a fallback.
            if (CachedWaystoneSubsystem.IsValid())
            {
                CachedWaystoneSubsystem->UnlockBeacon(BeaconID);
            }

            // Still mark the save dirty if possible.
            if (CachedSaveManager.IsValid())
            {
                CachedSaveManager->MarkDirty();
            }
        }

        // Update local state.
        bActivatedThisSession = true;

        // Notify Blueprint to play the pillar glow-up animation.
        // This fires BEFORE OnBeaconInteracted so the animation can overlap
        // with the menu appearing (first activation has a dramatic moment).
        OnFirstActivation();
    }

    // Always fire OnBeaconInteracted  -  Blueprint shows the checkpoint menu.
    // The bIsFirstActivation flag lets Blueprint optionally play different
    // text ("Beacon secured!") vs returning visits ("Rest here?").
    OnBeaconInteracted(bIsFirstActivation);
}

FText AVDungeonCheckpointActor::GetInteractPromptText_Implementation() const
{
    // Show contextual prompt so the player knows what to expect.
    // "Activate Beacon" hints that interacting will unlock something meaningful.
    // "Rest at Beacon" hints that the checkpoint is already active and ready.
    return bActivatedThisSession
        ? NSLOCTEXT("VDungeon", "CheckpointPromptRest",     "Rest at Beacon")
        : NSLOCTEXT("VDungeon", "CheckpointPromptActivate", "Activate Beacon");
}

bool AVDungeonCheckpointActor::CanInteract_Implementation(AVValdruunPlayerController* Interactor) const
{
    // The checkpoint is always interactable  -  the player must be able to activate
    // dormant beacons and rest at active ones. The only case we block interaction
    // is if the actor is misconfigured (missing IDs in the editor), which would
    // cause silent data corruption in VDungeonManager / VWaystoneSubsystem.
    if (DungeonID.IsNone() || BeaconID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonCheckpointActor: CanInteract returning false because DungeonID or "
                 "BeaconID is not set on actor '%s'. Set both in the editor Details panel."),
            *GetName());
        return false;
    }

    return true;
}


// =============================================================================
// REST & SAVE API
// =============================================================================

void AVDungeonCheckpointActor::ConfirmRest(AVValdruunPlayerController* Interactor)
{
    // If the player somehow called ConfirmRest before the beacon was activated
    // (e.g. Blueprint error), activate it now so state is consistent.
    if (!bActivatedThisSession && !DungeonID.IsNone() && !BeaconID.IsNone())
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VDungeonCheckpointActor: ConfirmRest called before activation on '%s'. "
                 "Activating now."),
            *GetName());

        if (CachedDungeonManager.IsValid())
        {
            CachedDungeonManager->NotifyCheckpointActivated(DungeonID, BeaconID);
        }
        bActivatedThisSession = true;
    }

    // Mark the save as dirty  -  the player is about to rest, so HP/MP will change.
    // We mark dirty now (before HP/MP is restored) so that even if the player
    // quits during the rest animation, the fact that they were at a checkpoint is saved.
    if (CachedSaveManager.IsValid())
    {
        CachedSaveManager->MarkDirty();
    }

    // Fire the Blueprint event. Blueprint iterates the active party and restores
    // each character's HP/MP to maximum, then calls OnRestComplete when the
    // rest animation finishes.
    //
    // NOTE: we deliberately DO NOT advance time here (dungeons are timeless  -  VZoneManager
    // holds a VTimeSubsystem::PauseTime call while bIsDungeon is active).
    // NOTE: we deliberately DO NOT restore Waystone charges here  -  that is an inn benefit.
    OnRestConfirmed();
}

void AVDungeonCheckpointActor::RequestManualSave(int32 SlotIndex)
{
    // Validate slot index  -  only slots 0, 1, 2 are manual save slots.
    // Slot 3 is the auto-save slot and cannot be written here.
    if (SlotIndex < 0 || SlotIndex > 2)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonCheckpointActor: RequestManualSave called with invalid SlotIndex %d. "
                 "Must be 0, 1, or 2 (manual save slots). Auto-save is slot 3 and "
                 "cannot be written directly."),
            SlotIndex);
        return;
    }

    if (!CachedSaveManager.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonCheckpointActor: RequestManualSave  -  VSaveManager not found. "
                 "Cannot write save slot %d."),
            SlotIndex);
        return;
    }

    // Perform the save. VSaveManager::SaveToSlot collects all subsystem state,
    // packs it into a UVValdruunSaveGame, and writes it to the slot file.
    const bool bSuccess = CachedSaveManager->SaveToSlot(SlotIndex);

    if (!bSuccess)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VDungeonCheckpointActor: SaveToSlot(%d) returned false on actor '%s'. "
                 "The save may have failed due to a disk error or invalid state."),
            SlotIndex, *GetName());
    }
    else
    {
        UE_LOG(LogTemp, Log,
            TEXT("VDungeonCheckpointActor: Manual save to slot %d succeeded from beacon '%s'."),
            SlotIndex, *BeaconID.ToString());
    }
}

void AVDungeonCheckpointActor::OnRestComplete_Implementation()
{
    // Default C++ implementation is a no-op.
    // Blueprint overrides this to finalize the rest UI sequence
    // (dismiss the rest overlay, show the "HP/MP restored" toast, etc.).
    UE_LOG(LogTemp, Verbose,
        TEXT("VDungeonCheckpointActor: OnRestComplete fired on beacon '%s'. "
             "Blueprint should override this to dismiss rest UI."),
        *BeaconID.ToString());
}
