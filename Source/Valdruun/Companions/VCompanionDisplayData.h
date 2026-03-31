#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "VTypes.h"
#include "VCompanionDisplayData.generated.h"


/**
 * UVCompanionDisplayData
 *
 * A DataAsset that holds all visual and narrative display data for one companion.
 * Consumed exclusively by UI systems — VCompanionCardWidget and VPartySwapWidget
 * (Phase 19) — and any future portrait / biography screens.
 *
 * Create one DataAsset per companion in the Content Browser:
 *   DA_CompanionDisplay_Keth
 *   DA_CompanionDisplay_Seriva
 *   DA_CompanionDisplay_Voss
 *   DA_CompanionDisplay_Sylara
 *   DA_CompanionDisplay_Cassin
 *   DA_CompanionDisplay_Talvara
 *   DA_CompanionDisplay_Essa
 *   DA_CompanionDisplay_Davan
 *
 * CompanionID MUST match the corresponding FName in VCompanionIDs namespace
 * (VTypes.h). VCompanionManager uses this key to look up display data at runtime.
 *
 * IMPORTANT — Bond portrait rule:
 *   The "bond" portrait key in PortraitTextures is only shown when the companion's
 *   approval is >= ApprovalThresholdBond (86). VCompanionCardWidget checks this
 *   before selecting the portrait key and falls back to "neutral" if the asset is
 *   null or the threshold is not met.
 *
 * IMPORTANT — BioFull gating:
 *   BioFull (full backstory) is only shown when the companion is at Trusted tier
 *   (approval >= ApprovalThresholdTrusted = 61). Lower tiers show BioShort only.
 *   VCompanionCardWidget performs this check — this DataAsset stores both texts.
 *
 * GDD reference:   § 12 — Companion Roster
 * Phase:           19 (Party Swap Screen) — Patch D (Companion Display Data)
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVCompanionDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique companion identifier. Must exactly match the FName used in
     * VCompanionIDs namespace (e.g., "Keth", "Seriva", "Voss").
     * VCompanionManager's DisplayDataAssets TMap uses this as the key.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName CompanionID;

    /**
     * Short display name shown on cards and HUD (e.g., "Keth", "Seriva").
     * Used in most UI contexts. Matches UVCompanionData::DisplayName.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /**
     * Full canonical name including title or family name
     * (e.g., "Seriva Thal", "Brother Voss", "Talvara Ash").
     * Shown in the expanded card view and party management screen header.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText FullName;

    /**
     * Character age, displayed as a short string (e.g., "24", "Late 30s", "Unknown").
     * Shown in the expanded biography panel at Open tier and above.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText Age;

    /**
     * This companion's race. Shown as a label on their card.
     * Matches their sprite art and any racial dialogue cues.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVRaceType Race = EVRaceType::Rimvael;

    /**
     * This companion's fixed class. Companions cannot change classes (GDD § 12).
     * Shown on the card alongside the class icon.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVClassType Class = EVClassType::Ruinedge;

    /**
     * The name of the region or kingdom this companion calls home.
     * Shown in the biography panel and on the card background flavor text.
     * E.g., "Firstaria", "Maren Court", "Scorchwall".
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText HomelandName;


    // ─────────────────────────────────────────────────────────────────────
    // PORTRAIT TEXTURES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Expression-keyed portrait textures for this companion.
     *
     * Required keys (same set used by VDialogueWidget — see Phase 13):
     *   "neutral"      — default / idle expression
     *   "happy"        — positive emotional state
     *   "sad"          — sorrow or disappointment
     *   "determined"   — focused / resolved
     *   "angry"        — frustration or outrage
     *   "surprised"    — shock or disbelief
     *   "guarded"      — closed off, suspicious (used at Guarded approval tier)
     *   "bond"         — warm / fully trusting (ONLY shown at Bond tier, 86+)
     *
     * VCompanionCardWidget calls GetPortraitTexture() which handles the "bond"
     * tier guard and fallback to "neutral" automatically. Null entries in this
     * map will always fall back to "neutral"; leave no key null.
     *
     * These are the same textures used by UVSpeakerDisplayData (Phase 13) —
     * if you have a VDialogueSpeakerData asset for this companion, the textures
     * should match. Consider sharing the texture assets (don't duplicate files).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
    TMap<FName, TObjectPtr<UTexture2D>> PortraitTextures;

    /**
     * Returns the portrait texture for the given expression key.
     *
     * Rules:
     *   1. If Key == "bond" but the companion's approval is below ApprovalThresholdBond,
     *      return "neutral" instead. The caller is responsible for passing the
     *      companion's current approval tier so this function can guard correctly.
     *   2. If the requested key is absent from the map, fall back to "neutral".
     *   3. If "neutral" is also absent or null, return nullptr and log a warning.
     *
     * @param ExpressionKey    The portrait expression to retrieve.
     * @param CurrentTier      The companion's current approval tier (for "bond" guard).
     * @return                 The portrait texture, or nullptr if none found.
     */
    UFUNCTION(BlueprintPure, Category = "Portraits")
    UTexture2D* GetPortraitTexture(FName ExpressionKey, EVApprovalTier CurrentTier) const;


    // ─────────────────────────────────────────────────────────────────────
    // FULL BODY & CARD VISUALS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Full-body character illustration used on the party swap card.
     * Sized for the card dimensions (see art direction doc § 4 for exact px).
     * Shows the companion in their default combat stance.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Card Visuals")
    TObjectPtr<UTexture2D> FullBodyTexture;

    /**
     * Kingdom-themed card background texture.
     * Each companion uses a background that reflects their homeland's visual
     * identity (Firstaria = warm gold, Maren Court = deep teal, etc.).
     * The card widget tiles or stretches this behind all other card elements.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Card Visuals")
    TObjectPtr<UTexture2D> CardBackgroundTexture;

    /**
     * Approval tier icon textures for the card indicator.
     * The player sees only the icon — no tier name, no approval number.
     * (GDD § 12: "approval system: invisible, behavioral indicators.")
     *
     * Map keys correspond to EVApprovalTier cast to int32:
     *   0 = Guarded   (EVApprovalTier::Guarded)
     *   1 = Open      (EVApprovalTier::Open)
     *   2 = Trusted   (EVApprovalTier::Trusted)
     *   3 = Bond      (EVApprovalTier::Bond)
     *
     * VCompanionCardWidget casts EVApprovalTier to int32 for the lookup.
     * All 4 entries should be filled; the widget logs an error if any is null.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Card Visuals")
    TMap<int32, TObjectPtr<UTexture2D>> ApprovalTierIcons;

    /**
     * Returns the approval tier icon for the given tier.
     * Logs a warning and returns nullptr if the icon is not assigned.
     *
     * @param Tier  The approval tier to get the icon for.
     * @return      The icon texture, or nullptr if unassigned.
     */
    UFUNCTION(BlueprintPure, Category = "Card Visuals")
    UTexture2D* GetApprovalTierIcon(EVApprovalTier Tier) const;


    // ─────────────────────────────────────────────────────────────────────
    // PERSONAL QUEST
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The display name of this companion's personal quest.
     * Shown on the card as "Personal Quest: [Name]" when the quest is unlocked.
     * When locked (below Trusted tier), this field is never displayed.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Personal Quest")
    FText PersonalQuestName;

    /**
     * A vague teaser description for the personal quest — no spoilers.
     * Shown when the quest is Available (Trusted tier reached, quest not started).
     * Example: "Something weighs on Keth's mind since Firstaria. She hasn't spoken of it."
     * Should be 1–2 sentences. Never reveals the quest's actual content.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Personal Quest",
              meta = (MultiLine = true))
    FText PersonalQuestTeaser;


    // ─────────────────────────────────────────────────────────────────────
    // SPINE ANIMATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The Spine 2D skeleton asset for this companion.
     * Used by the party swap card to play idle animations.
     * Stored as UObject* because the Spine plugin type is not a native UE5 class.
     * Blueprint subclasses can downcast to USpineSkeletonDataAsset if needed.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spine Animation")
    TObjectPtr<UObject> SpineSkeletonAsset;

    /**
     * The name of the default skin to apply to the Spine skeleton.
     * E.g., "default", "armor_tier1". Set in the Spine editor alongside the asset.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spine Animation")
    FString SpineDefaultSkin;


    // ─────────────────────────────────────────────────────────────────────
    // BIOGRAPHY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Two-sentence biography shown on the card tooltip or hover panel.
     * Visible at all approval tiers (even Guarded). Does not reveal secrets.
     * Example: "A former mercenary from Firstaria. She speaks plainly and trusts slowly."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Biography",
              meta = (MultiLine = true))
    FText BioShort;

    /**
     * Full backstory text — shown only when approval is >= ApprovalThresholdTrusted (61).
     * Reveals the companion's history, motivations, and secrets.
     * VCompanionCardWidget checks the approval tier before displaying this text.
     * Keep BioFull separate from BioShort — both are shown simultaneously
     * in the expanded view at Trusted tier (short first, then full below it).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Biography",
              meta = (MultiLine = true))
    FText BioFull;


    // ─────────────────────────────────────────────────────────────────────
    // PERSONALITY TRAITS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Short personality trait labels displayed as pill-shaped tags on the card.
     * Examples: "Pragmatic", "Wary of Magic", "Protective", "Dry Wit".
     * Keep each tag to 1–3 words. Shown at all approval tiers.
     * Maximum 4 tags recommended; the widget truncates any beyond that.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Personality")
    TArray<FText> TraitTags;


    // ─────────────────────────────────────────────────────────────────────
    // RECRUITMENT CONTEXT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The zone FName where this companion can be recruited.
     * Shown on unrecruited companion cards as a location hint.
     * E.g., "Firstaria", "Tidegate_Docks", "Irongate_District".
     * Must match a zone ID recognized by VDungeonZone or VLeyLineSubsystem.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recruitment")
    FName RecruitmentZone;

    /**
     * The story chapter when this companion becomes recruitable (0 = Tutorial).
     * Shown on unrecruited cards as "Available in Chapter N."
     * Matches UVCompanionData::RecruitChapter — keep these in sync.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recruitment",
              meta = (ClampMin = "0", ClampMax = "8"))
    int32 RecruitmentChapter = 0;
};
