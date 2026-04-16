#include "VNPCScheduleExecutor.h"

#include "VNPCScheduleExceptionSystem.h"
#include "VNPCCharacter.h"
#include "VNPCData.h"
#include "VNPCManager.h"
#include "VNPCNavigationComponent.h"
#include "World/VTimeSubsystem.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"     // GetGameInstance


// =============================================================================
// CONSTRUCTOR
// =============================================================================

UVNPCScheduleExecutor::UVNPCScheduleExecutor()
{
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVNPCScheduleExecutor::Initialize(UObject* InWorldContext, FName InZoneID)
{
    // Guard against double-initialization (level reloads, hot-reload edge cases).
    if (bIsActive)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VNPCScheduleExecutor: Initialize called on an already-active "
                    "executor for zone '%s'. Call Shutdown() first."),
               *ManagedZoneID.ToString());
        return;
    }

    if (!InWorldContext || InZoneID == NAME_None)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VNPCScheduleExecutor: Initialize called with null WorldContext "
                    "or empty ZoneID. Executor will not be active."));
        return;
    }

    WorldContext   = InWorldContext;
    ManagedZoneID  = InZoneID;
    bIsActive      = true;

    // Bind to VTimeSubsystem so we get notified on every zone transition.
    UGameInstance* GI = UGameplayStatics::GetGameInstance(InWorldContext);
    if (!GI)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VNPCScheduleExecutor [%s]: Initialize  -  no GameInstance found. "
                    "Schedule executor will not respond to time changes."),
               *InZoneID.ToString());
        return;
    }

    UVTimeSubsystem* TimeSys = GI->GetSubsystem<UVTimeSubsystem>();
    if (!TimeSys)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VNPCScheduleExecutor [%s]: Initialize  -  VTimeSubsystem not found. "
                    "Schedule executor will not respond to time changes."),
               *InZoneID.ToString());
        return;
    }

    TimeSys->OnTimezoneChanged.AddDynamic(
        this, &UVNPCScheduleExecutor::HandleTimezoneChanged);

    // Apply the current time zone immediately so NPCs start at the correct
    // positions when a zone loads in the middle of the day (not just at Dawn).
    const EVTimeZone CurrentZone = TimeSys->GetCurrentTimeZone();
    RefreshAllNPCs(CurrentZone);

    UE_LOG(LogTemp, Log,
           TEXT("VNPCScheduleExecutor: Initialized for zone '%s'. "
                "Applied zone '%d' schedule to all NPCs immediately."),
           *InZoneID.ToString(), static_cast<int32>(CurrentZone));
}

void UVNPCScheduleExecutor::Shutdown()
{
    if (!bIsActive)
    {
        return;
    }

    // Unbind from VTimeSubsystem to stop receiving zone change events.
    if (WorldContext.IsValid())
    {
        UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContext.Get());
        if (GI)
        {
            UVTimeSubsystem* TimeSys = GI->GetSubsystem<UVTimeSubsystem>();
            if (TimeSys)
            {
                TimeSys->OnTimezoneChanged.RemoveDynamic(
                    this, &UVNPCScheduleExecutor::HandleTimezoneChanged);
            }
        }
    }

    bIsActive     = false;
    ManagedZoneID = NAME_None;
    WorldContext.Reset();

    UE_LOG(LogTemp, Log,
           TEXT("VNPCScheduleExecutor: Shutdown complete."));
}


// =============================================================================
// MANUAL DISPATCH
// =============================================================================

void UVNPCScheduleExecutor::RefreshAllNPCs(EVTimeZone Zone)
{
    if (!bIsActive || !WorldContext.IsValid())
    {
        return;
    }

    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContext.Get());
    if (!GI)
    {
        return;
    }

    // Get all registered NPCs from VNPCManager that belong to our zone (city).
    // VNPCManager::GetNPCsInCity() filters by HomeCity, which matches ManagedZoneID
    // for city-based zones. Dungeon or camp zones may have no NPCs — that's fine.
    UVNPCManager* NPCManager = GI->GetSubsystem<UVNPCManager>();
    if (!NPCManager)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VNPCScheduleExecutor [%s]: RefreshAllNPCs  -  "
                    "VNPCManager subsystem not found."),
               *ManagedZoneID.ToString());
        return;
    }

    TArray<AVNPCCharacter*> NPCsInZone = NPCManager->GetNPCsInCity(ManagedZoneID);

    for (AVNPCCharacter* NPC : NPCsInZone)
    {
        if (IsValid(NPC))
        {
            DispatchScheduleToNPC(NPC, Zone);
        }
    }

    UE_LOG(LogTemp, Verbose,
           TEXT("VNPCScheduleExecutor [%s]: RefreshAllNPCs  -  "
                "dispatched zone '%d' schedule to %d NPCs."),
           *ManagedZoneID.ToString(), static_cast<int32>(Zone), NPCsInZone.Num());
}

void UVNPCScheduleExecutor::RefreshSingleNPC(AVNPCCharacter* NPC, EVTimeZone Zone)
{
    if (!bIsActive || !IsValid(NPC))
    {
        return;
    }

    DispatchScheduleToNPC(NPC, Zone);
}


// =============================================================================
// DELEGATE HANDLER
// =============================================================================

void UVNPCScheduleExecutor::HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone)
{
    // Dispatch the new zone schedule to every NPC in this zone.
    RefreshAllNPCs(NewZone);
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVNPCScheduleExecutor::DispatchScheduleToNPC(AVNPCCharacter* NPC, EVTimeZone Zone)
{
    if (!IsValid(NPC))
    {
        return;
    }

    const UVNPCData* Data = NPC->NPCDataAsset;
    if (!Data)
    {
        // The NPC hasn't been initialized yet (BeginPlay hasn't run, or the
        // data asset was not assigned in the editor). Skip silently.
        return;
    }

    // Check for schedule exceptions BEFORE applying normal schedule.
    // VNPCScheduleExceptionSystem overrides the day/night schedule for scripted
    // events (tribunals, celebrations, crises). HideNPC is handled here; all
    // other exception types (ForceLocation, ForceDialogue, AddNPC) are handled
    // by Blueprint via OnExceptionApplied.
    UGameInstance* GI_Exception = UGameplayStatics::GetGameInstance(WorldContext.Get());
    UVNPCScheduleExceptionSystem* ExceptionSys = GI_Exception
        ? GI_Exception->GetSubsystem<UVNPCScheduleExceptionSystem>()
        : nullptr;

    if (ExceptionSys && ExceptionSys->IsNPCHidden(Data->NPCID))
    {
        // Reuse ApplyNightVisibility with bNight=true to hide + disable collision
        // in exactly the same way night-hiding works for Generic NPCs.
        ApplyNightVisibility(NPC, /*bNight=*/true);

        UE_LOG(LogTemp, Log,
               TEXT("[VNPCScheduleExecutor] NPC '%s' is hidden by an active schedule "
                    "exception. Skipping normal schedule dispatch."),
               *Data->NPCID.ToString());
        return;
    }

    // Apply night visibility rules before attempting navigation.
    // Generic NPCs are hidden at night; named NPCs never are.
    const bool bIsNight = (Zone == EVTimeZone::Night);
    ApplyNightVisibility(NPC, bIsNight);

    // If the NPC has no schedule defined, it stays wherever it was placed.
    if (!Data->Schedule)
    {
        return;
    }

    // Find the schedule slot for the new zone.
    const FVScheduleSlot* Slot = Data->Schedule->GetSlotForZone(Zone);
    if (!Slot)
    {
        // No slot for this zone — NPC stays at its last position.
        // This is intentional and common (e.g. an NPC only has Day + Night slots).
        return;
    }

    // Find the navigation component and request a move to the slot's position.
    UVNPCNavigationComponent* NavComp =
        NPC->FindComponentByClass<UVNPCNavigationComponent>();

    if (!NavComp)
    {
        // Navigation component is optional. NPCs without it (e.g. static
        // ambient figures, background characters) simply stay put.
        return;
    }

    NavComp->MoveToSchedulePosition(*Slot);
}

void UVNPCScheduleExecutor::ApplyNightVisibility(AVNPCCharacter* NPC, bool bNight)
{
    if (!IsValid(NPC) || !NPC->NPCDataAsset)
    {
        return;
    }

    const EVNPCType NPCType = NPC->GetNPCType();

    // Only Generic ambient NPCs are hidden at night. Named NPCs (KeyNPC, Shopkeeper,
    // GuildContact, Innkeeper, Blacksmith, Alchemist, Runesoul, TravelingMerchant)
    // stay visible and navigate to their indoor Night schedule slot instead.
    if (NPCType == EVNPCType::Generic)
    {
        // True at Night → hidden. True at any other zone → visible.
        NPC->SetActorHiddenInGame(bNight);

        // Also disable collision while hidden so the player can't accidentally
        // interact with invisible ambient NPCs.
        NPC->SetActorEnableCollision(!bNight);
    }
}
