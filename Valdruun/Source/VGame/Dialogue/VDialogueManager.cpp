#include "VDialogueManager.h"

// UE5 game instance access
#include "Engine/GameInstance.h"

// Other subsystems that dialogue modifies
#include "Quests/VQuestManager.h"
#include "Companions/VApprovalSystem.h"
#include "Quests/VCityStanding.h"

// Protagonist (for shadow state check)
#include "Characters/VProtagonist.h"

// Player controller to get the pawn
#include "GameFramework/PlayerController.h"

// Logging
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogDialogue, Log, All);


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVDialogueManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Register all pre-authored speaker data assets from the array set in the editor.
    // Blueprint or the Game Instance should populate AllSpeakerData before gameplay.
    for (UVSpeakerDisplayData* SpeakerData : AllSpeakerData)
    {
        RegisterSpeakerData(SpeakerData);
    }

    UE_LOG(LogDialogue, Log,
        TEXT("VDialogueManager initialized. Registered %d speaker data assets."),
        SpeakerDataRegistry.Num());
}


// ─────────────────────────────────────────────────────────────────────────────
// SPEAKER DATA REGISTRY
// ─────────────────────────────────────────────────────────────────────────────

void UVDialogueManager::RegisterSpeakerData(UVSpeakerDisplayData* SpeakerData)
{
    // Silently skip null or unnamed entries  -  the editor may have empty slots.
    if (!SpeakerData || SpeakerData->SpeakerID == NAME_None)
    {
        return;
    }

    // Warn if two assets share the same SpeakerID  -  the later one wins.
    if (SpeakerDataRegistry.Contains(SpeakerData->SpeakerID))
    {
        UE_LOG(LogDialogue, Warning,
            TEXT("VDialogueManager: Duplicate SpeakerID '%s' registered. Overwriting previous entry."),
            *SpeakerData->SpeakerID.ToString());
    }

    SpeakerDataRegistry.Add(SpeakerData->SpeakerID, SpeakerData);
}

UVSpeakerDisplayData* UVDialogueManager::GetSpeakerData(FName SpeakerID) const
{
    // Return the registered data asset for this speaker, or null if unknown.
    if (const TObjectPtr<UVSpeakerDisplayData>* Found = SpeakerDataRegistry.Find(SpeakerID))
    {
        return *Found;
    }

    UE_LOG(LogDialogue, Warning,
        TEXT("VDialogueManager: Speaker '%s' not found in registry. Portrait will be missing."),
        *SpeakerID.ToString());
    return nullptr;
}


// ─────────────────────────────────────────────────────────────────────────────
// DIALOGUE CONTROL
// ─────────────────────────────────────────────────────────────────────────────

bool UVDialogueManager::StartDialogue(UVDialogueData* InDialogueData)
{
    // Reject null assets  -  caller must pass a valid DataAsset.
    if (!InDialogueData)
    {
        UE_LOG(LogDialogue, Error,
            TEXT("VDialogueManager::StartDialogue called with null dialogue data."));
        return false;
    }

    // Block if another dialogue is already running  -  only one conversation at a time.
    if (IsDialogueActive())
    {
        UE_LOG(LogDialogue, Warning,
            TEXT("VDialogueManager: Tried to start '%s' but '%s' is already active. Ignoring."),
            *InDialogueData->DialogueID.ToString(),
            *CurrentDialogueData->DialogueID.ToString());
        return false;
    }

    // In Debug/Development builds, validate all node references before starting.
    // This catches dangling NextNodeID values authored in the editor.
#if !UE_BUILD_SHIPPING
    if (!InDialogueData->ValidateNodes())
    {
        UE_LOG(LogDialogue, Error,
            TEXT("VDialogueManager: Dialogue '%s' failed node validation. Check for broken NextNodeID references."),
            *InDialogueData->DialogueID.ToString());
        // Do NOT block the dialogue even on validation failure  -  we warn but continue,
        // so playtesting can proceed without a full fix.
    }
#endif

    // Set the active dialogue state.
    CurrentDialogueData = InDialogueData;
    CurrentNodeID = NAME_None; // Will be set by DisplayNode() below.

    // Broadcast that dialogue has started so VDialogueWidget can show itself.
    OnDialogueStarted.Broadcast(InDialogueData->DialogueID);

    UE_LOG(LogDialogue, Log,
        TEXT("VDialogueManager: Starting dialogue '%s'."),
        *InDialogueData->DialogueID.ToString());

    // Begin displaying the first node.
    DisplayNode(InDialogueData->RootNodeID);

    return true;
}

bool UVDialogueManager::AdvanceLinear()
{
    // No-op if no dialogue is running.
    if (!IsDialogueActive())
    {
        return false;
    }

    // Get the current node to check its flow mode.
    const FVDialogueNode* Node = GetCurrentNode();
    if (!Node)
    {
        UE_LOG(LogDialogue, Error,
            TEXT("VDialogueManager::AdvanceLinear: CurrentNodeID '%s' not found in dialogue data."),
            *CurrentNodeID.ToString());
        EndDialogueInternal();
        return false;
    }

    // Block advancement if this node has choices  -  player must select one.
    if (Node->Choices.Num() > 0)
    {
        UE_LOG(LogDialogue, Warning,
            TEXT("VDialogueManager::AdvanceLinear: Node '%s' has choices. Use SelectChoice() instead."),
            *CurrentNodeID.ToString());
        return false;
    }

    // Advance to NextNodeID (or end dialogue if it's NAME_None).
    DisplayNode(Node->NextNodeID);
    return true;
}

bool UVDialogueManager::SelectChoice(int32 FilteredChoiceIndex)
{
    // No-op if no dialogue is running.
    if (!IsDialogueActive())
    {
        return false;
    }

    // Validate index against the filtered choices (not the raw node choices).
    if (!CachedFilteredChoices.IsValidIndex(FilteredChoiceIndex))
    {
        UE_LOG(LogDialogue, Error,
            TEXT("VDialogueManager::SelectChoice: Index %d is out of range (filtered choices: %d)."),
            FilteredChoiceIndex, CachedFilteredChoices.Num());
        return false;
    }

    const FVDialogueChoice& ChosenChoice = CachedFilteredChoices[FilteredChoiceIndex];

    // Tell listeners which choice was made (before we apply effects and move).
    OnChoiceSelected.Broadcast(CurrentNodeID, FilteredChoiceIndex);

    // Apply the choice's side effects (flag, approval, standing).
    ApplyChoiceEffects(ChosenChoice);

    // Advance to the next node named by this choice (NAME_None ends the dialogue).
    DisplayNode(ChosenChoice.NextNodeID);

    return true;
}

void UVDialogueManager::ForceEndDialogue()
{
    if (!IsDialogueActive())
    {
        return;
    }

    UE_LOG(LogDialogue, Log,
        TEXT("VDialogueManager: Force-ending dialogue '%s'."),
        *CurrentDialogueData->DialogueID.ToString());

    EndDialogueInternal();
}


// ─────────────────────────────────────────────────────────────────────────────
// DIALOGUE QUERIES
// ─────────────────────────────────────────────────────────────────────────────

bool UVDialogueManager::IsDialogueActive() const
{
    // A dialogue is active when we have a valid DataAsset loaded.
    return CurrentDialogueData != nullptr;
}

const FVDialogueNode* UVDialogueManager::GetCurrentNode() const
{
    if (!CurrentDialogueData)
    {
        return nullptr;
    }

    // Delegate the lookup to UVDialogueData::FindNode().
    return CurrentDialogueData->FindNode(CurrentNodeID);
}

FVDialogueNode UVDialogueManager::GetCurrentNodeData() const
{
    // Return a value copy of the current node so Blueprint can access all fields.
    // If no dialogue is active (or the node lookup fails), return a default node.
    const FVDialogueNode* Node = GetCurrentNode();
    if (!Node)
    {
        return FVDialogueNode{};
    }
    return *Node;
}

TArray<FVDialogueChoice> UVDialogueManager::GetFilteredChoices() const
{
    // Return the pre-built filtered list. It is rebuilt every DisplayNode() call.
    return CachedFilteredChoices;
}

bool UVDialogueManager::IsProtagonistShadow() const
{
    // Walk: world → first player controller → pawn → cast to VProtagonist.
    UWorld* World = GetWorld();
    if (!World)
    {
        return false;
    }

    APlayerController* PC = World->GetFirstPlayerController();
    if (!PC)
    {
        return false;
    }

    AVProtagonist* Protagonist = Cast<AVProtagonist>(PC->GetPawn());
    if (!Protagonist)
    {
        // Player might be in a menu or cinematic  -  safe default is "not shadow."
        return false;
    }

    return Protagonist->bIsShadow;
}

FName UVDialogueManager::GetCurrentDialogueID() const
{
    if (!CurrentDialogueData)
    {
        return NAME_None;
    }
    return CurrentDialogueData->DialogueID;
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVDialogueManager::DisplayNode(FName NodeID)
{
    // NAME_None signals the end of the conversation.
    if (NodeID == NAME_None)
    {
        EndDialogueInternal();
        return;
    }

    // Make sure the dialogue asset has this node.
    if (!CurrentDialogueData || !CurrentDialogueData->HasNode(NodeID))
    {
        UE_LOG(LogDialogue, Error,
            TEXT("VDialogueManager::DisplayNode: Node '%s' not found in dialogue '%s'. Ending dialogue."),
            *NodeID.ToString(),
            CurrentDialogueData ? *CurrentDialogueData->DialogueID.ToString() : TEXT("<null>"));
        EndDialogueInternal();
        return;
    }

    // Update the tracked current node.
    CurrentNodeID = NodeID;

    // Look up the node struct (we know it exists from HasNode above).
    const FVDialogueNode* Node = CurrentDialogueData->FindNode(NodeID);
    if (!Node)
    {
        // Should be unreachable given HasNode passed, but log defensively.
        UE_LOG(LogDialogue, Error,
            TEXT("VDialogueManager::DisplayNode: FindNode returned null after HasNode passed for '%s'. Ending dialogue."),
            *NodeID.ToString());
        EndDialogueInternal();
        return;
    }

    // Fire on-display effects BEFORE broadcasting, so listeners see current state.
    ApplyNodeDisplayEffects(*Node);

    // Build the filtered choices list for this node so GetFilteredChoices() is ready.
    RebuildFilteredChoices(*Node);

    // Tell the widget (and other listeners) a new node is now active.
    OnNodeDisplayed.Broadcast(NodeID);

    UE_LOG(LogDialogue, Verbose,
        TEXT("VDialogueManager: Displaying node '%s' (Speaker: '%s', Choices: %d)."),
        *NodeID.ToString(), *Node->SpeakerID.ToString(), CachedFilteredChoices.Num());
}

void UVDialogueManager::ApplyNodeDisplayEffects(const FVDialogueNode& Node)
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogDialogue, Error,
            TEXT("VDialogueManager::ApplyNodeDisplayEffects: No GameInstance found."));
        return;
    }

    //  -  Decision flag  - 
    if (Node.DisplaySetsFlagName != NAME_None)
    {
        UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>();
        if (QM)
        {
            QM->SetFlag(Node.DisplaySetsFlagName, Node.DisplaySetsFlagValue);
        }
        else
        {
            UE_LOG(LogDialogue, Error,
                TEXT("VDialogueManager: VQuestManager subsystem not found. Cannot set display flag '%s'."),
                *Node.DisplaySetsFlagName.ToString());
        }
    }

    //  -  Companion approval  - 
    if (Node.DisplayApprovalChanges.Num() > 0)
    {
        UVApprovalSystem* AS = GI->GetSubsystem<UVApprovalSystem>();
        if (AS)
        {
            for (const TPair<FName, int32>& Pair : Node.DisplayApprovalChanges)
            {
                AS->ModifyApproval(Pair.Key, Pair.Value);
            }
        }
        else
        {
            UE_LOG(LogDialogue, Error,
                TEXT("VDialogueManager: VApprovalSystem subsystem not found. Cannot apply display approval changes."));
        }
    }

    //  -  City standing  - 
    if (Node.DisplayStandingChanges.Num() > 0)
    {
        UVCityStanding* CS = GI->GetSubsystem<UVCityStanding>();
        if (CS)
        {
            for (const TPair<FName, int32>& Pair : Node.DisplayStandingChanges)
            {
                CS->ModifyStanding(Pair.Key, Pair.Value);
            }
        }
        else
        {
            UE_LOG(LogDialogue, Error,
                TEXT("VDialogueManager: VCityStanding subsystem not found. Cannot apply display standing changes."));
        }
    }
}

void UVDialogueManager::ApplyChoiceEffects(const FVDialogueChoice& Choice)
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogDialogue, Error,
            TEXT("VDialogueManager::ApplyChoiceEffects: No GameInstance found."));
        return;
    }

    //  -  Decision flag  - 
    if (Choice.SetsFlagName != NAME_None)
    {
        UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>();
        if (QM)
        {
            QM->SetFlag(Choice.SetsFlagName, Choice.SetsFlagValue);
        }
        else
        {
            UE_LOG(LogDialogue, Error,
                TEXT("VDialogueManager: VQuestManager not found. Cannot set choice flag '%s'."),
                *Choice.SetsFlagName.ToString());
        }
    }

    //  -  Companion approval  - 
    if (Choice.ApprovalChanges.Num() > 0)
    {
        UVApprovalSystem* AS = GI->GetSubsystem<UVApprovalSystem>();
        if (AS)
        {
            for (const TPair<FName, int32>& Pair : Choice.ApprovalChanges)
            {
                AS->ModifyApproval(Pair.Key, Pair.Value);
            }
        }
        else
        {
            UE_LOG(LogDialogue, Error,
                TEXT("VDialogueManager: VApprovalSystem not found. Cannot apply choice approval changes."));
        }
    }

    //  -  City standing  - 
    if (Choice.StandingChanges.Num() > 0)
    {
        UVCityStanding* CS = GI->GetSubsystem<UVCityStanding>();
        if (CS)
        {
            for (const TPair<FName, int32>& Pair : Choice.StandingChanges)
            {
                CS->ModifyStanding(Pair.Key, Pair.Value);
            }
        }
        else
        {
            UE_LOG(LogDialogue, Error,
                TEXT("VDialogueManager: VCityStanding not found. Cannot apply choice standing changes."));
        }
    }
}

void UVDialogueManager::RebuildFilteredChoices(const FVDialogueNode& Node)
{
    // Clear the previous node's choices first.
    CachedFilteredChoices.Empty();

    if (Node.Choices.Num() == 0)
    {
        // Linear node  -  no choices to filter.
        return;
    }

    UGameInstance* GI = GetGameInstance();
    UVQuestManager* QM = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;

    for (const FVDialogueChoice& Choice : Node.Choices)
    {
        // A choice with no required flag is always visible.
        if (Choice.RequiredFlag == NAME_None)
        {
            CachedFilteredChoices.Add(Choice);
            continue;
        }

        // If we can't access the quest manager, show all gated choices so dialogue
        // doesn't silently produce empty choice lists. Warn loudly.
        if (!QM)
        {
            UE_LOG(LogDialogue, Error,
                TEXT("VDialogueManager: VQuestManager not found. Showing all choices regardless of RequiredFlag."));
            CachedFilteredChoices.Add(Choice);
            continue;
        }

        // Show the choice only if the required flag meets the minimum threshold.
        const int32 FlagValue = QM->GetFlag(Choice.RequiredFlag);
        if (FlagValue >= Choice.RequiredFlagMinValue)
        {
            CachedFilteredChoices.Add(Choice);
        }
    }
}

void UVDialogueManager::EndDialogueInternal()
{
    // Grab the dialogue ID before we clear state, so OnDialogueEnded gets the right value.
    const FName EndedDialogueID = CurrentDialogueData
        ? CurrentDialogueData->DialogueID
        : NAME_None;

    // Clear all active dialogue state.
    CurrentDialogueData = nullptr;
    CurrentNodeID = NAME_None;
    CachedFilteredChoices.Empty();

    // Notify all listeners (widget hides itself here).
    OnDialogueEnded.Broadcast(EndedDialogueID);

    UE_LOG(LogDialogue, Log,
        TEXT("VDialogueManager: Dialogue '%s' ended."),
        *EndedDialogueID.ToString());
}
