#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Dialogue/VSpeakerDisplayData.h"    // EVPortraitStyle — matches racial frame styles
#include "VNPCDisplayData.generated.h"


// =============================================================================
// NAMED NPC DISPLAY DATA (Patch I)
// =============================================================================

/**
 * UVNPCDisplayData
 *
 * A DataAsset that holds all UI-visible data for a named NPC — portrait
 * textures, frame style, and voice ID. One asset per named NPC.
 *
 * This is the NPC equivalent of UVSpeakerDisplayData (used by companions and
 * the dialogue system). VDialogueManager uses UVSpeakerDisplayData directly
 * for registered speakers — named NPCs that appear frequently as speakers
 * should ALSO have a UVSpeakerDisplayData registered with VDialogueManager,
 * with their portrait textures matching the ones here.
 *
 * UVNPCDisplayData is the source of truth for portrait textures shown in
 * the VPartySwapWidget-style NPC info panels (future Phase 55 NPC roster UI).
 * UVSpeakerDisplayData is for dialogue boxes only.
 *
 * PORTRAIT EXPRESSION KEYS
 * ─────────────────────────
 * Same expression key convention as UVSpeakerDisplayData:
 *   "neutral", "happy", "sad", "determined", "angry", "suspicious", "guarded"
 * "neutral" is the mandatory fallback — must always be assigned.
 * GetPortraitTexture() falls back to "neutral" if the requested key is absent.
 *
 * GENERIC NPCs
 * ─────────────
 * Generic NPCs do NOT use UVNPCDisplayData. They use UVGenericPortraitLibrary
 * instead — a shared pool keyed by race. The Blueprint for AVNPCCharacter checks
 * bUseGenericPortrait; if true it ignores this asset and calls GenericLibrary.
 *
 * GDD reference: § 7 — Named NPC list per city
 * Asset naming: DA_NPCDisplay_<NPCName> (e.g. DA_NPCDisplay_Pelrath)
 * Patch I — NPC Portrait Data
 * Phase 26 — NPC System
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVNPCDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Must match UVNPCData::NPCID exactly.
     * Used as the key when VNPCManager looks up display data by NPC ID.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName NPCID;

    /** Name shown in UI panels and tooltip headers. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /**
     * True if this NPC uses the generic portrait library instead of
     * per-expression portrait textures. Set this on ambient/generic NPCs.
     * When true, PortraitTextures is ignored.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    bool bUseGenericPortrait = false;


    // ─────────────────────────────────────────────────────────────────────
    // PORTRAITS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Portrait textures keyed by expression name.
     * Mandatory key: "neutral" — must be assigned.
     * Optional keys: "happy", "sad", "suspicious", "angry", "guarded", "determined"
     *
     * GetPortraitTexture() falls back to "neutral" if the requested key is missing.
     * 512×512 px recommended; matches UVSpeakerDisplayData portrait dimensions.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
    TMap<FName, TObjectPtr<UTexture2D>> PortraitTextures;

    /**
     * The visual frame style applied around this NPC's portrait in dialogue boxes.
     * Matches the NPC's race for cultural consistency.
     * Use the same EVPortraitStyle as UVSpeakerDisplayData.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
    EVPortraitStyle PortraitFrameStyle = EVPortraitStyle::Human;

    /**
     * Optional voice ID for narrator or text-to-speech attribution.
     * Informational — matches the voice casting doc naming convention.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
    FName VoiceID;


    // ─────────────────────────────────────────────────────────────────────
    // HELPER
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the portrait texture for the given expression key.
     * Falls back to "neutral" if the key is not found.
     * Returns nullptr if even "neutral" is not assigned (logs a warning).
     *
     * @param ExpressionKey  Expression name (e.g. "happy", "suspicious").
     */
    UFUNCTION(BlueprintPure, Category = "Portraits")
    UTexture2D* GetPortraitTexture(FName ExpressionKey) const
    {
        // Try the requested expression first.
        if (const TObjectPtr<UTexture2D>* Found = PortraitTextures.Find(ExpressionKey))
        {
            if (*Found)
            {
                return Found->Get();
            }
        }

        // Fall back to neutral.
        if (const TObjectPtr<UTexture2D>* Neutral = PortraitTextures.Find(FName("neutral")))
        {
            return Neutral->Get();
        }

        UE_LOG(LogTemp, Warning,
            TEXT("UVNPCDisplayData::GetPortraitTexture — NPC '%s' has no 'neutral' portrait. "
                 "Assign a neutral portrait to DA_NPCDisplay_%s."),
            *NPCID.ToString(), *NPCID.ToString());

        return nullptr;
    }
};
