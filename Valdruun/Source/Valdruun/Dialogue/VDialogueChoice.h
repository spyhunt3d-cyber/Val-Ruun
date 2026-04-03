#pragma once

#include "CoreMinimal.h"
#include "VDialogueChoice.generated.h"

/**
 * EVDialogueTone
 *
 * The emotional register of a player choice. This is the "how" the protagonist
 * says something, not the "what." It informs companion approval reactions —
 * for example, Keth approves of Compassionate responses, while Cassin prefers
 * Straightforward ones.
 *
 * Tone never locks or unlocks choices — that is handled by RequiredFlag.
 * Tone is data the dialogue author uses to assign approval deltas.
 *
 * GDD reference: § 11.3 — Dialogue Choice Tone System
 */
UENUM(BlueprintType)
enum class EVDialogueTone : uint8
{
    Straightforward UMETA(DisplayName = "Straightforward"), // Direct, no-nonsense
    Cautious        UMETA(DisplayName = "Cautious"),        // Hesitant, weighing options
    Provocative     UMETA(DisplayName = "Provocative"),     // Aggressive or challenging
    Compassionate   UMETA(DisplayName = "Compassionate")    // Empathetic, caring
};


/**
 * FVDialogueChoice
 *
 * A single player-selectable response option in a dialogue tree.
 * Stored in FVDialogueNode::Choices. When the player selects a choice,
 * VDialogueManager processes its side effects:
 *   1. Sets a decision flag if SetsFlagName is not NAME_None.
 *   2. Applies companion approval deltas from ApprovalChanges.
 *   3. Applies city standing deltas from StandingChanges.
 *   4. Advances to the node named NextNodeID.
 *
 * SHADOW PROTAGONIST NOTE
 * ─────────────────────────
 * Before character creation completes (VProtagonist::bIsShadow == true),
 * ChoiceText is never displayed directly. Instead, VDialogueWidget shows
 * "[Action]" in its place. The underlying logic still resolves normally.
 * See VDialogueWidget::GetDisplayChoiceText() for implementation.
 *
 * REQUIRED FLAG GATE
 * ──────────────────
 * If RequiredFlag is not NAME_None, this choice is hidden unless
 * VQuestManager::GetFlag(RequiredFlag) >= RequiredFlagMinValue.
 * Default RequiredFlagMinValue = 1 means "flag must have been set at all."
 *
 * GDD reference: § 11.3 — Player Choice Structure
 */
USTRUCT(BlueprintType)
struct FVDialogueChoice
{
    GENERATED_BODY()

    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The full text shown on the choice button.
     * Shadow protagonist: VDialogueWidget replaces this with "[Action]".
     * Use proper punctuation — this text appears verbatim in the UI.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice")
    FText ChoiceText;

    /**
     * The emotional register of this response.
     * Used by VDialogueManager to apply companion-specific approval deltas.
     * Does NOT restrict who can see or select this choice.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice")
    EVDialogueTone Tone = EVDialogueTone::Straightforward;


    // ─────────────────────────────────────────────────────────────────────
    // NAVIGATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The NodeID to advance to when this choice is selected.
     * Must match a valid FVDialogueNode::NodeID in the parent UVDialogueData.
     * If NAME_None, the dialogue ends immediately after processing side effects.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice")
    FName NextNodeID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // VISIBILITY GATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Flag name from VQuestManager::DecisionFlags that must be set to show this choice.
     * If NAME_None, the choice is always visible.
     * The flag is read via VQuestManager::GetFlag().
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice|Gate")
    FName RequiredFlag = NAME_None;

    /**
     * The minimum value RequiredFlag must have to show this choice.
     * Default 1 means "any nonzero value" — the flag must have been set at all.
     * Set to a specific value (e.g. 2) to require a specific story path outcome.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice|Gate")
    int32 RequiredFlagMinValue = 1;


    // ─────────────────────────────────────────────────────────────────────
    // SIDE EFFECTS — Decision Flag
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The decision flag name to write when this choice is selected.
     * If NAME_None, no flag is written. All flag names must match constants
     * in VDecisionFlags (Save/VDecisionFlag.h) — never use raw strings.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice|Effects")
    FName SetsFlagName = NAME_None;

    /**
     * The integer value to write to SetsFlagName.
     * Only used if SetsFlagName is not NAME_None.
     * Use value semantics defined in ARCHITECTURE.md § 6 for each flag.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice|Effects")
    int32 SetsFlagValue = 0;


    // ─────────────────────────────────────────────────────────────────────
    // SIDE EFFECTS — Companion Approval
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Companion approval deltas applied when this choice is selected.
     * Key = CompanionID (from VCompanionIDs namespace in VTypes.h).
     * Value = signed delta (positive = approval gained, negative = lost).
     *
     * Processed by VDialogueManager via UVApprovalSystem::ModifyApproval().
     * Can affect multiple companions at once (e.g. one gains +5, another -3).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice|Effects")
    TMap<FName, int32> ApprovalChanges;


    // ─────────────────────────────────────────────────────────────────────
    // SIDE EFFECTS — City Standing
    // ─────────────────────────────────────────────────────────────────────

    /**
     * City standing deltas applied when this choice is selected.
     * Key = CityID (from VCityIDs namespace in VTypes.h).
     * Value = signed delta (positive = improved standing, negative = damaged).
     *
     * Processed by VDialogueManager via UVCityStanding::ModifyStanding().
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Choice|Effects")
    TMap<FName, int32> StandingChanges;
};
