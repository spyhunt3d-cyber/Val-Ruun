#include "VLeyBeaconInteractable.h"

// Player controller  -  passed as the Interactor argument.
#include "Input/VPlayerController.h"

// VWaystoneSubsystem  -  UnlockBeacon registers this beacon for fast travel.
#include "World/VWaystoneSubsystem.h"

// VQuestManager  -  SetFlag / GetFlag for the activation discovery flag.
#include "Quests/VQuestManager.h"

// GameInstance helpers for subsystem access.
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVLeyBeaconInteractable::AVLeyBeaconInteractable()
{
    // Beacons don't need to tick  -  interaction is fully event-driven.
    PrimaryActorTick.bCanEverTick = false;
}


// =============================================================================
// IVInteractable IMPLEMENTATION
// =============================================================================

void AVLeyBeaconInteractable::Interact_Implementation(AVValdruunPlayerController* Interactor)
{
    if (!Interactor)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVLeyBeaconInteractable [%s]: Interact called with null Interactor."),
            *GetName());
        return;
    }

    // Guard: every beacon must have a BeaconID set in the editor.
    if (BeaconID == NAME_None)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVLeyBeaconInteractable [%s]: BeaconID is NAME_None. "
                 "Assign a unique BeaconID in the editor before placing this beacon."),
            *GetName());
        return;
    }

    UGameInstance* GI = GetGameInstance();
    UVWaystoneSubsystem* WaySub = GI ? GI->GetSubsystem<UVWaystoneSubsystem>() : nullptr;
    UVQuestManager* QuestMgr = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;

    // ── Already active: placeholder for Phase 38 fast-travel UI ──────────
    if (IsActivated())
    {
        // Phase 38 (World Map) will replace this log with a call to open the
        // fast-travel screen. For now, we just log so designers know the
        // beacon is correctly wired.
        UE_LOG(LogTemp, Log,
            TEXT("AVLeyBeaconInteractable [%s]: Beacon '%s' is already active. "
                 "Fast-travel UI not yet implemented (Phase 38)."),
            *GetName(), *BeaconID.ToString());
        return;
    }

    // ── Step 1: Register beacon in VWaystoneSubsystem ────────────────────
    // UnlockBeacon adds the BeaconID to the fast-travel network so the player
    // can warp here from the world map. It also broadcasts OnBeaconUnlocked
    // so VWorldMapWidget can refresh the beacon list.
    if (WaySub)
    {
        WaySub->UnlockBeacon(BeaconID);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVLeyBeaconInteractable [%s]: VWaystoneSubsystem not found. "
                 "Beacon '%s' will not be registered for fast travel."),
            *GetName(), *BeaconID.ToString());
    }

    // ── Step 2: Persist the discovery flag ───────────────────────────────
    // Value 1 = activated. Storing this in VQuestManager means it survives
    // saves and scene transitions  -  the beacon won't reset on level reload.
    if (QuestMgr)
    {
        QuestMgr->SetFlag(GetDiscoveryFlagKey(), 1);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVLeyBeaconInteractable [%s]: VQuestManager not found. "
                 "Beacon activation state will not be persisted."),
            *GetName());
    }

    UE_LOG(LogTemp, Log,
        TEXT("AVLeyBeaconInteractable [%s]: Beacon '%s' activated. "
             "FlagKey='%s'."),
        *GetName(), *BeaconID.ToString(), *GetDiscoveryFlagKey().ToString());

    // ── Step 3: Notify Blueprint ──────────────────────────────────────────
    // Blueprint plays the activation particle effect and ambient light change.
    // Map reveal is also handled here  -  Blueprint reads the beacon's world
    // location and calls into the map widget to unveil the surrounding region.
    OnBeaconActivated(BeaconID);
}

FText AVLeyBeaconInteractable::GetInteractPromptText_Implementation() const
{
    // Build the display name portion  -  use set name or a generic fallback.
    const FText Name = BeaconDisplayName.IsEmpty()
        ? FText::FromString(TEXT("Beacon"))
        : BeaconDisplayName;

    if (IsActivated())
    {
        // Already active  -  show a status label. Phase 38 will change this to
        // "Fast Travel" once the fast-travel screen is implemented.
        return FText::Format(FText::FromString(TEXT("{0} (Active)")), Name);
    }

    return FText::Format(FText::FromString(TEXT("Activate {0}")), Name);
}

bool AVLeyBeaconInteractable::CanInteract_Implementation(AVValdruunPlayerController* Interactor) const
{
    // Beacons are always interactable.
    // Inactive → activate it.
    // Active → show fast-travel (Phase 38).
    // Hiding the prompt on an active beacon would be confusing since the player
    // expects to be able to open the fast-travel screen from here.
    return true;
}


// =============================================================================
// QUERY
// =============================================================================

bool AVLeyBeaconInteractable::IsActivated() const
{
    if (BeaconID == NAME_None)
    {
        return false;
    }

    if (UGameInstance* GI = GetGameInstance())
    {
        if (const UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>())
        {
            return QuestMgr->GetFlag(GetDiscoveryFlagKey()) != 0;
        }
    }

    return false;
}


// =============================================================================
// PRIVATE
// =============================================================================

FName AVLeyBeaconInteractable::GetDiscoveryFlagKey() const
{
    // Use the override if the designer set one; otherwise fall back to BeaconID.
    // This lets quest designers use a custom flag key if needed (e.g. if the
    // beacon activation is gated by a quest rather than just exploration).
    return (DiscoveryFlagOverride != NAME_None) ? DiscoveryFlagOverride : BeaconID;
}
