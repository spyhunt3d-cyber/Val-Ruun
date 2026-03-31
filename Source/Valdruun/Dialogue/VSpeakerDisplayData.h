#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "VTypes.h"
#include "VSpeakerDisplayData.generated.h"

/**
 * EVPortraitStyle
 *
 * The visual frame style applied to a speaker's portrait.
 * Each race has a distinct frame design in the UI — the Dwarf frame uses stone
 * inlays, the LuminaeFae frame uses leaf scrollwork, etc.
 * VDialogueWidget uses this to swap the frame widget component at display time.
 *
 * RaceElement in UVSpeakerDisplayData tints the frame with that element's color.
 * The tint is additive, so the frame geometry remains readable at all tint levels.
 *
 * GDD reference: § 11.4 — Dialogue Portrait System
 */
UENUM(BlueprintType)
enum class EVPortraitStyle : uint8
{
    Human       UMETA(DisplayName = "Human"),       // Selmyra — plain iron frame
    Fae         UMETA(DisplayName = "Fae"),         // LuminaeFae — leaf scrollwork
    Dwarf       UMETA(DisplayName = "Dwarf"),        // Durmghal — stone inlay
    Maren       UMETA(DisplayName = "Maren"),        // Maren Tidal — wave border
    Embral      UMETA(DisplayName = "Embral"),       // Embral — flame lick border
    Rimvael     UMETA(DisplayName = "Rimvael"),      // Rimvael — frost crystal frame
    Aethori     UMETA(DisplayName = "Aethori"),      // Aethori — cloud wisp frame
    Umbrel      UMETA(DisplayName = "Umbrel"),        // Umbrel — void inlay frame
    Ferali      UMETA(DisplayName = "Ferali"),       // Ferakhul — claw scratch frame
    Seraphveil  UMETA(DisplayName = "Seraphveil")   // Vael-Shar — silver geometric frame
};


/**
 * UVSpeakerDisplayData
 *
 * A DataAsset that defines how a named speaker appears in the dialogue UI.
 * One asset per unique speaker (NPCs, companions, narrator, protagonist).
 *
 * All speaker data assets must be registered with VDialogueManager via
 * RegisterSpeakerData() before the dialogue system uses them.
 * VDialogueManager provides a bulk-register array for all speakers.
 *
 * PORTRAIT EXPRESSIONS
 * ─────────────────────
 * PortraitTextures maps expression name → texture.
 * Valid expression keys (must match FVDialogueNode::Expression):
 *   "neutral", "happy", "sad", "angry", "surprised", "determined", "afraid"
 *
 * VDialogueWidget crossfades between expressions over PortraitCrossfadeSeconds.
 * If an expression key is missing, "neutral" is used as fallback.
 *
 * SHADOW PROTAGONIST
 * ───────────────────
 * If bIsProtagonist is true AND VProtagonist::bIsShadow is true:
 *   - VDialogueWidget shows the shadow silhouette portrait instead.
 *   - All choice text is replaced with "[Action]".
 *   - The speaker name shows as an empty string (protagonist has no name yet).
 *
 * GDD reference: § 2.2 — Shadow Protagonist; § 11.4 — Portrait System
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVSpeakerDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Matches the SpeakerID used in FVDialogueNode::SpeakerID.
     * Must be unique across all registered speaker data assets.
     * Examples: "Bram", "Keth", "Protagonist", "Narrator"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speaker")
    FName SpeakerID = NAME_None;

    /**
     * The name shown in the speaker label above the dialogue text box.
     * For the protagonist pre-creation: set to empty — widget handles this case.
     * For narrator lines: set to "Narrator" or leave empty for atmospheric lines.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speaker")
    FText DisplayName;

    /**
     * True if this speaker is the player protagonist.
     * When true and VProtagonist::bIsShadow is true:
     *   - Shadow silhouette portrait is shown instead of PortraitTextures.
     *   - DisplayName is suppressed (no speaker label shown).
     *   - All choice text in VDialogueWidget shows "[Action]".
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speaker")
    bool bIsProtagonist = false;


    // ─────────────────────────────────────────────────────────────────────
    // PORTRAITS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Portrait texture per expression name.
     * Keys must match FVDialogueNode::Expression values exactly.
     * At minimum, provide "neutral" — it is the fallback when a key is missing.
     *
     * Recommended keys: "neutral", "happy", "sad", "angry",
     *                   "surprised", "determined", "afraid"
     *
     * Textures should be 256×256 or 512×512 pixels.
     * VDialogueWidget crossfades between these over PortraitCrossfadeSeconds.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speaker|Portraits")
    TMap<FName, TObjectPtr<UTexture2D>> PortraitTextures;

    /**
     * The UI frame style wrapping the portrait.
     * Determines which UMG frame widget variant is activated in VDialogueWidget.
     * Matched to the speaker's race/species.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speaker|Portraits")
    EVPortraitStyle PortraitFrameStyle = EVPortraitStyle::Human;

    /**
     * The element color used to tint the portrait frame.
     * Matched to the speaker's kingdom element.
     * Applied as an additive tint to the frame geometry only — never the portrait itself.
     * Use EVElementType::None for unaffiliated speakers (merchants, Narrator, etc.).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speaker|Portraits")
    EVElementType RaceElement = EVElementType::None;


    // ─────────────────────────────────────────────────────────────────────
    // AUDIO
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Identifies which voice actor pool handles this speaker's lines.
     * Passed to the audio system so it can route to the correct voice bus.
     * Examples: "VA_Bram", "VA_Keth", "VA_Narrator"
     * This is not a direct asset reference — actual clips live on FVDialogueNode::VoiceAsset.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speaker|Audio")
    FName VoiceID = NAME_None;


    // ─────────────────────────────────────────────────────────────────────
    // LOOKUP HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the portrait texture for the given expression.
     * Falls back to the "neutral" texture if the expression key is missing.
     * Returns nullptr if neither the requested nor "neutral" key exists — caller must handle.
     *
     * @param Expression  The expression key (e.g. "happy", "sad").
     * @return            The texture to display, or nullptr if no valid texture found.
     */
    UFUNCTION(BlueprintPure, Category = "Speaker")
    UTexture2D* GetPortraitTexture(FName Expression) const;
};
