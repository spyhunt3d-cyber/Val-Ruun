#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VDialogueData.h"
#include "VSpeakerDisplayData.h"
#include "VDialogueManager.generated.h"

// Broadcast when a dialogue conversation begins.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueStarted, FName, DialogueID);

// Broadcast when a new dialogue node begins displaying (after its on-display effects fire).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNodeDisplayed, FName, NodeID);

// Broadcast when the player selects a choice (before the next node loads).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnChoiceSelected, FName, NodeID, int32, ChoiceIndex);

// Broadcast when a dialogue conversation ends (either terminal node or all choices exhausted).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueEnded, FName, DialogueID);


/**
 * UVDialogueManager
 *
 * A UGameInstanceSubsystem that drives all dialogue conversations in Valdruun.
 * Lives for the entire game session and has access to all other subsystems.
 *
 * RESPONSIBILITIES
 * ─────────────────
 * • Start / end dialogue conversations from UVDialogueData assets.
 * • Walk the node tree, advancing via linear flow or player choice.
 * • Filter choice visibility by RequiredFlag before presenting to the widget.
 * • Apply on-display node effects (flags, approval, standing) automatically.
 * • Apply on-choice effects (flags, approval, standing) on player selection.
 * • Provide the current node and filtered choices to VDialogueWidget.
 * • Maintain a registry of UVSpeakerDisplayData assets, keyed by SpeakerID.
 *
 * SHADOW PROTAGONIST QUERY
 * ─────────────────────────
 * IsProtagonistShadow() returns true before character creation completes.
 * VDialogueWidget calls this to decide whether to show "[Action]" instead
 * of actual choice text, and whether to suppress the protagonist's name/portrait.
 *
 * DIALOGUE LIFECYCLE
 * ──────────────────
 * 1. Caller invokes StartDialogue(UVDialogueData*).
 * 2. VDialogueManager validates the asset, sets CurrentDialogueData and CurrentNodeID.
 * 3. OnDialogueStarted broadcasts.
 * 4. VDialogueManager calls DisplayCurrentNode() internally:
 *      a. Fires on-display side effects (flag, approval, standing).
 *      b. Broadcasts OnNodeDisplayed.
 * 5. If the node has choices: VDialogueWidget calls GetFilteredChoices() to populate buttons.
 * 6. If the node is linear: caller or widget calls AdvanceLinear() to move forward.
 * 7. When player selects a choice: caller invokes SelectChoice(ChoiceIndex).
 *      a. VDialogueManager applies choice side effects.
 *      b. Advances to choice.NextNodeID (or ends dialogue if NAME_None).
 * 8. Repeat from step 4 for the new node.
 * 9. When a terminal node is reached: OnDialogueEnded broadcasts.
 *
 * GDD reference: § 11.3 — Dialogue System Architecture
 */
UCLASS()
class VGAME_API UVDialogueManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initializes the manager with empty state.
     * Speaker data is registered later via RegisterSpeakerData() or
     * the bulk AllSpeakerData array.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // SPEAKER DATA REGISTRY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All speaker display data assets — set this in the editor (or Game Instance BP)
     * before any dialogue starts. VDialogueManager registers them all at Initialize().
     *
     * Place: Content/Dialogue/Speakers/<SpeakerName>_DisplayData
     * One asset per unique speaker (companions, named NPCs, Narrator, Protagonist).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dialogue|Speakers")
    TArray<TObjectPtr<UVSpeakerDisplayData>> AllSpeakerData;

    /**
     * Register a single speaker data asset so the dialogue system can look it up.
     * Called automatically for all entries in AllSpeakerData during Initialize().
     * Can also be called at runtime if a speaker is loaded late (e.g. DLC companions).
     * No-op if the asset is null or has a SpeakerID of NAME_None.
     *
     * @param SpeakerData  The data asset to register. Must have a valid SpeakerID.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialogue|Speakers")
    void RegisterSpeakerData(UVSpeakerDisplayData* SpeakerData);

    /**
     * Find a registered speaker data asset by SpeakerID.
     * Returns nullptr if the speaker is not registered — caller should handle.
     * VDialogueWidget calls this to get portrait textures and frame style.
     *
     * @param SpeakerID  The ID to look up (must match SpeakerDisplayData::SpeakerID).
     */
    UFUNCTION(BlueprintPure, Category = "Dialogue|Speakers")
    UVSpeakerDisplayData* GetSpeakerData(FName SpeakerID) const;


    // ─────────────────────────────────────────────────────────────────────
    // DIALOGUE CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Start a new dialogue conversation.
     * No-op if a dialogue is already active (logs a warning).
     * Validates the asset in Debug builds and warns on broken node references.
     * Fires OnDialogueStarted and then immediately displays the root node.
     *
     * @param InDialogueData  The dialogue asset to run. Must not be null.
     * @return                True if the dialogue started successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    bool StartDialogue(UVDialogueData* InDialogueData);

    /**
     * Advance a linear node (no choices) to its NextNodeID.
     * No-op if the current node has choices (player must select one first).
     * No-op if no dialogue is active.
     * Use this for NPC-only lines the player advances by pressing confirm.
     *
     * @return  True if the dialogue advanced, false if blocked or dialogue ended.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    bool AdvanceLinear();

    /**
     * Select a player choice by its index in the filtered choices list.
     * The index refers to GetFilteredChoices(), NOT FVDialogueNode::Choices directly,
     * because hidden choices are removed before display.
     * No-op if no dialogue is active or the index is out of range.
     * Applies all choice side effects, then advances to choice.NextNodeID.
     *
     * @param FilteredChoiceIndex  Index into the array returned by GetFilteredChoices().
     * @return                     True if the choice was applied successfully.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    bool SelectChoice(int32 FilteredChoiceIndex);

    /**
     * Immediately end the current dialogue, regardless of node state.
     * Used when the player is forcibly removed from dialogue (combat starts, etc.).
     * Broadcasts OnDialogueEnded. Clears all current dialogue state.
     * No-op if no dialogue is active.
     */
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void ForceEndDialogue();


    // ─────────────────────────────────────────────────────────────────────
    // DIALOGUE QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns true if a dialogue is currently active. */
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    bool IsDialogueActive() const;

    /**
     * Returns a const pointer to the current dialogue node being displayed.
     * Returns nullptr if no dialogue is active.
     * VDialogueWidget calls this to read DialogueText, SpeakerID, VoiceAsset, etc.
     */
    // Returns the current dialogue node (C++ only — struct pointer cannot be BlueprintPure).
    const FVDialogueNode* GetCurrentNode() const;

    /**
     * Blueprint-accessible version of GetCurrentNode().
     * Returns a VALUE COPY of the current node so Blueprint can read
     * DialogueText, SpeakerID, VoiceAsset, Expression, Choices, and side effects
     * without going through C++. Use this in OnNodeDisplayed handlers.
     *
     * Returns a default-constructed (empty) FVDialogueNode if no dialogue is active.
     * Always pair with IsDialogueActive() when the caller needs to distinguish
     * "no dialogue" from "dialogue with a default-ID node".
     */
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    FVDialogueNode GetCurrentNodeData() const;

    /**
     * Returns the subset of choices from the current node that are visible to the player.
     * Filters out any choice whose RequiredFlag is not met in VQuestManager.
     * The order is preserved from FVDialogueNode::Choices.
     *
     * Always use this — never read FVDialogueNode::Choices directly for display.
     * The indices returned here are what SelectChoice() expects.
     */
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    TArray<FVDialogueChoice> GetFilteredChoices() const;

    /**
     * Returns true if the protagonist is currently in Shadow state (pre-creation).
     * VDialogueWidget calls this to display "[Action]" instead of choice text,
     * and to suppress the protagonist's name/portrait.
     *
     * Reads VProtagonist::bIsShadow via the player controller's pawn.
     * Returns false if no protagonist pawn is found (safe default).
     */
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    bool IsProtagonistShadow() const;

    /**
     * Returns the ID of the currently running dialogue.
     * Returns NAME_None if no dialogue is active.
     */
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    FName GetCurrentDialogueID() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Broadcast when a dialogue conversation starts. VDialogueWidget subscribes here. */
    UPROPERTY(BlueprintAssignable, Category = "Dialogue")
    FOnDialogueStarted OnDialogueStarted;

    /** Broadcast when a new node begins displaying (after on-display effects fire). */
    UPROPERTY(BlueprintAssignable, Category = "Dialogue")
    FOnNodeDisplayed OnNodeDisplayed;

    /** Broadcast when the player selects a choice (before next node loads). */
    UPROPERTY(BlueprintAssignable, Category = "Dialogue")
    FOnChoiceSelected OnChoiceSelected;

    /** Broadcast when the dialogue ends. VDialogueWidget hides itself here. */
    UPROPERTY(BlueprintAssignable, Category = "Dialogue")
    FOnDialogueEnded OnDialogueEnded;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** The dialogue asset currently running. Null when no dialogue is active. */
    UPROPERTY()
    TObjectPtr<UVDialogueData> CurrentDialogueData = nullptr;

    /** The NodeID of the node currently being displayed. */
    UPROPERTY()
    FName CurrentNodeID = NAME_None;

    /**
     * Speaker data registry, keyed by SpeakerID.
     * Populated from AllSpeakerData at Initialize() and via RegisterSpeakerData().
     */
    UPROPERTY()
    TMap<FName, TObjectPtr<UVSpeakerDisplayData>> SpeakerDataRegistry;

    /**
     * Cached filtered choices for the current node.
     * Rebuilt every time DisplayCurrentNode() is called.
     * Stores the choices visible to the player after RequiredFlag filtering.
     * Kept in sync with CurrentNodeID — always use GetFilteredChoices() externally.
     */
    TArray<FVDialogueChoice> CachedFilteredChoices;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Load and process the given node ID:
     *   1. Looks up the node from CurrentDialogueData.
     *   2. Fires on-display side effects (flag write, approval, standing).
     *   3. Rebuilds CachedFilteredChoices by filtering node.Choices.
     *   4. Broadcasts OnNodeDisplayed.
     * Ends the dialogue and broadcasts OnDialogueEnded if NodeID is NAME_None or not found.
     *
     * @param NodeID  The node to display. Pass NAME_None to end the dialogue.
     */
    void DisplayNode(FName NodeID);

    /**
     * Apply all on-display side effects for the given node:
     *   - DisplaySetsFlagName / DisplaySetsFlagValue via VQuestManager::SetFlag()
     *   - DisplayApprovalChanges via VApprovalSystem::ModifyApproval()
     *   - DisplayStandingChanges via VCityStanding::ModifyStanding()
     *
     * Called internally by DisplayNode() before broadcasting OnNodeDisplayed.
     *
     * @param Node  The node whose on-display effects should fire.
     */
    void ApplyNodeDisplayEffects(const FVDialogueNode& Node);

    /**
     * Apply all side effects of a player choice:
     *   - SetsFlagName / SetsFlagValue via VQuestManager::SetFlag()
     *   - ApprovalChanges via VApprovalSystem::ModifyApproval()
     *   - StandingChanges via VCityStanding::ModifyStanding()
     *
     * Called internally by SelectChoice() before advancing to the next node.
     *
     * @param Choice  The choice the player selected.
     */
    void ApplyChoiceEffects(const FVDialogueChoice& Choice);

    /**
     * Rebuild the CachedFilteredChoices list from the current node's Choices.
     * A choice is included only if:
     *   - RequiredFlag is NAME_None (no gate), OR
     *   - VQuestManager::GetFlag(RequiredFlag) >= RequiredFlagMinValue
     *
     * @param Node  The node whose choices should be filtered.
     */
    void RebuildFilteredChoices(const FVDialogueNode& Node);

    /**
     * Clear all active dialogue state and broadcast OnDialogueEnded.
     * Called by ForceEndDialogue() and internally when a terminal node is reached.
     * Safe to call even if no dialogue is active.
     */
    void EndDialogueInternal();
};
