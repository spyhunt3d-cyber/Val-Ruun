#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"   // EVElementType, EVThreatLevel
#include "VZoneThreatData.generated.h"

/**
 * UVZoneThreatData
 *
 * A DataAsset defining the tactical threat profile for one zone.
 * Create one asset per zone that has relevant combat content:
 *   DA_Threat_Firstaria, DA_Threat_GlacierPass, DA_Threat_DurmghalVault, etc.
 *
 * Assign to UVZoneData::ThreatProfile in the editor.
 * Safe to leave null for cities and safe zones — VTacticalAdvisorSystem
 * returns safe defaults when no ThreatData is registered.
 *
 * All data values are set by Brenden in the UE5 editor — never hardcode.
 *
 * Phase 72 — Companion Tactical Advisory & Zone Intelligence
 */
UCLASS(BlueprintType)
class VGAME_API UVZoneThreatData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Matches the ZoneID on the parent UVZoneData asset. Used as the registry key.
     * Must be set manually in the editor for each zone threat asset.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName ZoneID = NAME_None;

    /** Overall danger rating for this zone. Shown as a colored dot in map UI. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVThreatLevel ThreatLevel = EVThreatLevel::Medium;

    /**
     * True if this zone is inside Seraphveil territory.
     * Cassin's Bond ability provides full intel for all Seraphveil zones.
     * Set on the relevant dungeon and overworld zones in Seraphveil's domain.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    bool bIsSeraphveilZone = false;

    /**
     * For boss arena zones: the dominant element of the Archon or boss.
     * EVElementType::None for non-boss zones.
     * Used by the biome panel to display the boss's elemental identity.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVElementType ArchonElement = EVElementType::None;


    // ─────────────────────────────────────────────────────────────────────
    // ELEMENTAL PROFILE — what enemies USE and what counters them
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Elements that enemies in this zone primarily attack with.
     * Shown in "Enemy Elements" row of the biome panel (what to RESIST).
     * Used for scoring: companions weak to these elements receive a penalty.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> DominantEnemyElements;

    /**
     * Elemental weaknesses shared by most enemies in this zone.
     * Shown in "Bring These" row (green). Max 3 shown in tooltip.
     * Guides party selection toward effective elements.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> DominantEnemyWeaknesses;

    /**
     * The elements most effective to BRING into this zone.
     * Used for companion scoring (+3 to class affinity score).
     * Often matches DominantEnemyWeaknesses but may differ for special zones
     * where a utility element (e.g. Water for healing synergy) is also valuable.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> RecommendedElements;

    /**
     * Elements that are LESS effective in this zone — enemies resist them.
     * Shown in "Less Effective" row (red tint) in the biome panel.
     * Used for companion scoring (-1 weakness penalty when class element is here).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> AvoidElements;


    // ─────────────────────────────────────────────────────────────────────
    // INTEL TEXT — shown in biome panel; quality gated by progression
    // ─────────────────────────────────────────────────────────────────────

    /**
     * 1–2 sentence zone briefing from the guild contact's perspective.
     * Shown in the biome panel ONLY after zone is fully revealed.
     * Written from an in-world voice — not a gameplay UI label.
     * e.g. "The Underice runs cold and deep. Bring a torch and a fast friend."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Intel",
              meta = (MultiLine = true))
    FText BriefingText;

    /**
     * A one-line special hazard note (optional).
     * e.g. "The Frozen Depths slow movement — equip Thermal Wraps."
     * Shown below the threat bar in the biome panel if non-empty.
     * Leave blank for zones without special environmental hazards.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Intel",
              meta = (MultiLine = true))
    FText SpecialHazard;

    /**
     * Enemy IDs known to appear in this zone. Used by Section 4 of the biome panel
     * (Bestiary Preview). Up to ZoneBiomeBestiaryPreviewCount (4) are shown;
     * unlock status is read from VBestiaryManager::IsEntryUnlocked().
     * Use VEnemyIDs namespace values — never raw strings.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Intel")
    TArray<FName> KnownEnemyIDs;
};
