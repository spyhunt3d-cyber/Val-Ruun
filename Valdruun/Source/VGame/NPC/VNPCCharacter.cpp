#include "VNPCCharacter.h"

// NPC data assets  -  identity, dialogue, schedule.
#include "NPC/VNPCData.h"
#include "NPC/VNPCSchedule.h"

// Subsystems  -  dialogue start, standing check, chapter query.
#include "Dialogue/VDialogueManager.h"
#include "Quests/VCityStanding.h"
#include "VGameFlowManager.h"
#include "NPC/VNPCManager.h"

// Time subsystem  -  schedule binding.
#include "World/VTimeSubsystem.h"

// UE5 helpers.
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVNPCCharacter::AVNPCCharacter()
{
    // NPCs do not need Tick  -  all event-driven (schedule changes, interactions).
    PrimaryActorTick.bCanEverTick = false;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void AVNPCCharacter::BeginPlay()
{
    Super::BeginPlay();

    // Initialize from the editor-assigned data asset.
    // If NPCDataAsset is not set, InitializeFromData logs an error and returns.
    InitializeFromData(NPCDataAsset);

    // Bind to the time subsystem so schedule changes fire automatically.
    // Only bind if this NPC has a schedule  -  unscheduled NPCs don't need it.
    if (NPCDataAsset && NPCDataAsset->Schedule)
    {
        UGameInstance* GI = GetGameInstance();
        UVTimeSubsystem* TimeSub = GI ? GI->GetSubsystem<UVTimeSubsystem>() : nullptr;
        if (TimeSub)
        {
            TimeSub->OnTimezoneChanged.AddDynamic(this, &AVNPCCharacter::HandleTimezoneChanged);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("AVNPCCharacter::BeginPlay  -  '%s' has a schedule but VTimeSubsystem "
                     "is not available. Schedule-based movement will not fire."),
                *GetName());
        }
    }
}

void AVNPCCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Unregister from VNPCManager so the registry stays clean.
    UGameInstance* GI = GetGameInstance();
    UVNPCManager* NPCMgr = GI ? GI->GetSubsystem<UVNPCManager>() : nullptr;
    if (NPCMgr)
    {
        NPCMgr->UnregisterNPC(this);
    }

    // Unbind time subsystem delegate to prevent stale callbacks.
    UVTimeSubsystem* TimeSub = GI ? GI->GetSubsystem<UVTimeSubsystem>() : nullptr;
    if (TimeSub)
    {
        TimeSub->OnTimezoneChanged.RemoveDynamic(this, &AVNPCCharacter::HandleTimezoneChanged);
    }

    Super::EndPlay(EndPlayReason);
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void AVNPCCharacter::InitializeFromData(UVNPCData* InData)
{
    // Guard: prevent double-initialization.
    if (bInitialized)
    {
        return;
    }

    // Validate data asset.
    if (!InData)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVNPCCharacter::InitializeFromData  -  '%s' has no NPCDataAsset assigned. "
                 "This NPC will not function. Assign a DA_NPC_* asset in the editor."),
            *GetName());
        return;
    }

    if (InData->NPCID.IsNone())
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVNPCCharacter::InitializeFromData  -  NPC data asset on '%s' has no NPCID. "
                 "Every NPC data asset must have a unique NPCID assigned."),
            *GetName());
        return;
    }

    // Store the data asset reference.
    NPCDataAsset = InData;
    bInitialized = true;

    UE_LOG(LogTemp, Log,
        TEXT("AVNPCCharacter::InitializeFromData  -  initialized '%s' (NPC: %s, Type: %d, City: %s)."),
        *GetName(),
        *InData->NPCID.ToString(),
        static_cast<int32>(InData->NPCType),
        *InData->HomeCity.ToString());

    // Register with VNPCManager so it can find this NPC by ID and city.
    UGameInstance* GI = GetGameInstance();
    UVNPCManager* NPCMgr = GI ? GI->GetSubsystem<UVNPCManager>() : nullptr;
    if (NPCMgr)
    {
        NPCMgr->RegisterNPC(this);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVNPCCharacter::InitializeFromData  -  VNPCManager not found. "
                 "NPC '%s' will not be registered. Chapter gating will not apply."),
            *InData->NPCID.ToString());
    }

    // Notify Blueprint  -  the Blueprint subclass sets the correct mesh, materials, etc.
    OnNPCInitialized(InData);
}


// =============================================================================
// INTERACTION
// =============================================================================

void AVNPCCharacter::Interact(AActor* Interactor)
{
    // Validate preconditions.
    if (!NPCDataAsset)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVNPCCharacter::Interact  -  '%s' has no NPCDataAsset. Cannot interact."),
            *GetName());
        return;
    }

    UGameInstance* GI = GetGameInstance();
    UVDialogueManager* DlgMgr = GI ? GI->GetSubsystem<UVDialogueManager>() : nullptr;
    if (!DlgMgr)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVNPCCharacter::Interact  -  VDialogueManager not found. "
                 "NPC '%s' cannot start dialogue."),
            *NPCDataAsset->NPCID.ToString());
        return;
    }

    // If dialogue is already active, don't start a second one.
    if (DlgMgr->IsDialogueActive())
    {
        return;
    }

    // Select the dialogue asset based on standing.
    // KeyNPC types bypass the standing check  -  they always use the main dialogue.
    UVDialogueData* DialogueToPlay = nullptr;

    if (NPCDataAsset->NPCType == EVNPCType::KeyNPC || HasRequiredStanding())
    {
        // Full service dialogue.
        DialogueToPlay = NPCDataAsset->DialogueData;
    }
    else
    {
        // Below minimum standing  -  cold refusal dialogue.
        DialogueToPlay = NPCDataAsset->LowStandingDialogue
                       ? NPCDataAsset->LowStandingDialogue.Get()
                       : NPCDataAsset->DialogueData.Get();    // Fallback to main if no refusal asset

        UE_LOG(LogTemp, Log,
            TEXT("AVNPCCharacter::Interact  -  player standing too low for '%s'. "
                 "Playing low-standing dialogue."),
            *NPCDataAsset->NPCID.ToString());
    }

    if (!DialogueToPlay)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVNPCCharacter::Interact  -  NPC '%s' has no dialogue asset assigned. "
                 "Assign a DA_Dialogue_* asset to DA_NPC_%s->DialogueData."),
            *NPCDataAsset->NPCID.ToString(), *NPCDataAsset->NPCID.ToString());
        return;
    }

    DlgMgr->StartDialogue(DialogueToPlay);
}

FText AVNPCCharacter::GetInteractPromptText_Implementation() const
{
    if (!NPCDataAsset)
    {
        return FText::FromString("Talk");
    }

    // Default: "Talk to [Name]"
    return FText::Format(
        NSLOCTEXT("NPC", "TalkPrompt", "Talk to {0}"),
        NPCDataAsset->DisplayName);
}

bool AVNPCCharacter::CanInteract_Implementation(AActor* Interactor) const
{
    // Can't interact if not initialized.
    if (!NPCDataAsset || !bInitialized)
    {
        return false;
    }

    // Can't interact if dialogue is already active.
    UGameInstance* GI = GetGameInstance();
    UVDialogueManager* DlgMgr = GI ? GI->GetSubsystem<UVDialogueManager>() : nullptr;
    if (DlgMgr && DlgMgr->IsDialogueActive())
    {
        return false;
    }

    // Can't interact if the chapter requirement isn't met.
    if (!IsAvailableInCurrentChapter())
    {
        return false;
    }

    // Hidden NPCs (Night visibility rule) can't be interacted with.
    if (IsHidden())
    {
        return false;
    }

    return true;
}


// =============================================================================
// SCHEDULE
// =============================================================================

void AVNPCCharacter::UpdateScheduledLocation_Implementation(EVTimeZone NewZone)
{
    if (!NPCDataAsset || !NPCDataAsset->Schedule)
    {
        return;
    }

    const FVScheduleSlot* Slot = NPCDataAsset->Schedule->GetSlotForZone(NewZone);

    // Generic NPCs are hidden at Night and shown at Dawn/Day/Dusk.
    // KeyNPCs and named NPCs are never hidden  -  they go to their indoor Night slot.
    if (NewZone == EVTimeZone::Night
        && NPCDataAsset->NPCType == EVNPCType::Generic)
    {
        SetActorHiddenInGame(true);
        return;
    }

    // Show the NPC if it was previously hidden (coming back from Night).
    if (IsHidden())
    {
        SetActorHiddenInGame(false);
    }

    if (!Slot || Slot->LocationTag.IsNone())
    {
        // No slot for this zone  -  NPC stays put.
        return;
    }

    // Fire the Blueprint event so the AI move can be triggered.
    OnScheduledLocationChanged(Slot->LocationTag, Slot->bIndoors);
}


// =============================================================================
// QUERIES
// =============================================================================

FName AVNPCCharacter::GetNPCID() const
{
    return NPCDataAsset ? NPCDataAsset->NPCID : NAME_None;
}

EVNPCType AVNPCCharacter::GetNPCType() const
{
    return NPCDataAsset ? NPCDataAsset->NPCType : EVNPCType::Generic;
}

FName AVNPCCharacter::GetHomeCity() const
{
    return NPCDataAsset ? NPCDataAsset->HomeCity : NAME_None;
}

bool AVNPCCharacter::IsAvailableInCurrentChapter() const
{
    if (!NPCDataAsset)
    {
        return false;
    }

    // Chapter 0 = always available.
    if (NPCDataAsset->RequiredChapter == 0)
    {
        return true;
    }

    UGameInstance* GI = GetGameInstance();
    UVGameFlowManager* FlowMgr = GI ? GI->GetSubsystem<UVGameFlowManager>() : nullptr;
    if (!FlowMgr)
    {
        // Fail-open: if we can't read the chapter, allow the NPC.
        return true;
    }

    return FlowMgr->GetCurrentChapter() >= NPCDataAsset->RequiredChapter;
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

bool AVNPCCharacter::HasRequiredStanding() const
{
    if (!NPCDataAsset)
    {
        return true;
    }

    // KeyNPCs ignore standing.
    if (NPCDataAsset->NPCType == EVNPCType::KeyNPC)
    {
        return true;
    }

    // Neutral standing (2) or higher = always allowed by default.
    if (NPCDataAsset->RequiredStanding == EVStandingLevel::Neutral
        || NPCDataAsset->RequiredStanding == EVStandingLevel::Exiled)
    {
        // Neutral is the minimum; Exiled NPCs would be unreachable anyway.
        return true;
    }

    UGameInstance* GI = GetGameInstance();
    UVCityStanding* CitySub = GI ? GI->GetSubsystem<UVCityStanding>() : nullptr;
    if (!CitySub)
    {
        // Fail-open: if city standing unavailable, allow the interaction.
        return true;
    }

    const EVStandingLevel PlayerStanding = CitySub->GetStanding(NPCDataAsset->HomeCity);
    return static_cast<uint8>(PlayerStanding) >= static_cast<uint8>(NPCDataAsset->RequiredStanding);
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void AVNPCCharacter::HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone)
{
    // Route to the BlueprintNativeEvent so Blueprint can also respond.
    UpdateScheduledLocation(NewZone);
}
