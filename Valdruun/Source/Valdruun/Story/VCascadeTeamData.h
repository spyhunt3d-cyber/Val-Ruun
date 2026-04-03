#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VCascadeTeamData.generated.h"


// =============================================================================
// CASCADE TEAM DATA ASSET
// =============================================================================

/**
 * UVCascadeTeamData
 *
 * Defines one of the nine Cascade assault teams — one per Null Anchor.
 * Each team is assigned an anchor to destroy in the Cascade finale.
 * The player's team (bIsPlayerTeam=true) targets The Hush (Anchor_1, Firstaria)
 * and always succeeds regardless of companion assignment.
 *
 * NINE TEAMS (GDD § 10 — The Cascade Finale)
 * ───────────────────────────────────────────
 * Team 1  (Player)       — Anchor_TheHush         — Null element
 * Team 2  (Brielle)      — Anchor_GlacierCore      — Ice element
 * Team 3  (Kael)         — Anchor_StormNavel        — Air element
 * Team 4  (Mirova)       — Anchor_TideMaw           — Water element
 * Team 5  (Vaskar)       — Anchor_CinderhollowDepth — Fire element
 * Team 6  (Dura)         — Anchor_IronwombNode      — Earth element
 * Team 7  (Selene)       — Anchor_GroveRoot         — Light element
 * Team 8  (Ryn)          — Anchor_VoidHeart         — Shadow element
 * Team 9  (Coalition)    — Anchor_FraternalCore     — Null element (finale)
 *
 * ASSET NAMING
 * ─────────────
 * DA_CascadeTeam_<TeamID>  (e.g. DA_CascadeTeam_1_Player, DA_CascadeTeam_9_Coalition)
 *
 * Phase 40 — Cascade Finale System
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVCascadeTeamData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * 1-based index uniquely identifying this team (1–9).
     * Team 1 is always the player's team. TeamIDs must be contiguous and
     * match the index in VCascadeManager::AllTeamDataAssets.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Identity",
              meta = (ClampMin = "1", ClampMax = "9"))
    int32 TeamID = 1;

    /**
     * Display name for this team in the Cascade planning widget.
     * Examples: "The Unveiled Network" (Team 2), "Coalition Forces" (Team 9).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Identity")
    FText TeamName;

    /**
     * Short description of who this team represents. Shown in the team card
     * on the Cascade planning screen when the player hovers over the team slot.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Identity")
    FText TeamDescription;

    /**
     * The AnchorID that this team will assault. Must match a registered
     * UVNullAnchorData::AnchorID exactly — validated at Initialize() with a warning.
     * This assignment is fixed by story; players cannot reroute teams to different anchors.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Identity")
    FName TargetAnchorID;

    /**
     * True for Team 1 (the protagonist's team) only.
     * Player teams always succeed — SuccessChance is not calculated for them.
     * bIsPlayerTeam changes the planning UI (player assigns companions, not NPCs).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Identity")
    bool bIsPlayerTeam = false;


    // ─────────────────────────────────────────────────────────────────────
    // SUCCESS CALCULATION INPUTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The element associated with the target anchor. Used by VCascadeManager
     * to calculate the element-match bonus (+CascadeAnchorElementMatchBonus = 0.20)
     * when the assigned companion's class element matches this anchor element.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Success")
    EVElementType RecommendedElement = EVElementType::None;

    /**
     * Base difficulty of this team's assault, normalized 0–1.
     * Higher = harder. Used as the floor for SuccessChance calculation:
     *   BaseChance = 1.0 - BaseDifficulty
     *   FinalChance = BaseChance + CompanionBonus + ElementMatchBonus
     *   FinalChance clamped to [CascadeMinSuccessChance, 1.0]
     *
     * Designed so Team 9 (Coalition finale) has the highest difficulty.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Success",
              meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float BaseDifficulty = 0.30f;

    /**
     * NPC allies pre-assigned to this team. These are story characters
     * (Unveiled Network agents, kingdom soldiers, etc.) who commit to the
     * assault regardless of player choices — they add their BaseDifficulty
     * offset but cannot be removed. May be empty for teams that rely entirely
     * on player-assigned companions.
     * Values are NPC IDs matching AVNPCCharacter::NPCID (FName).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Success")
    TArray<FName> PreassignedNPCAllyIDs;


    // ─────────────────────────────────────────────────────────────────────
    // VISUAL DISPLAY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Team portrait used in the Cascade widget's team card.
     * For the player's team (Team 1), this is typically the
     * protagonist's current sprite or a "party silhouette."
     * Recommended: 128×128.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Visual")
    TObjectPtr<UTexture2D> TeamPortrait;

    /**
     * Color used for this team's card border, map assignment line, and
     * element icon tint in the Cascade planning widget.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Visual")
    FLinearColor TeamColor = FLinearColor::White;

    /**
     * Map position [0,1] where this team's assignment marker is shown
     * on the world map view in the Cascade planning screen.
     * Should roughly correspond to the target anchor's MapPosition.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Team|Visual")
    FVector2D MapMarkerPosition;
};
