#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"   // EVThreatLevel, EVPartyMatchState, EVBriefingQuality, EVElementType, EVClassType
#include "VTacticalAdvisorSystem.generated.h"

// Forward declarations — full headers in .cpp only to keep compile times short.
class UVZoneThreatData;
class UVCompanionManager;
class UVApprovalSystem;
class UVBestiaryManager;
class UVDifficultySubsystem;
class UVQuestManager;
class AVEnemyCharacter;


/**
 * FVCompanionRecommendation
 *
 * One companion's tactical suitability score for a given zone.
 * Returned as an array of up to TacticalAdvisoryTopN (3) entries,
 * sorted descending by Score.
 *
 * bIsRecruited = false means the companion can still appear in the list as a
 * "consider recruiting" hint. Blueprint shows a silhouette for these entries.
 *
 * Phase 72 — Companion Tactical Advisory
 */
USTRUCT(BlueprintType)
struct FVCompanionRecommendation
{
    GENERATED_BODY()

    /** Companion ID — matches VCompanionIDs namespace (e.g. "Keth", "Cassin"). */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FName CompanionID;

    /**
     * Computed suitability score. Higher = better match for this zone.
     * Scoring formula:
     *   +3: class element in RecommendedElements
     *   +2: equipped weapon element matches RecommendedElements (Phase 111)
     *   +1: racial element (from CompanionRaceElementMap) matches RecommendedElements (Phase 111)
     *   -1: class element in AvoidElements
     *   -2: currently benched
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    int32 Score = 0;

    /**
     * Short human-readable reason for this recommendation.
     * e.g. "Ice skills are strong here." or "Less effective against these enemies."
     * Set by ScoreCompanion() and displayed by VCompanionRecommendationWidget.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FText ReasonText;

    /** True if this companion has been recruited to the roster. */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    bool bIsRecruited = false;

    /** True if this companion is currently in the active party (not benched). */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    bool bIsCurrentlyActive = false;
};


/**
 * FVCombatAdvisory
 *
 * In-combat tactical advisory for a specific enemy target.
 * Always check bIsValid before using any other fields — the advisory is invalid
 * if the player has not yet earned the intel level to see this enemy's weakness.
 *
 * Intel unlock conditions (any one suffices):
 *   • WovenPath difficulty — always unlocked
 *   • Bestiary entry exists (VBestiaryManager::IsEntryUnlocked)
 *   • Hunter's Mark active (DecisionFlag "HuntersMark_Active")
 *   • Resonance Scan used this combat (DecisionFlag "ResonanceScan_UsedThisCombat")
 *
 * Phase 72 — Companion Tactical Advisory
 */
USTRUCT(BlueprintType)
struct FVCombatAdvisory
{
    GENERATED_BODY()

    /**
     * True if this advisory contains usable intel.
     * Widget must check this before displaying any content.
     * False = player has not earned the intel level for this enemy.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    bool bIsValid = false;

    /** The element this enemy is weak to. EVElementType::None if not known. */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    EVElementType WeaknessElement = EVElementType::None;

    /**
     * ID of the skill that exploits the weakness most efficiently.
     * NAME_None if no specific skill recommendation is available.
     * Blueprint reads VSkillData for this ID to get the display name.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FName RecommendedSkillID;

    /**
     * ID of the party member whose skills are best suited against this enemy.
     * NAME_None if no recommendation is available.
     * Blueprint reads VCompanionData for display name and portrait.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FName RecommendedCharacterID;

    /** Short advisory text shown in VCombatAdvisoryWidget. e.g. "Weak to Ice." */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FText ReasonText;
};


/**
 * FVDungeonBriefing
 *
 * The briefing data shown at the Guild Post before accepting a dungeon quest.
 * Quality is gated by Cassin's approval tier (see EVBriefingQuality).
 *
 * Blueprint: before calling AcceptCommission(QuestID), check bHasThreatData.
 * If true, show this briefing in a confirmation dialog and wait for player confirm.
 * C++ does NOT change the AcceptCommission() flow — briefing is informational only.
 *
 * Phase 72 — Companion Tactical Advisory
 */
USTRUCT(BlueprintType)
struct FVDungeonBriefing
{
    GENERATED_BODY()

    /** The zone this briefing describes. */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    FName ZoneID;

    /** What quality intel Cassin provides. Determines which text fields are populated. */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    EVBriefingQuality Quality = EVBriefingQuality::Basic;

    /**
     * Basic-tier text: dominant enemy element only.
     * e.g. "Expect Fire enemies in Cinderhollow."
     * Always populated when ThreatData exists (even at Guarded approval).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    FText ElementSummary;

    /**
     * Full-tier text: complete weakness breakdown.
     * e.g. "Bring Water and Ice skills. Fire is countered here."
     * Only populated when Quality >= Full (Cassin approval 31+).
     * Empty string when Quality == Basic.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    FText WeaknessBreakdown;

    /**
     * Bond-tier text: special Bond line from Cassin.
     * e.g. "Cassin has marked all enemy positions in this zone."
     * Only populated when Quality == Bond.
     * Empty string when Quality < Bond.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    FText BondIntelLine;

    /**
     * True if zone-specific threat data was found for this quest's zone.
     * False = zone is a city or has no DA_Threat asset — no briefing to show.
     * Blueprint gates the briefing dialog on this flag.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    bool bHasThreatData = false;
};


/**
 * FVZoneTooltipData
 *
 * Compact data payload for VZoneTooltipWidget (hover popup on world map).
 * Built by VTacticalAdvisorSystem::BuildTooltipData().
 * Blueprint positions the widget near the cursor and animates it.
 *
 * Phase 72 — Zone Intelligence
 */
USTRUCT(BlueprintType)
struct FVZoneTooltipData
{
    GENERATED_BODY()

    /** Zone display name for the tooltip header. */
    UPROPERTY(BlueprintReadOnly, Category = "Tooltip")
    FText ZoneName;

    /** Kingdom name. Empty if no kingdom is assigned to this zone. */
    UPROPERTY(BlueprintReadOnly, Category = "Tooltip")
    FText KingdomName;

    /**
     * Dominant elements for the element icon row (max 3 shown by Blueprint).
     * Sourced from ThreatData->DominantEnemyElements.
     * Empty array if no ThreatData or unrevealed zone.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Tooltip")
    TArray<EVElementType> DominantElements;

    /**
     * Threat level for the colored dot indicator.
     * EVThreatLevel::Low returned as default when no ThreatData exists.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Tooltip")
    EVThreatLevel ThreatLevel = EVThreatLevel::Low;

    /**
     * True if this zone has been revealed on the map.
     * False = do not show the tooltip at all (unrevealed zones are blank).
     * Blueprint checks this before creating the tooltip widget instance.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Tooltip")
    bool bIsRevealed = false;
};


/**
 * UVTacticalAdvisorSystem
 *
 * A UGameInstanceSubsystem that provides zone threat intelligence,
 * companion recommendations, and combat advisories to any UI or game
 * system that requests them.
 *
 * DATA SOURCE
 * ───────────
 * All zone data is stored in UVZoneThreatData DataAssets, which are registered
 * in the ZoneThreatDataRegistry TMap (populated in BP_VTacticalAdvisorSystem
 * class defaults — same pattern as UVCompanionManager::CompanionDisplayDataAssets).
 *
 * This subsystem does NOT own the data — it aggregates from the registry
 * and companion/approval/bestiary subsystems.
 *
 * PROGRESSIVE INTEL UNLOCK
 * ─────────────────────────
 * Intel is gated by what the player has discovered:
 *   Unrevealed zone:            No data shown (bIsRevealed = false)
 *   Partially revealed:         Zone name + kingdom only
 *   Fully revealed:             Biome description unlocked
 *   First enemy encountered:    Basic element profile
 *   Bestiary entries:           Full threat profile (enemy icons + weaknesses)
 *   Cassin Bond+Seraphveil:     All Seraphveil zones show full data
 *   Voidtracker Null Scent Lv3: All zones show full data
 *     (checked via DecisionFlag "VoidtrackerNullScent_Lv3" in VQuestManager)
 *
 * SCORING FORMULA (GetRecommendedCompanions)
 * ───────────────────────────────────────────
 *   +3: companion's class primary element is in ThreatData->RecommendedElements
 *   +2: companion's equipped weapon element matches RecommendedElements (Phase 111)
 *   +1: companion's racial element (CompanionRaceElementMap) matches RecommendedElements (Phase 111)
 *   -1: companion's class element is in ThreatData->AvoidElements
 *   -2: companion is currently benched (not in active party)
 *
 * NULL ELEMENT RULE
 * ──────────────────
 * Any party containing a companion whose class element is Null immediately
 * returns EVPartyMatchState::WellSuited — Null bypasses all elemental
 * resistances (GDD § 8 — Seraphveil).
 *
 * GDD reference: § 12 — Companion tactical decisions; § 8 — Element system
 * Phase 72 — Companion Tactical Advisory & Zone Intelligence
 */
UCLASS()
class VGAME_API UVTacticalAdvisorSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Caches subsystem pointers and builds the ClassElementMap.
     * ZoneThreatDataRegistry is populated by the Blueprint subclass defaults.
     * No args — VSaveManager restores state after Initialize().
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // ZONE THREAT DATA REGISTRY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the threat profile for a zone, or nullptr if none is registered.
     * Safe to call with NAME_None — returns nullptr and logs VeryVerbose.
     *
     * @param ZoneID  The zone ID to look up (matches UVZoneData::ZoneID).
     */
    UFUNCTION(BlueprintPure, Category = "Advisory|Zones")
    UVZoneThreatData* GetZoneThreatData(FName ZoneID) const;

    /**
     * Builds the compact tooltip data for the hover popup on the world map.
     * Respects the progressive intel unlock rules — unrevealed zones return
     * bIsRevealed = false in OutData.
     *
     * @param ZoneID   The zone being hovered.
     * @param OutData  Populated with tooltip content; check bIsRevealed first.
     */
    UFUNCTION(BlueprintCallable, Category = "Advisory|Zones")
    void BuildTooltipData(FName ZoneID, FVZoneTooltipData& OutData) const;

    /**
     * Returns the element overlay color for a zone (used in element overlay mode on the map).
     * Returns the color of the FIRST entry in DominantEnemyElements.
     * Returns FLinearColor::White if no threat data or no dominant elements.
     *
     * Color values (match VNullShieldVisualComponent element colors, Phase 64):
     *   Ice=#A8D4F0, Fire=#E87030, Water=#3090A8, Earth=#906030, Air=#D8E8F0,
     *   Light=#F0D848, Shadow=#4A2870, Null=#E4E0E0 (silver pulse), None=White
     *
     * @param ZoneID  The zone ID to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Advisory|Zones")
    FLinearColor GetZoneElementColor(FName ZoneID) const;


    // ─────────────────────────────────────────────────────────────────────
    // COMPANION RECOMMENDATIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the top TacticalAdvisoryTopN (3) companions scored for the given zone.
     * Returns an empty array if ZoneID has no threat data — no recommendation shown.
     * All 8 companions are scored and sorted; the top 3 are returned.
     *
     * @param ZoneID  The target zone.
     */
    UFUNCTION(BlueprintCallable, Category = "Advisory|Companions")
    TArray<FVCompanionRecommendation> GetRecommendedCompanions(FName ZoneID) const;

    /**
     * Returns how well-suited the given party is for the zone.
     * A party containing a Null-element companion always returns WellSuited (GDD § 8).
     * Returns WellSuited if no threat data exists for the zone.
     *
     * @param ZoneID       The zone to evaluate.
     * @param ActiveParty  The active companion IDs (from VCompanionManager::GetActiveParty()).
     */
    UFUNCTION(BlueprintCallable, Category = "Advisory|Companions")
    EVPartyMatchState GetPartyMatchState(FName ZoneID,
                                          const TArray<FName>& ActiveParty) const;

    /**
     * Returns a one-line human-readable string describing the party match state.
     * e.g. "Party well-suited — Ice skills counter Rimvael enemies."
     *      "Consider bringing Sylara or Cassin for this zone."
     *
     * @param ZoneID       The zone to evaluate.
     * @param ActiveParty  The active companion IDs.
     */
    UFUNCTION(BlueprintCallable, Category = "Advisory|Companions")
    FText GetPartyMatchText(FName ZoneID, const TArray<FName>& ActiveParty) const;


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT ADVISORY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns a combat advisory for a specific enemy target.
     * FVCombatAdvisory::bIsValid will be false if the player has not earned
     * the intel level to see this enemy's weakness.
     *
     * AVHUD::ShowCombatAdvisory() checks the Nullborn difficulty gate before
     * calling this — this method itself has no difficulty awareness.
     *
     * @param Target  The enemy actor being targeted.
     */
    UFUNCTION(BlueprintCallable, Category = "Advisory|Combat")
    FVCombatAdvisory GetCombatAdvisory(AVEnemyCharacter* Target) const;


    // ─────────────────────────────────────────────────────────────────────
    // DUNGEON BRIEFING (Guild Post integration)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the dungeon briefing for a quest's target zone.
     * Quality is determined by Cassin's current approval tier:
     *   Guarded (0–30):   Basic — element type only
     *   Open (31+):       Full — complete weakness breakdown
     *   Bond:             Bond — Cassin marks all positions in Seraphveil zones
     *
     * @param QuestZoneID  The ZoneID of the dungeon this quest targets.
     */
    UFUNCTION(BlueprintCallable, Category = "Advisory|Briefing")
    FVDungeonBriefing GetDungeonBriefing(FName QuestZoneID) const;


    // ─────────────────────────────────────────────────────────────────────
    // SETUP — populated by Blueprint subclass
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Maps ZoneID → UVZoneThreatData asset for all zones with threat profiles.
     * Populated in BP_VTacticalAdvisorSystem class defaults (same pattern as
     * UVCompanionManager::CompanionDisplayDataAssets).
     * Missing entries log VeryVerbose and return nullptr — not a crash.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
    TMap<FName, TObjectPtr<UVZoneThreatData>> ZoneThreatDataRegistry;


    // ─────────────────────────────────────────────────────────────────────
    // CLASS → ELEMENT MAP (populated in Initialize())
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Maps EVClassType → primary element for that class.
     * Used by the scoring formula to check class elemental affinity.
     * Populated once in Initialize() from GDD § 11 class identities.
     * NEVER edit this at runtime — it is a read-only lookup table.
     *
     * Note: this is a public UPROPERTY so Blueprint can query it, but it is
     * populated by C++ only; Blueprint subclass defaults do not touch it.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory|Internal")
    TMap<EVClassType, EVElementType> ClassElementMap;

    /**
     * Maps companion FName ID → racial element for the +1 racial passive scoring.
     * Based on each companion's origin kingdom from GDD § 12 companion roster:
     *   Keth=Earth, Seriva=Water, Voss=Ice, Sylara=Light,
     *   Cassin=Shadow, Talvara=Fire, Essa=Air, Davan=None
     * Populated once in Initialize(). Read-only after that.
     *
     * Phase 111 — unblocked by Phase 110 adding VHalfRaceComponent infrastructure.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory|Internal")
    TMap<FName, EVElementType> CompanionRaceElementMap;


private:

    /**
     * Scores a single companion for the given zone's threat profile.
     * Applies the +3/+2/+1/-1/-2 scoring formula.
     * Returns a populated FVCompanionRecommendation with Score and ReasonText.
     *
     * @param CompanionID  The companion to score (must be in VCompanionIDs namespace).
     * @param ThreatData   The zone's threat profile (must not be null — caller guards this).
     */
    FVCompanionRecommendation ScoreCompanion(FName CompanionID,
                                              const UVZoneThreatData* ThreatData) const;

    /**
     * Returns true if the player has full intel reveal for this zone.
     * Checks: zone map-revealed, Voidtracker Null Scent Lv3 flag, Cassin Bond+Seraphveil.
     *
     * @param ZoneID     Zone to check.
     * @param ThreatData Optional threat data (used for bIsSeraphveilZone check).
     */
    bool HasFullZoneIntel(FName ZoneID, const UVZoneThreatData* ThreatData) const;

    /**
     * Returns the FLinearColor for a given element type.
     * Matches the element color palette defined in VNullShieldVisualComponent (Phase 64).
     * Static helper — no UObject context needed.
     *
     * @param Element  The element to convert to a color.
     */
    static FLinearColor GetElementColor(EVElementType Element);

    /** Cached subsystem pointers — set in Initialize(), nullptr-safe guarded in all public methods. */
    UPROPERTY()
    TObjectPtr<UVCompanionManager> CachedCompanionManager;

    UPROPERTY()
    TObjectPtr<UVApprovalSystem> CachedApprovalSystem;

    UPROPERTY()
    TObjectPtr<UVBestiaryManager> CachedBestiaryManager;

    UPROPERTY()
    TObjectPtr<UVDifficultySubsystem> CachedDifficultySubsystem;

    UPROPERTY()
    TObjectPtr<UVQuestManager> CachedQuestManager;
};
