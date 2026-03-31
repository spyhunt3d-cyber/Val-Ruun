#pragma once

#include "CoreMinimal.h"
#include "VDialogueChoice.h"
#include "VDialogueNode.generated.h"

/**
 * FVDialogueNode
 *
 * A single beat of dialogue in a conversation tree. Stored in UVDialogueData::Nodes.
 * VDialogueManager reads this struct to know what to display and what happens when
 * the node is shown.
 *
 * FLOW MODES
 * ──────────
 * A node operates in one of two modes:
 *
 *   CHOICE MODE: Choices is non-empty. The player must pick a response.
 *                NextNodeID is ignored in this mode.
 *
 *   LINEAR MODE: Choices is empty and NextNodeID is set. The dialogue advances
 *                automatically (or on player prompt) to the named node.
 *                Use this for NPC-only lines with no player input.
 *
 * If both Choices is empty AND NextNodeID is NAME_None, the dialogue ends
 * when this node finishes displaying.
 *
 * ON-DISPLAY SIDE EFFECTS
 * ────────────────────────
 * When VDialogueManager displays a node, it automatically processes:
 *   - DisplaySetsFlagName / DisplaySetsFlagValue: writes a decision flag.
 *   - DisplayApprovalChanges: adjusts companion approval.
 *   - DisplayStandingChanges: adjusts city standing.
 *
 * These fire regardless of player choice — they are reactions to the NPC speaking,
 * not to what the player says. For example, Keth's approval may drop simply because
 * the protagonist witnessed a specific scene, before the player gets to respond.
 *
 * EXPRESSION KEY
 * ───────────────
 * Expression is an FName that maps to a portrait texture key in UVSpeakerDisplayData.
 * Valid values: "neutral", "happy", "sad", "angry", "surprised", "determined", "afraid"
 * If the expression key is not found in the speaker's data, "neutral" is used as fallback.
 *
 * GDD reference: § 11.3 — Dialogue Node Structure
 */
USTRUCT(BlueprintType)
struct FVDialogueNode
{
    GENERATED_BODY()

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique ID for this node within its parent UVDialogueData.
     * Must be unique per dialogue asset. Used by NextNodeID and choice navigation.
     * Convention: "SceneID_Beat_Speaker" e.g. "Bram_Quest1_01_Bram"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node")
    FName NodeID = NAME_None;

    /**
     * Who speaks this line.
     * Must match a SpeakerID in a registered UVSpeakerDisplayData asset.
     * For the protagonist: use "Protagonist" — VDialogueManager handles shadow treatment.
     * For inner narration: use "Narrator".
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node")
    FName SpeakerID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // CONTENT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The line of dialogue to display in the text box.
     * Should not include the speaker's name — that comes from SpeakerDisplayData.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node")
    FText DialogueText;

    /**
     * The optional voice-over audio asset for this line.
     * May be null — the dialogue system works without audio.
     * VDialogueWidget can skip playback if the player presses the skip button.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node")
    TObjectPtr<USoundBase> VoiceAsset = nullptr;

    /**
     * Which emotion the speaker's portrait should display.
     * Must be a key present in UVSpeakerDisplayData::PortraitTextures.
     * Valid values: "neutral", "happy", "sad", "angry", "surprised", "determined", "afraid"
     * Falls back to "neutral" if the key is missing.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node")
    FName Expression = FName("neutral");


    // ─────────────────────────────────────────────────────────────────────
    // FLOW — Choice or Linear
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Player response options shown after this node is displayed.
     * If non-empty, the dialogue waits for the player to pick a choice.
     * VDialogueManager filters this list by RequiredFlag before showing choices.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node")
    TArray<FVDialogueChoice> Choices;

    /**
     * The next node to advance to in linear mode (when Choices is empty).
     * Ignored if Choices is non-empty.
     * If NAME_None and Choices is empty, this is a terminal node — dialogue ends here.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node")
    FName NextNodeID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // ON-DISPLAY SIDE EFFECTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Decision flag to set the moment this node begins displaying.
     * If NAME_None, no flag is written. Use constants from VDecisionFlag.h.
     * Example: setting "KaelBossFight_Path" = 0 when the scene begins,
     * then overwriting it via choice SetsFlag when the player responds.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node|Effects")
    FName DisplaySetsFlagName = NAME_None;

    /**
     * The value to write to DisplaySetsFlagName on display.
     * Only used if DisplaySetsFlagName is not NAME_None.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node|Effects")
    int32 DisplaySetsFlagValue = 0;

    /**
     * Companion approval deltas applied when this node displays.
     * Key = CompanionID (VCompanionIDs namespace). Value = signed delta.
     * These fire before the player sees any choices — they react to what the NPC said.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node|Effects")
    TMap<FName, int32> DisplayApprovalChanges;

    /**
     * City standing deltas applied when this node displays.
     * Key = CityID (VCityIDs namespace). Value = signed delta.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Node|Effects")
    TMap<FName, int32> DisplayStandingChanges;
};
