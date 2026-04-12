# Plan: Phase 72 — Companion Tactical Advisory & Zone Intelligence

## Summary
Adds a data-driven tactical advisory layer that surfaces zone threat profiles, companion recommendations, and combat intel to the player through six new widgets and one new subsystem. The system integrates into five existing gameplay moments (inn rest, guild post, dungeon entry, party swap, and combat HUD) without gating any gameplay — information only, never blocking.

## User Story
As a player exploring Valdruun, I want contextual zone and enemy intelligence so that I can make informed party decisions before committing to a dungeon or overworld zone.

## Problem → Solution
Currently the world map shows zone names with no tactical context. → After Phase 72, the map shows threat levels, dominant elements, party match state, and bestiary-backed enemy previews per zone, with companion recommendations surfaced at inn rests and dungeon entries.

## Metadata
- **Complexity**: Large
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` (lines 351–550)
- **PRD Phase**: Phase 72
- **Estimated Files**: 11 new + 10 modified = 21 files

---

## UX Design

### Before
- World map: zone name + fast travel only; no threat context
- Inn rest: companion swap → save offer
- Guild post: accept commission immediately
- Dungeon entry: zone transition only
- Party swap: no advisory context

### After
- World map: hover tooltip (0.4s delay), click biome panel (5 sections), element overlay mode (Tab/L3)
- Inn rest: companion swap → tactical recommendation widget → save offer
- Guild post: dungeon briefing (quality gated by Cassin approval) before confirm
- Dungeon entry: 2-second first-entry overlay (not shown on re-entry)
- Party swap: zone advice right panel with recommended/mismatched companion highlights
- Combat HUD: VCombatAdvisoryWidget (auto-dismiss 5s, pinnable; gated by difficulty + intel tier)

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Map zone hover | Nothing | `VZoneTooltipWidget` appears after 0.4s | Blueprint drives delay timer |
| Map zone click | Nothing | `VZoneBiomeInfoPanel` populates right panel | Stays until another zone selected |
| Map Tab/L3 | Nothing | Element color overlay toggle + legend | Blueprint draws color wash per zone |
| Inn rest flow | Swap → save | Swap → advisory → save | New `ShowTacticalAdvisory` step in EInnRestStep |
| Guild post accept | Immediate | Briefing first | Cassin approval gates intel quality |
| Dungeon first room | Zone transition | 2s overlay (first visit only) | Tracked via flag `"DungeonAdvisory_" + ZoneID` |
| Party swap screen | Portrait grid only | Zone advice right panel | Subtle green/amber companion tint |
| Combat HUD | No advisory | Bottom-left advisory widget | WovenPath: always; Unveiled: earned; Nullborn: never |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/VTypes.h` | tail ~50 lines | Append EVThreatLevel, EVPartyMatchState, EVBriefingQuality here |
| P0 | `Valdruun/Source/VGame/VGameConstants.h` | tail | Append Phase 72 constants block |
| P0 | `Valdruun/Source/VGame/Companions/VCompanionManager.h` | all | GetActiveParty(), IsOnBench(), CompanionClassMap patterns |
| P0 | `Valdruun/Source/VGame/Companions/VCompanionData.h` | all | UVCompanionData fields (DefaultClass, CompanionID) |
| P0 | `Valdruun/Source/VGame/World/VZoneData.h` | all | Where to add ThreatProfile field; existing Patch K pattern |
| P1 | `Valdruun/Source/VGame/UI/VWorldMapWidget.h/.cpp` | all | Existing delegate pattern and cached state style |
| P1 | `Valdruun/Source/VGame/UI/VFastTravelWidget.h` | 1–80 | FVFastTravelEntry struct — need to add 3 fields |
| P1 | `Valdruun/Source/VGame/UI/VInnRestSequenceWidget.h` | all | EInnRestStep enum — insert new step |
| P1 | `Valdruun/Source/VGame/UI/VPartySwapWidget.h` | all | Confirm existing public API before adding |
| P1 | `Valdruun/Source/VGame/UI/VHUD.h` | all | Pattern for adding widget lifecycle functions |
| P1 | `Valdruun/Source/VGame/Codex/VBestiaryManager.h` | 125–235 | IsEntryUnlocked(), GetAllEntries() for Section 4 |
| P1 | `Valdruun/Source/VGame/World/VDungeonZone.h` | all | Find first-room entry hook or where to add OnFirstRoomEntered |
| P1 | `Valdruun/Source/VGame/Quests/VGuildPost.h` | all | AcceptCommission() — add briefing before accept |
| P2 | `Valdruun/Source/VGame/UI/VGameOverWidget.h` | 1–65 | Abstract widget + UENUM phase enum pattern to mirror |
| P2 | `Valdruun/Source/VGame/Companions/VApprovalSystem.h` | 1–60 | EVApprovalTier values for Cassin gating |
| P2 | `Valdruun/Source/VGame/World/VDifficultySubsystem.h` | function list | GetCurrentDifficulty() for advisory gating |

---

## Patterns to Mirror

### NAMING_CONVENTION
```cpp
// SOURCE: Valdruun/Source/VGame/Companions/VCompanionData.h:58-62
// DataAsset prefix: UVZoneThreatData. Abstract widgets: UCLASS(Abstract, BlueprintType, Blueprintable).
// Subsystem: inherits UGameInstanceSubsystem directly.
UCLASS(BlueprintType)
class VGAME_API UVZoneThreatData : public UDataAsset { ... };

UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVZoneBiomeInfoPanel : public UUserWidget { ... };
```

### ENUM_PHASE_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VGameOverWidget.h:23-62
// Local phase enums defined in the widget header, not VTypes.h.
// Only game-wide enums go in VTypes.h.
UENUM(BlueprintType)
enum class EVGameOverPhase : uint8 { Idle, FadeIn, Hold, OptionsVisible, FadingOut, Complete };
```

### SUBSYSTEM_INITIALIZE
```cpp
// SOURCE: Valdruun/Source/VGame/Companions/VCompanionManager.h:54-67
// No args. VSaveManager restores state after Initialize().
virtual void Initialize(FSubsystemCollectionBase& Collection) override;
```

### FORWARD_DECLARE_IN_HEADER
```cpp
// SOURCE: Valdruun/Source/VGame/Companions/VCompanionManager.h:9
// Full headers only in .cpp to keep compile times short.
class UVCompanionDisplayData;  // forward in .h
// #include "Companions/VCompanionDisplayData.h"  // in .cpp only
```

### USTRUCT_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VFastTravelWidget.h:31-58
// USTRUCT placed in the same header as the class that owns it.
// GENERATED_BODY() required. BlueprintReadOnly on all fields.
USTRUCT(BlueprintType)
struct FVFastTravelEntry
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
    FName ZoneID = NAME_None;
};
```

### CONSTANTS_BLOCK
```cpp
// SOURCE: Valdruun/Source/VGame/VGameConstants.h namespace ValdruunConstants
// All constants inside namespace ValdruunConstants with full comment.
/** Hover delay before VZoneTooltipWidget appears on map hover (seconds) */
constexpr float ZoneTooltipHoverDelaySeconds = 0.4f;
```

### WIDGET_NATIVE_LIFECYCLE
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VButtonPromptWidget.h/.cpp (Phase 68)
// NativeConstruct: cache subsystem, AddDynamic(HandleX)
// NativeDestruct: RemoveDynamic to prevent dangling pointers
virtual void NativeConstruct() override;
virtual void NativeDestruct() override;
```

### BLUEPRINT_IMPLEMENTABLE_EVENT
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VWorldMapWidget.h:92-132
// BlueprintImplementableEvent — Blueprint implements, C++ fires.
UFUNCTION(BlueprintImplementableEvent, Category = "Zone Intelligence")
void OnZoneHovered(FName ZoneID, const FVZoneTooltipData& TooltipData);
```

### ERROR_LOGGING
```cpp
// SOURCE: Multiple files throughout codebase
// UE_LOG(LogTemp, Warning, TEXT("[ClassName] message: %s"), *Param);
// Never silently fail.
UE_LOG(LogTemp, Warning, TEXT("[VTacticalAdvisorSystem] ZoneThreatData not registered for zone: %s"), *ZoneID.ToString());
```

### DATAASSET_REGISTRY_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Companions/VCompanionManager.h:298-310
// TMap<FName, TObjectPtr<UAsset>> in EditDefaultsOnly — populated in BP subclass defaults.
UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
TMap<FName, TObjectPtr<UVZoneThreatData>> ZoneThreatDataRegistry;
```

### COMPANION_CLASS_MAP
```cpp
// SOURCE: Valdruun/Source/VGame/Companions/VCompanionManager.cpp (Initialize())
// CompanionClassMap is populated in Initialize() — 8 entries, one per companion.
// VCompanionIDs namespace: Keth, Seriva, Voss, Sylara, Cassin, Talvara, Essa, Davan
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `VTypes.h` | UPDATE | Add EVThreatLevel, EVPartyMatchState, EVBriefingQuality |
| `VGameConstants.h` | UPDATE | Add Phase 72 constants block |
| `World/VZoneData.h` | UPDATE | Add `ThreatProfile TObjectPtr<UVZoneThreatData>` field (Patch 72 section) |
| `Companions/VZoneThreatData.h` | CREATE | UDataAsset, header-only |
| `Companions/VTacticalAdvisorSystem.h` | CREATE | UGameInstanceSubsystem |
| `Companions/VTacticalAdvisorSystem.cpp` | CREATE | Advisory logic + scoring |
| `Companions/VCompanionRecommendationWidget.h` | CREATE | Abstract UUserWidget |
| `Companions/VCompanionRecommendationWidget.cpp` | CREATE | |
| `Companions/VCombatAdvisoryWidget.h` | CREATE | Abstract UUserWidget |
| `Companions/VCombatAdvisoryWidget.cpp` | CREATE | Auto-dismiss + pin |
| `UI/VZoneBiomeInfoPanel.h` | CREATE | Abstract UUserWidget |
| `UI/VZoneBiomeInfoPanel.cpp` | CREATE | 5-section biome panel |
| `UI/VZoneTooltipWidget.h` | CREATE | Abstract UUserWidget |
| `UI/VZoneTooltipWidget.cpp` | CREATE | Compact hover popup |
| `UI/VWorldMapWidget.h` | UPDATE | Add zone hover/select/overlay API |
| `UI/VWorldMapWidget.cpp` | UPDATE | Cache VTacticalAdvisorSystem, implement new methods |
| `UI/VFastTravelWidget.h` | UPDATE | Add 3 fields to FVFastTravelEntry |
| `UI/VFastTravelWidget.cpp` | UPDATE | Populate new fields in BuildDestinationList() |
| `UI/VInnRestSequenceWidget.h` | UPDATE | Insert ShowTacticalAdvisory into EInnRestStep |
| `UI/VInnRestSequenceWidget.cpp` | UPDATE | Handle new step in AdvanceStep() |
| `World/VDungeonZone.h` | UPDATE | Add OnFirstRoomEntered delegate + NotifyFirstRoomEntered() |
| `World/VDungeonZone.cpp` | UPDATE | Implement first-visit guard |
| `Quests/VGuildPost.h` | UPDATE | Add GetDungeonBriefing() + OnBriefingRequested delegate |
| `Quests/VGuildPost.cpp` | UPDATE | Route dungeon quests through briefing |
| `UI/VPartySwapWidget.h` | UPDATE | Add SetZoneAdvisoryContext() + zone advice BIEs |
| `UI/VPartySwapWidget.cpp` | UPDATE | Populate zone advice on open |
| `UI/VHUD.h` | UPDATE | Add ShowCombatAdvisory() + VCombatAdvisoryWidget lifecycle |
| `UI/VHUD.cpp` | UPDATE | Create/remove advisory widget |

## NOT Building
- Actual map node placement or zone boundary geometry (Blueprint/level design)
- Hunter's Mark system (referenced in advisory gate, already exists or is future)
- Resonance Scan skill (referenced — treat as `bHasResonanceScan` DecisionFlag query)
- Visual element overlay color wash rendering (Blueprint draws the color — C++ provides `GetZoneElementColor()`)
- Cassin companion unlock order gating (Cassin approval is read-only; not unlocking new functionality)
- A second VZoneThreatData asset per zone — one asset per zone, assigned to VZoneData::ThreatProfile

---

## Step-by-Step Tasks

### Task 1: VTypes.h — Add Phase 72 Enums
- **ACTION**: Append three new enums at the end of VTypes.h, after the FVItemEntry struct
- **IMPLEMENT**:
```cpp
// =========================================================
// ZONE THREAT INTELLIGENCE (Phase 72)
// =========================================================

/**
 * Threat level for a zone — shown as a colored dot in map UI.
 * Populated on UVZoneThreatData per zone.
 */
UENUM(BlueprintType)
enum class EVThreatLevel : uint8
{
    Low     UMETA(DisplayName = "Low"),     // Green dot
    Medium  UMETA(DisplayName = "Medium"),  // Amber dot
    High    UMETA(DisplayName = "High"),    // Red dot
    Boss    UMETA(DisplayName = "Boss")     // Purple dot — Archon/boss arena
};

/**
 * How well-suited the current party is for a given zone.
 * Returned by VTacticalAdvisorSystem::GetPartyMatchState().
 * Shown as a green/amber/red dot in the fast travel list.
 */
UENUM(BlueprintType)
enum class EVPartyMatchState : uint8
{
    WellSuited      UMETA(DisplayName = "Well Suited"),      // Green
    PartiallySuited UMETA(DisplayName = "Partially Suited"), // Amber
    NotSuited       UMETA(DisplayName = "Not Suited")        // Red
};

/**
 * Quality tier of the dungeon briefing shown at the Guild Post.
 * Determined by Cassin's approval tier when accepting a dungeon quest.
 * Higher tiers unlock more detailed intel before the player commits.
 */
UENUM(BlueprintType)
enum class EVBriefingQuality : uint8
{
    Basic    UMETA(DisplayName = "Basic"),    // Cassin approval 0–30: element only
    Full     UMETA(DisplayName = "Full"),     // Cassin approval 31+: weakness breakdown
    Bond     UMETA(DisplayName = "Bond")     // Cassin bond: "Cassin has marked all enemy positions"
};
```
- **MIRROR**: Phase 68 enum block pattern at end of VTypes.h
- **GOTCHA**: Do NOT add a "None" fallback to EVPartyMatchState — the match state is always computed; use WellSuited as default when no ThreatData exists
- **VALIDATE**: File saves cleanly; no syntax errors

### Task 2: VGameConstants.h — Add Phase 72 Constants
- **ACTION**: Append a Phase 72 constants block inside `namespace ValdruunConstants`
- **IMPLEMENT**:
```cpp
// =========================================================
// PHASE 72 — ZONE INTELLIGENCE & TACTICAL ADVISORY
// =========================================================

/** Hover delay before VZoneTooltipWidget appears on world map hover (seconds) */
constexpr float ZoneTooltipHoverDelaySeconds = 0.4f;

/** Seconds before VCombatAdvisoryWidget auto-dismisses if not pinned */
constexpr float CombatAdvisoryAutoDismissSeconds = 5.0f;

/** Z-order for VZoneTooltipWidget (compact hover popup) */
constexpr int32 ZoneTooltipWidgetZOrder = 80;

/** Z-order for VZoneBiomeInfoPanel (right panel on map) */
constexpr int32 ZoneBiomePanelZOrder = 75;

/** Z-order for VCompanionRecommendationWidget (inn rest advisory) */
constexpr int32 CompanionRecommendationWidgetZOrder = 60;

/** Z-order for VCombatAdvisoryWidget (bottom-left during combat) */
constexpr int32 CombatAdvisoryWidgetZOrder = 20;

/** Z-order for dungeon entry brief overlay */
constexpr int32 DungeonEntryAdvisoryWidgetZOrder = 110;

/** Duration of the dungeon-entry advisory overlay (seconds) */
constexpr float DungeonEntryAdvisoryDurationSeconds = 2.0f;

/** Max companions returned by GetRecommendedCompanions() */
constexpr int32 TacticalAdvisoryTopN = 3;

/** Max enemies shown in VZoneBiomeInfoPanel Section 4 (Bestiary Preview) */
constexpr int32 ZoneBiomeBestiaryPreviewCount = 4;

/** Companion scoring: class elemental affinity match */
constexpr int32 AdvisoryScoreClassAffinity = 3;

/** Companion scoring: weapon elemental match */
constexpr int32 AdvisoryScoreWeaponMatch = 2;

/** Companion scoring: racial passive relevant */
constexpr int32 AdvisoryScoreRacialPassive = 1;

/** Companion scoring: penalty for elemental weakness to zone enemies */
constexpr int32 AdvisoryScoreWeaknessPenalty = -1;

/** Companion scoring: penalty for being benched */
constexpr int32 AdvisoryScoreBenchPenalty = -2;

/** Cassin approval threshold for Full briefing quality (31+) */
constexpr int32 BriefingQualityFullThreshold = 31;
```
- **MIRROR**: Existing constant block style with full comment per constant
- **GOTCHA**: `BriefingQualityFullThreshold` must match `ApprovalThresholdOpen` (31) from VCompanionData.h — they are the same value by design
- **VALIDATE**: File saves cleanly

### Task 3: Create VZoneThreatData.h (header-only UDataAsset)
- **ACTION**: Create `Valdruun/Source/VGame/Companions/VZoneThreatData.h`
- **IMPLEMENT**:
```cpp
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

    /** Matches the ZoneID on the parent UVZoneData asset. Used as the registry key. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName ZoneID = NAME_None;

    /** Overall danger rating for this zone. Shown as colored dot in map UI. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVThreatLevel ThreatLevel = EVThreatLevel::Medium;

    /**
     * True if this zone is inside Seraphveil territory.
     * Cassin's Bond ability provides full intel for all Seraphveil zones.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    bool bIsSeraphveilZone = false;

    /**
     * For boss arena zones: the dominant element of the Archon/boss.
     * EVElementType::None for non-boss zones.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVElementType ArchonElement = EVElementType::None;


    // ─────────────────────────────────────────────────────────────────────
    // ELEMENTAL PROFILE — what enemies USE and what counters them
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Elements that enemies in this zone primarily attack with.
     * Shown in "Enemy Elements" row of the biome panel (what to RESIST).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> DominantEnemyElements;

    /**
     * Elemental weaknesses shared by enemies in this zone.
     * Shown in "Bring These" row (green). Max 3 shown in tooltip.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> DominantEnemyWeaknesses;

    /**
     * The elements most effective to BRING into this zone.
     * Used for companion scoring (+3 to class affinity score).
     * Often matches DominantEnemyWeaknesses but may differ for special zones.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> RecommendedElements;

    /**
     * Elements that are LESS effective in this zone — enemies resist them.
     * Shown in "Less Effective" row (red tint) in biome panel.
     * Used for companion scoring (-1 weakness penalty).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elements")
    TArray<EVElementType> AvoidElements;


    // ─────────────────────────────────────────────────────────────────────
    // INTEL TEXT — shown in biome panel; quality gated by progression
    // ─────────────────────────────────────────────────────────────────────

    /**
     * 1–2 sentence zone briefing from the guild contact perspective.
     * Shown in biome panel ONLY after zone is fully revealed.
     * Written from an in-world voice — not a gameplay UI label.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Intel",
              meta = (MultiLine = true))
    FText BriefingText;

    /**
     * A one-line special hazard note (optional).
     * e.g. "The Frozen Depths slow movement — equip Thermal Wraps."
     * Shown below the threat bar if non-empty.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Intel",
              meta = (MultiLine = true))
    FText SpecialHazard;

    /**
     * Enemy IDs known to appear in this zone. Used by Section 4 of the biome panel
     * (Bestiary Preview). Up to ZoneBiomeBestiaryPreviewCount (4) are shown;
     * unlock status is read from VBestiaryManager.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Intel")
    TArray<FName> KnownEnemyIDs;
};
```
- **MIRROR**: UVCompanionData.h and UVZoneData.h structure; comments on every field
- **GOTCHA**: No .cpp needed — header-only DataAsset (no logic methods). UBT generates the .gen.h automatically.
- **VALIDATE**: Compiles without errors

### Task 4: Update VZoneData.h — Add ThreatProfile Field
- **ACTION**: Add one new UPROPERTY field to UVZoneData, in a new "PHASE 72" section at the bottom, following the Patch K pattern
- **IMPLEMENT**: Add after the DungeonData field section:
```cpp
// ─────────────────────────────────────────────────────────────────────
// PHASE 72 — ZONE INTELLIGENCE (Tactical Advisory)
// ─────────────────────────────────────────────────────────────────────

/**
 * Optional threat profile for this zone. Populated by Brenden in the editor.
 * Assign the matching DA_Threat_<ZoneID> asset for overworld and dungeon zones.
 *
 * Leave null for city and safe zones — VTacticalAdvisorSystem returns
 * safe defaults (ThreatLevel::Low, EVPartyMatchState::WellSuited) when null.
 *
 * VTacticalAdvisorSystem reads this via the zone registry, not directly —
 * callers should use VTacticalAdvisorSystem::GetZoneThreatData(ZoneID).
 *
 * Phase 72 — Companion Tactical Advisory
 */
UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Intelligence (Phase 72)")
TObjectPtr<UVZoneThreatData> ThreatProfile;
```
- **MIRROR**: The `DungeonData` Patch K addition at lines 221–227 of VZoneData.h
- **GOTCHA**: Must add `#include "Companions/VZoneThreatData.h"` in VZoneData.h (not just a forward declaration) because TObjectPtr<> requires the full type for UPROPERTY serialization
- **VALIDATE**: No circular include — VZoneThreatData.h includes only CoreMinimal.h + VTypes.h

### Task 5: Create VTacticalAdvisorSystem.h
- **ACTION**: Create `Valdruun/Source/VGame/Companions/VTacticalAdvisorSystem.h`
- **IMPLEMENT**:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"   // EVThreatLevel, EVPartyMatchState, EVBriefingQuality, EVElementType
#include "VTacticalAdvisorSystem.generated.h"

// Forward declarations — full headers in .cpp only
class UVZoneThreatData;
class UVCompanionManager;
class UVApprovalSystem;
class UVBestiaryManager;
class UVDifficultySubsystem;
class UVZoneData;
class AVEnemyCharacter;
class UVQuestManager;


/**
 * FVCompanionRecommendation
 *
 * One companion's tactical suitability score for a given zone.
 * Returned as an array of up to TacticalAdvisoryTopN (3) entries,
 * sorted descending by Score.
 *
 * Phase 72 — Companion Tactical Advisory
 */
USTRUCT(BlueprintType)
struct FVCompanionRecommendation
{
    GENERATED_BODY()

    /** Companion ID — matches VCompanionIDs namespace. */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FName CompanionID;

    /** Computed suitability score. Higher = better match for this zone. */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    int32 Score = 0;

    /**
     * Short human-readable reason for this recommendation.
     * e.g. "Ice skills counter Embral enemies" or "Penalized: Fire is weak here".
     * Set by the scoring logic in ScoreCompanion().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FText ReasonText;

    /** True if this companion has been recruited to the roster. */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    bool bIsRecruited = false;

    /** True if this companion is currently in the active party. */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    bool bIsCurrentlyActive = false;
};


/**
 * FVCombatAdvisory
 *
 * In-combat tactical advisory for a specific enemy target.
 * Valid only when the player has earned the intel level to see it.
 * Always check bIsValid before using — invalid advisories must not be shown.
 *
 * Phase 72 — Companion Tactical Advisory
 */
USTRUCT(BlueprintType)
struct FVCombatAdvisory
{
    GENERATED_BODY()

    /**
     * True if this advisory contains usable intel.
     * False if the player has not earned the intel level for this enemy
     * (no Hunter's Mark, no Resonance Scan, no Bestiary entry, not WovenPath).
     * Widget must check this before displaying any advisory content.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    bool bIsValid = false;

    /** The element this enemy is weak to. EVElementType::None if not known. */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    EVElementType WeaknessElement = EVElementType::None;

    /**
     * ID of the skill that exploits the weakness most efficiently.
     * NAME_None if no specific skill recommendation is available.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FName RecommendedSkillID;

    /**
     * ID of the party member whose skills are best suited against this enemy.
     * NAME_None if no recommendation is available.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FName RecommendedCharacterID;

    /** Short advisory text shown in the widget. e.g. "Ice skills deal +50% here." */
    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FText ReasonText;
};


/**
 * FVDungeonBriefing
 *
 * The briefing data shown at the Guild Post before accepting a dungeon quest.
 * Quality is gated by Cassin's approval tier.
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

    /** What quality intel Cassin provides. Determines which fields are populated. */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    EVBriefingQuality Quality = EVBriefingQuality::Basic;

    /**
     * Basic-tier text: dominant enemy element only (e.g. "Expect Fire enemies").
     * Always populated when threat data exists.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    FText ElementSummary;

    /**
     * Full-tier text: complete weakness breakdown.
     * Only populated when Quality >= Full (Cassin approval 31+).
     */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    FText WeaknessBreakdown;

    /**
     * Bond-tier text: the special Bond line from Cassin.
     * Only populated when Quality == Bond.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    FText BondIntelLine;

    /** True if zone-specific threat data was found for this quest's zone. */
    UPROPERTY(BlueprintReadOnly, Category = "Briefing")
    bool bHasThreatData = false;
};


/**
 * FVZoneTooltipData
 *
 * Compact data payload for VZoneTooltipWidget (hover popup on world map).
 * Built by VTacticalAdvisorSystem::BuildTooltipData().
 *
 * Phase 72 — Zone Intelligence
 */
USTRUCT(BlueprintType)
struct FVZoneTooltipData
{
    GENERATED_BODY()

    /** Zone display name. */
    UPROPERTY(BlueprintReadOnly, Category = "Tooltip")
    FText ZoneName;

    /** Kingdom name. Empty if EVKingdom::None. */
    UPROPERTY(BlueprintReadOnly, Category = "Tooltip")
    FText KingdomName;

    /** Dominant elements for the element icon row (max 3 shown). */
    UPROPERTY(BlueprintReadOnly, Category = "Tooltip")
    TArray<EVElementType> DominantElements;

    /** Threat level for the colored dot. Low if no ThreatData exists. */
    UPROPERTY(BlueprintReadOnly, Category = "Tooltip")
    EVThreatLevel ThreatLevel = EVThreatLevel::Low;

    /** True if zone has been revealed on the map. False = show nothing. */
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
 * All zone data is stored in UVZoneThreatData DataAssets, assigned to
 * UVZoneData::ThreatProfile in the UE5 editor by Brenden.
 * This subsystem does NOT own the data — it aggregates it from ZoneData
 * (via VZoneManager) and companion data (via VCompanionManager).
 *
 * PROGRESSIVE INTEL UNLOCK
 * ─────────────────────────
 * Intel is gated by what the player has discovered:
 *   Unrevealed zone:          No data shown (bIsRevealed = false)
 *   Partially revealed:       Zone name + kingdom only
 *   Fully revealed:           Biome description unlocked
 *   First enemy encountered:  Basic element profile
 *   Bestiary entries:         Full threat profile (enemy icons + weaknesses)
 *   Cassin Bond:              All Seraphveil zones show full data
 *   Voidtracker Null Scent:   All zones show passive full data
 *     (checked via DecisionFlag "VoidtrackerNullScent_Lv3" in VQuestManager)
 *
 * SCORING FORMULA (GetRecommendedCompanions)
 * ───────────────────────────────────────────
 *   +3: companion's class primary element is in ThreatData->RecommendedElements
 *   +2: companion's equipped weapon type has elemental match to RecommendedElements
 *   +1: companion's racial passive provides a relevant resistance bonus
 *   -1: companion's class primary element is in ThreatData->AvoidElements
 *   -2: companion is currently benched (not in active party)
 *
 * NULL ELEMENT RULE
 * ──────────────────
 * Any party containing a companion whose primary class element is Null
 * immediately returns EVPartyMatchState::WellSuited — Null bypasses all
 * elemental resistances (GDD § 8 — Seraphveil).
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

    /** Caches subsystem pointers. ZoneThreatDataRegistry populated by BP subclass. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // ZONE THREAT DATA REGISTRY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the threat profile for a zone, or nullptr if none is registered.
     * Safe to call with NAME_None — returns nullptr and logs VeryVerbose.
     *
     * @param ZoneID  The zone to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Advisory|Zones")
    UVZoneThreatData* GetZoneThreatData(FName ZoneID) const;

    /**
     * Builds the compact tooltip data for the hover popup on the world map.
     * Respects the progressive intel unlock rules.
     *
     * @param ZoneID    The zone being hovered.
     * @param OutData   Populated with tooltip content; bIsRevealed = false if zone not revealed.
     */
    UFUNCTION(BlueprintCallable, Category = "Advisory|Zones")
    void BuildTooltipData(FName ZoneID, FVZoneTooltipData& OutData) const;

    /**
     * Returns the element overlay color for a zone (used in element overlay mode on the map).
     * Returns the color of the FIRST entry in DominantEnemyElements.
     * Returns FLinearColor::White if no threat data or no dominant elements.
     *
     * Color values (matches VNullShieldVisualComponent element colors):
     *   Ice=#A8D4F0, Fire=#E87030, Water=#3090A8, Earth=#906030, Air=#D8E8F0,
     *   Light=#F0D848, Shadow=#4A2870, Null=#E4E0E0 (pulse), None=White
     *
     * @param ZoneID  The zone to look up.
     */
    UFUNCTION(BlueprintPure, Category = "Advisory|Zones")
    FLinearColor GetZoneElementColor(FName ZoneID) const;


    // ─────────────────────────────────────────────────────────────────────
    // COMPANION RECOMMENDATIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the top TacticalAdvisoryTopN (3) companions scored for the given zone.
     * Returns an empty array if ZoneID has no threat data — no recommendation shown.
     *
     * Scoring rules (see class comment for full formula):
     *   +3 class affinity, +2 weapon match, +1 racial passive, -1 weakness, -2 benched
     *
     * @param ZoneID  The target zone.
     */
    UFUNCTION(BlueprintCallable, Category = "Advisory|Companions")
    TArray<FVCompanionRecommendation> GetRecommendedCompanions(FName ZoneID) const;

    /**
     * Returns how well-suited the given party is for the zone.
     * A party containing a Null-element companion always returns WellSuited.
     * Returns WellSuited if no threat data exists for the zone.
     *
     * @param ZoneID       The zone to check.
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
     * @param ZoneID       The zone to check.
     * @param ActiveParty  The active companion IDs.
     */
    UFUNCTION(BlueprintCallable, Category = "Advisory|Companions")
    FText GetPartyMatchText(FName ZoneID, const TArray<FName>& ActiveParty) const;


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT ADVISORY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns a combat advisory for a specific enemy target.
     * FVCombatAdvisory::bIsValid will be false if the player has not yet
     * earned the intel level to see this enemy's weakness.
     *
     * Intel unlock conditions (any one suffices):
     *   • Hunter's Mark active (DecisionFlag "HuntersMark_Active")
     *   • Resonance Scan used this combat (DecisionFlag "ResonanceScan_UsedThisCombat")
     *   • Bestiary entry exists (VBestiaryManager::IsEntryUnlocked(EnemyID))
     *   • WovenPath difficulty (always unlocked on Easy)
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
     * Quality is determined by Cassin's current approval tier.
     *
     * Cassin bond check: if VApprovalSystem::GetApprovalTier("Cassin") == Bond
     * AND the zone is Seraphveil (bIsSeraphveilZone), returns Bond-tier briefing.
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
     * Missing entries log a VeryVerbose message and return nullptr — not a crash.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
    TMap<FName, TObjectPtr<UVZoneThreatData>> ZoneThreatDataRegistry;


    // ─────────────────────────────────────────────────────────────────────
    // CLASS → ELEMENT MAP (populated in Initialize())
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Maps EVClassType → primary element for that class.
     * Used by the scoring formula to check class affinity.
     * Populated once in Initialize() — hardcoded from GDD § 11 class identities.
     * Never edit this at runtime.
     */
    TMap<EVClassType, EVElementType> ClassElementMap;


private:

    /**
     * Scores a single companion for the given zone's threat profile.
     * Returns the populated FVCompanionRecommendation.
     *
     * @param CompanionID  The companion to score.
     * @param ThreatData   The zone's threat profile (must not be null).
     */
    FVCompanionRecommendation ScoreCompanion(FName CompanionID,
                                              const UVZoneThreatData* ThreatData) const;

    /**
     * Returns true if the player has full-reveal intel for this zone.
     * Checks: zone revealed, Voidtracker Null Scent Lv3 flag, Cassin Bond+Seraphveil.
     *
     * @param ZoneID  Zone to check.
     * @param ThreatData  Optional threat data (used for bIsSeraphveilZone check).
     */
    bool HasFullZoneIntel(FName ZoneID, const UVZoneThreatData* ThreatData) const;

    /** Cached subsystem pointers — set in Initialize(), never null after that. */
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
```
- **MIRROR**: VCompanionManager.h structure, VFastTravelWidget.h for struct placement
- **GOTCHA**: All subsystem pointers cached as UPROPERTY() TObjectPtr to prevent GC. Cast with `GetGameInstance()->GetSubsystem<>()` in Initialize().
- **VALIDATE**: Header compiles; no circular includes

### Task 6: Create VTacticalAdvisorSystem.cpp
- **ACTION**: Create `Valdruun/Source/VGame/Companions/VTacticalAdvisorSystem.cpp`
- **IMPLEMENT**: Full implementation with these key methods:

```cpp
// Initialize() — cache all subsystem pointers + build ClassElementMap
void UVTacticalAdvisorSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UGameInstance* GI = GetGameInstance();
    CachedCompanionManager    = GI->GetSubsystem<UVCompanionManager>();
    CachedApprovalSystem      = GI->GetSubsystem<UVApprovalSystem>();
    CachedBestiaryManager     = GI->GetSubsystem<UVBestiaryManager>();
    CachedDifficultySubsystem = GI->GetSubsystem<UVDifficultySubsystem>();
    CachedQuestManager        = GI->GetSubsystem<UVQuestManager>();

    // Class → Element map from GDD § 11 class identities
    ClassElementMap.Add(EVClassType::Ruinedge,        EVElementType::Shadow);
    ClassElementMap.Add(EVClassType::Mirrorclad,      EVElementType::Light);
    ClassElementMap.Add(EVClassType::Tidecaller,      EVElementType::Water);
    ClassElementMap.Add(EVClassType::Embermancer,     EVElementType::Fire);
    ClassElementMap.Add(EVClassType::Frostweaver,     EVElementType::Ice);
    ClassElementMap.Add(EVClassType::Stoneguard,      EVElementType::Earth);
    ClassElementMap.Add(EVClassType::Galerunner,      EVElementType::Air);
    ClassElementMap.Add(EVClassType::BloodriteHealer, EVElementType::None);  // Healer — no elemental primary
    ClassElementMap.Add(EVClassType::Voidwalker,      EVElementType::Null);  // Cassin
    ClassElementMap.Add(EVClassType::ResonanceBlade,  EVElementType::Light);
    ClassElementMap.Add(EVClassType::Soulbinder,      EVElementType::Shadow);
}

// GetPartyMatchState() — Null check first, then count RecommendedElement matches
EVPartyMatchState UVTacticalAdvisorSystem::GetPartyMatchState(FName ZoneID, const TArray<FName>& ActiveParty) const
{
    // No threat data = no danger, default well suited
    const UVZoneThreatData* ThreatData = GetZoneThreatData(ZoneID);
    if (!ThreatData) return EVPartyMatchState::WellSuited;

    // Null element in party bypasses all elemental resistances (GDD § 8)
    for (const FName& ID : ActiveParty)
    {
        EVClassType Class = CachedCompanionManager->GetCompanionClass(ID);
        const EVElementType* Elem = ClassElementMap.Find(Class);
        if (Elem && *Elem == EVElementType::Null) return EVPartyMatchState::WellSuited;
    }

    // Count how many active party members have a recommended element
    int32 MatchCount = 0;
    for (const FName& ID : ActiveParty)
    {
        EVClassType Class = CachedCompanionManager->GetCompanionClass(ID);
        const EVElementType* Elem = ClassElementMap.Find(Class);
        if (Elem && ThreatData->RecommendedElements.Contains(*Elem)) MatchCount++;
    }

    if (MatchCount >= 2) return EVPartyMatchState::WellSuited;
    if (MatchCount == 1) return EVPartyMatchState::PartiallySuited;
    return EVPartyMatchState::NotSuited;
}

// ScoreCompanion() — apply scoring formula, build reason text
FVCompanionRecommendation UVTacticalAdvisorSystem::ScoreCompanion(FName CompanionID,
    const UVZoneThreatData* ThreatData) const
{
    FVCompanionRecommendation Result;
    Result.CompanionID = CompanionID;
    Result.bIsRecruited = CachedCompanionManager->IsRecruited(CompanionID);
    Result.bIsCurrentlyActive = CachedCompanionManager->IsInParty(CompanionID);

    EVClassType Class = CachedCompanionManager->GetCompanionClass(CompanionID);
    const EVElementType* ClassElem = ClassElementMap.Find(Class);

    // +3: class affinity to recommended element
    if (ClassElem && ThreatData->RecommendedElements.Contains(*ClassElem))
    {
        Result.Score += ValdruunConstants::AdvisoryScoreClassAffinity;
        Result.ReasonText = FText::Format(
            NSLOCTEXT("Advisory", "ClassAffinity", "{0} skills are strong here."),
            FText::FromName(CompanionID));
    }

    // -1: class element weak to zone enemies (element is in AvoidElements)
    if (ClassElem && ThreatData->AvoidElements.Contains(*ClassElem))
    {
        Result.Score += ValdruunConstants::AdvisoryScoreWeaknessPenalty;
        if (Result.ReasonText.IsEmpty())
            Result.ReasonText = NSLOCTEXT("Advisory", "Weakness", "Less effective against these enemies.");
    }

    // -2: currently benched
    if (!Result.bIsCurrentlyActive && Result.bIsRecruited)
    {
        Result.Score += ValdruunConstants::AdvisoryScoreBenchPenalty;
    }

    // Unrecruited companions get a default reason
    if (!Result.bIsRecruited)
    {
        Result.ReasonText = NSLOCTEXT("Advisory", "NotRecruited", "Not yet recruited.");
    }

    if (Result.ReasonText.IsEmpty())
    {
        Result.ReasonText = NSLOCTEXT("Advisory", "Neutral", "No special advantage or weakness.");
    }

    return Result;
}

// GetRecommendedCompanions() — score all 8, sort descending, return top 3
TArray<FVCompanionRecommendation> UVTacticalAdvisorSystem::GetRecommendedCompanions(FName ZoneID) const
{
    const UVZoneThreatData* ThreatData = GetZoneThreatData(ZoneID);
    if (!ThreatData)
    {
        UE_LOG(LogTemp, VeryVerbose,
            TEXT("[VTacticalAdvisorSystem] No ThreatData for zone %s — no recommendations."),
            *ZoneID.ToString());
        return {};
    }

    // Score all 8 companions
    static const TArray<FName> AllCompanions = {
        VCompanionIDs::Keth, VCompanionIDs::Seriva, VCompanionIDs::Voss,
        VCompanionIDs::Sylara, VCompanionIDs::Cassin, VCompanionIDs::Talvara,
        VCompanionIDs::Essa, VCompanionIDs::Davan
    };

    TArray<FVCompanionRecommendation> Scored;
    Scored.Reserve(AllCompanions.Num());
    for (const FName& ID : AllCompanions)
        Scored.Add(ScoreCompanion(ID, ThreatData));

    // Sort descending by score
    Scored.Sort([](const FVCompanionRecommendation& A, const FVCompanionRecommendation& B)
    {
        return A.Score > B.Score;
    });

    // Return top N
    const int32 Count = FMath::Min(Scored.Num(), ValdruunConstants::TacticalAdvisoryTopN);
    return TArray<FVCompanionRecommendation>(Scored.GetData(), Count);
}

// GetCombatAdvisory() — check intel unlock conditions, then build advisory
FVCombatAdvisory UVTacticalAdvisorSystem::GetCombatAdvisory(AVEnemyCharacter* Target) const
{
    FVCombatAdvisory Result;
    if (!Target) return Result;   // bIsValid stays false

    const FName EnemyID = Target->GetEnemyID();   // assumed accessor on AVEnemyCharacter

    // Check intel unlock conditions
    const bool bWovenPath = (CachedDifficultySubsystem &&
        CachedDifficultySubsystem->GetCurrentDifficulty() == EVDifficulty::WovenPath);
    const bool bBestiaryKnown = (CachedBestiaryManager && CachedBestiaryManager->IsEntryUnlocked(EnemyID));
    const bool bHuntersMark = (CachedQuestManager && CachedQuestManager->GetFlag("HuntersMark_Active") != 0);
    const bool bResonanceScan = (CachedQuestManager && CachedQuestManager->GetFlag("ResonanceScan_UsedThisCombat") != 0);

    if (!bWovenPath && !bBestiaryKnown && !bHuntersMark && !bResonanceScan)
        return Result;   // No intel — bIsValid stays false

    Result.bIsValid = true;
    // Populate from enemy data — weakness element is set by designer on UVEnemyData
    // Blueprint reads RecommendedSkillID and RecommendedCharacterID for display
    Result.WeaknessElement = Target->GetPrimaryWeakness();   // assumed accessor
    Result.ReasonText = FText::Format(
        NSLOCTEXT("Advisory", "CombatHint", "Weak to {0}."),
        FText::FromString(UEnum::GetValueAsString(Result.WeaknessElement)));

    return Result;
}
```
- **GOTCHA**: `GetEnemyID()` and `GetPrimaryWeakness()` must be methods on AVEnemyCharacter — check that file before writing; if they don't exist, use `EnemyDataAsset->EnemyID` and `EnemyDataAsset->ElementWeaknesses[0]` via a cached TObjectPtr.
- **GOTCHA**: `static const TArray` of all companion IDs inside a function — this is fine in UE5 C++ since it's a const compile-time value; avoids recreating the array every call.
- **GOTCHA**: The ClassElementMap assignment in Initialize() must use the actual EVClassType values from VTypes.h (lines ~222+). Read VTypes.h to verify the exact enum value names before writing the Initialize() body.
- **VALIDATE**: All methods compile; no missing includes

### Task 7: Create VZoneTooltipWidget.h/.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VZoneTooltipWidget.h` and `.cpp`
- **IMPLEMENT**:
  - `Abstract UUserWidget`, compact hover popup
  - `ShowTooltip(const FVZoneTooltipData& Data)` — sets internal data, fires `OnTooltipShown(Data)`
  - `HideTooltip()` — fires `OnTooltipHidden()`
  - `bIsVisible` BlueprintReadOnly
  - **BlueprintImplementableEvents**: `OnTooltipShown(FVZoneTooltipData Data)`, `OnTooltipHidden()`
  - C++ provides ONLY data routing — Blueprint positions the widget near cursor and animates it
  - **ZOrder**: ZoneTooltipWidgetZOrder (80) — added to the viewport by VWorldMapWidget::NativeConstruct
  - **Key note**: The 0.4s hover delay is managed by Blueprint (FTimerHandle on hover begin/end events). C++ provides the constant `ZoneTooltipHoverDelaySeconds` and the `ShowTooltip()` entry point.

### Task 8: Create VZoneBiomeInfoPanel.h/.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VZoneBiomeInfoPanel.h` and `.cpp`
- **IMPLEMENT**:
  - `Abstract UUserWidget`, right-panel zone detail view
  - `FVBiomePanelData` USTRUCT (all 5 sections bundled):
    ```cpp
    USTRUCT(BlueprintType) struct FVBiomePanelData {
        FName ZoneID; FText ZoneName; FText KingdomName; FLinearColor KingdomAccentColor;
        FText BiomeDescription; TArray<EVElementType> EnemyElements;
        TArray<EVElementType> RecommendedElements; TArray<EVElementType> AvoidElements;
        EVThreatLevel ThreatLevel; FText SpecialHazard;
        EVPartyMatchState PartyMatch; FText PartyMatchText;
        TArray<FName> KnownEnemyIDs;   // for Section 4 — up to 4
        int32 EnemiesCatalogued; int32 EnemiesTotal;   // "X of Y catalogued"
        bool bHasThreatData;
    };
    ```
  - `PopulateForZone(FName ZoneID)` — calls VTacticalAdvisorSystem + VBestiaryManager, builds FVBiomePanelData, fires `OnPanelDataReady(FVBiomePanelData)`
  - `ClearPanel()` — fires `OnPanelCleared()`
  - `NotifyQuickActionPressed(FName ActionID)` — fires `OnQuickActionRequested(ActionID)`. ActionIDs: `"RestHere"`, `"ViewQuests"`, `"FastTravelHere"`, `"SetObjective"`
  - **BlueprintImplementableEvents**: `OnPanelDataReady(FVBiomePanelData Data)`, `OnPanelCleared()`, `OnQuickActionRequested(FName ActionID)`
  - CRITICAL: Section 3 (Party Match) text uses "CRITICAL: information only — never blocks entry" — no button to cancel travel here. Only advisory text + companion portraits (Blueprint sources portraits from VCompanionManager::GetCompanionDisplayData).

### Task 9: Create VCompanionRecommendationWidget.h/.cpp
- **ACTION**: Create `Valdruun/Source/VGame/Companions/VCompanionRecommendationWidget.h` and `.cpp`
- **IMPLEMENT**:
  - `Abstract UUserWidget`, inn-rest advisory for top 3 companions
  - `ShowRecommendationsForZone(FName ZoneID)` — calls VTacticalAdvisorSystem::GetRecommendedCompanions(ZoneID), fires `OnRecommendationsReady(TArray<FVCompanionRecommendation> Recs, FText ZoneNameText)` 
  - `NotifyDismissed()` — fires `OnDismissed()`
  - Footer text: `"This is a suggestion — your call."` — NSLOCTEXT, never empty
  - Unrecruited companions: Blueprint reads `bIsRecruited = false` and shows silhouette + `RecruitLocationHint`. The hint is sourced from VCompanionData::RecruitCityID — Blueprint looks up city name from VZoneData.
  - **BlueprintImplementableEvents**: `OnRecommendationsReady(TArray<FVCompanionRecommendation> Recs, FText ZoneNameText)`, `OnDismissed()`
  - **ZOrder**: CompanionRecommendationWidgetZOrder (60)

### Task 10: Create VCombatAdvisoryWidget.h/.cpp
- **ACTION**: Create `Valdruun/Source/VGame/Companions/VCombatAdvisoryWidget.h` and `.cpp`
- **IMPLEMENT**:
  - `Abstract UUserWidget`, bottom-left during combat, auto-dismiss + pin
  - `ShowAdvisory(const FVCombatAdvisory& Advisory)` — guard `bIsValid`; sets data; resets dismiss timer; fires `OnAdvisoryShown(Advisory)`
  - `NotifyPinToggled()` — toggles `bIsPinned`; if pinned, stops dismiss timer
  - `GetAutoDismissProgress()` BlueprintPure — `[0,1]` countdown; 1.0 if pinned; Blueprint drives progress bar
  - `bIsPinned` BlueprintReadOnly
  - NativeTick: only runs while `bIsShowing && !bIsPinned`; zero overhead guard at top
  - Auto-dismiss: after `CombatAdvisoryAutoDismissSeconds` (5s) without pin, fires `OnAdvisoryDismissed()`
  - `IsAdvisoryShowing()` BlueprintPure
  - **Difficulty gate**: AVHUD::ShowCombatAdvisory() checks difficulty BEFORE calling ShowAdvisory() — the widget itself is always WovenPath/Unveiled only; AVHUD is the gatekeeper
  - **BlueprintImplementableEvents**: `OnAdvisoryShown(FVCombatAdvisory Advisory)`, `OnAdvisoryDismissed()`
  - **ZOrder**: CombatAdvisoryWidgetZOrder (20)

### Task 11: Update VWorldMapWidget.h/.cpp — Zone Hover/Select + Element Overlay
- **ACTION**: Update existing `UI/VWorldMapWidget.h` and `.cpp`
- **ADD to .h** (forward declare `UVTacticalAdvisorSystem`, `UVZoneTooltipWidget`, `UVZoneBiomeInfoPanel`):
```cpp
// New public BlueprintCallable methods:
UFUNCTION(BlueprintCallable, Category = "Zone Intelligence")
void NotifyZoneHovered(FName ZoneID);           // Blueprint calls after hover delay fires

UFUNCTION(BlueprintCallable, Category = "Zone Intelligence")
void NotifyZoneSelected(FName ZoneID);          // Blueprint calls on zone click/confirm

UFUNCTION(BlueprintCallable, Category = "Zone Intelligence")
void NotifyZoneDeselected();                    // Blueprint calls when nothing selected

UFUNCTION(BlueprintCallable, Category = "Zone Intelligence")
void ToggleElementOverlay();                    // Bound to Tab/L3 input

UFUNCTION(BlueprintPure, Category = "Zone Intelligence")
bool IsElementOverlayActive() const;

UFUNCTION(BlueprintPure, Category = "Zone Intelligence")
FLinearColor GetZoneElementColor(FName ZoneID) const;  // For overlay rendering

// New BlueprintImplementableEvents:
UFUNCTION(BlueprintImplementableEvent, Category = "Zone Intelligence")
void OnZoneHoverDataReady(FName ZoneID, const FVZoneTooltipData& TooltipData);

UFUNCTION(BlueprintImplementableEvent, Category = "Zone Intelligence")
void OnZoneSelected(FName ZoneID);

UFUNCTION(BlueprintImplementableEvent, Category = "Zone Intelligence")
void OnZoneDeselected();

UFUNCTION(BlueprintImplementableEvent, Category = "Zone Intelligence")
void OnElementOverlayToggled(bool bNowActive);

// New cached state:
UPROPERTY(BlueprintReadOnly, Category = "Zone Intelligence")
FName SelectedZoneID;

UPROPERTY(BlueprintReadOnly, Category = "Zone Intelligence")
bool bElementOverlayActive = false;
```
- **ADD to .cpp**: NativeConstruct caches `GetGameInstance()->GetSubsystem<UVTacticalAdvisorSystem>()`; each Notify* method calls the advisor and fires the matching BIE.
- **GOTCHA**: `GetZoneElementColor()` is a pass-through to `VTacticalAdvisorSystem::GetZoneElementColor(ZoneID)` — don't reimplement the color logic in the widget.

### Task 12: Update VFastTravelWidget.h/.cpp — Add Threat/Match to FVFastTravelEntry
- **ACTION**: Add 3 new fields to the existing `FVFastTravelEntry` struct in VFastTravelWidget.h
- **ADD to FVFastTravelEntry**:
```cpp
/** Threat level for this zone. EVThreatLevel::Low if no threat data. Used for the colored dot. */
UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
EVThreatLevel ThreatLevel = EVThreatLevel::Low;

/** Dominant combat element of this zone. EVElementType::None if no threat data or safe zone. */
UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
EVElementType DominantElement = EVElementType::None;

/** How well-suited the current party is. WellSuited if no threat data. */
UPROPERTY(BlueprintReadOnly, Category = "Fast Travel")
EVPartyMatchState PartyMatchState = EVPartyMatchState::WellSuited;
```
- **UPDATE .cpp**: In `BuildDestinationList()`, after populating existing fields, query VTacticalAdvisorSystem for each entry's ZoneID and populate the three new fields.
- **GOTCHA**: Read the existing `BuildDestinationList()` implementation first to find the exact location to append. The method builds `TArray<FVFastTravelEntry>` — the new queries happen inside the per-entry loop.

### Task 13: Update VInnRestSequenceWidget.h/.cpp — Add ShowTacticalAdvisory Step
- **ACTION**: Add a new step to `EInnRestStep` enum and handle it in AdvanceStep()
- **ADD to EInnRestStep** (insert before the final `Complete` step — read the full enum first):
```cpp
/**
 * Step N: Show VCompanionRecommendationWidget if a nearby zone has ThreatData.
 * *Async* — waits for player to dismiss the advisory (or Blueprint skips automatically
 * if no ThreatData exists for the nearest non-city zone).
 * Added in Phase 72 — Companion Tactical Advisory.
 */
ShowTacticalAdvisory   UMETA(DisplayName = "Show Tactical Advisory"),
```
- **ADD to .h** public section:
```cpp
UFUNCTION(BlueprintCallable, Category = "Inn Rest")
void NotifyTacticalAdvisoryDismissed();   // Blueprint calls after player dismisses (or skips)
```
- **ADD BlueprintImplementableEvent** to .h:
```cpp
UFUNCTION(BlueprintImplementableEvent, Category = "Inn Rest")
void OnTacticalAdvisoryRequested(FName NearestZoneID, bool bHasThreatData);
```
- **UPDATE AdvanceStep() in .cpp**: Add case for `EInnRestStep::ShowTacticalAdvisory` — query VZoneManager::GetCurrentZoneID(), call VTacticalAdvisorSystem::GetZoneThreatData(), fire `OnTacticalAdvisoryRequested(ZoneID, bHasThreatData)`. If `!bHasThreatData`, immediately call AdvanceStep() (no widget needed).
- **GOTCHA**: Insert the new enum value BEFORE the final steps — read the full EInnRestStep enum first to find where the companion swap step ends and the save offer step begins. Do NOT reorder existing steps.

### Task 14: Update VDungeonZone.h/.cpp — First-Room Advisory Hook
- **ACTION**: Add delegate + guard to VDungeonZone
- **ADD to VDungeonZone.h**:
```cpp
// Delegate — fired once on first room entry, never again for this session.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFirstRoomEntered,
    FName, ZoneID,
    UVZoneThreatData*, ThreatData);

// In UCLASS public section:
/**
 * Called by Blueprint trigger volume when the player enters the first room.
 * Only fires once per dungeon visit; subsequent calls are no-ops.
 * Blueprint volume calls this via a trigger overlap event.
 *
 * @param InZoneID  The dungeon zone ID (must match VZoneData::ZoneID).
 */
UFUNCTION(BlueprintCallable, Category = "Dungeon Advisory")
void NotifyFirstRoomEntered(FName InZoneID);

/** Broadcast after the first room is entered (once per session per dungeon). */
UPROPERTY(BlueprintAssignable, Category = "Dungeon Advisory")
FOnFirstRoomEntered OnFirstRoomEntered;
```
- **ADD to VDungeonZone.cpp**: `NotifyFirstRoomEntered()` checks a `bFirstRoomAdvisoryFired` bool (set to true after first call, reset in BeginPlay); queries VTacticalAdvisorSystem::GetZoneThreatData(InZoneID); broadcasts OnFirstRoomEntered(InZoneID, ThreatData).
- **IMPORTANT**: The 2-second display duration and `bIsFirstVisit` tracking are Blueprint responsibilities. C++ provides the single-fire delegate. The "not shown on re-entry" is enforced by `bFirstRoomAdvisoryFired` which resets when the actor is destroyed (dungeon unload). Session-only — not persisted to save.

### Task 15: Update VGuildPost.h/.cpp — Dungeon Briefing Before Accept
- **ACTION**: Add briefing support to VGuildPost
- **ADD to VGuildPost.h**:
```cpp
/**
 * Returns the dungeon briefing for the given quest's zone.
 * Called by Blueprint's pre-accept confirmation dialog to show intel
 * before the player confirms.
 *
 * @param QuestID  The commission the player is about to accept.
 * @return         Populated FVDungeonBriefing (bHasThreatData = false if no data).
 */
UFUNCTION(BlueprintPure, Category = "Guild")
FVDungeonBriefing GetBriefingForQuest(FName QuestID) const;
```
- **ADD to VGuildPost.cpp**: `GetBriefingForQuest()` — looks up the quest from VQuestManager, gets the quest's target ZoneID (from UVQuestData), calls VTacticalAdvisorSystem::GetDungeonBriefing(ZoneID). Returns an empty briefing struct if the quest is not a dungeon type (check `bIsDungeon` on target zone's VZoneData).
- **Blueprint responsibility**: Before calling `AcceptCommission(QuestID)`, Blueprint calls `GetBriefingForQuest(QuestID)`. If `bHasThreatData`, it shows the briefing dialog and waits for player confirm before calling AcceptCommission. C++ does NOT change the AcceptCommission() flow itself.
- **GOTCHA**: VQuestData.h has the quest's target zone — read VQuestData.h before writing this implementation to confirm the field name.

### Task 16: Update VPartySwapWidget.h/.cpp — Zone Advice Panel
- **ACTION**: Add zone advisory context to VPartySwapWidget
- **ADD to VPartySwapWidget.h**:
```cpp
/**
 * Set the zone context for the advisory right panel.
 * Call after OpenForPartySwap() with the nearest non-city zone ID.
 * If ZoneID has no threat data, OnZoneAdviceReady fires with empty recommendations.
 *
 * @param ZoneID  The zone the player is heading toward (from VZoneManager current zone).
 */
UFUNCTION(BlueprintCallable, Category = "Zone Advice")
void SetZoneAdvisoryContext(FName ZoneID);

// BlueprintImplementableEvents:
UFUNCTION(BlueprintImplementableEvent, Category = "Zone Advice")
void OnZoneAdviceReady(TArray<FVCompanionRecommendation> Recommendations,
                       FText ZoneName, EVPartyMatchState MatchState);

UFUNCTION(BlueprintImplementableEvent, Category = "Zone Advice")
void OnZoneAdviceCleared();
```
- **ADD to VPartySwapWidget.cpp**: `SetZoneAdvisoryContext()` queries VTacticalAdvisorSystem::GetRecommendedCompanions() and GetPartyMatchState(), fires OnZoneAdviceReady.
- **Blueprint responsibility**: In the party card grid, read `FVCompanionRecommendation::Score > 0` to apply subtle green glow; read `Score < 0` (from AvoidElements penalty) to apply subtle amber tint. The highlight is cosmetic only — no gameplay restriction.

### Task 17: Update VHUD.h/.cpp — VCombatAdvisoryWidget Lifecycle
- **ACTION**: Add ShowCombatAdvisory + widget lifecycle to AVHUD
- **ADD to VHUD.h**:
```cpp
/**
 * Show the combat advisory for the targeted enemy.
 * Difficulty gate: only shows on WovenPath (always) or Unveiled (when intel earned).
 * On Nullborn: silently returns without showing anything.
 *
 * Called by Blueprint when the player selects an enemy target.
 *
 * @param Target  The enemy being targeted.
 */
UFUNCTION(BlueprintCallable, Category = "Combat Advisory")
void ShowCombatAdvisory(AVEnemyCharacter* Target);

/** Dismiss the current combat advisory immediately (e.g. combat ended). */
UFUNCTION(BlueprintCallable, Category = "Combat Advisory")
void DismissCombatAdvisory();

// BlueprintImplementableEvent — Blueprint creates/manages the widget instance:
UFUNCTION(BlueprintImplementableEvent, Category = "Combat Advisory")
void OnCombatAdvisoryDataReady(const FVCombatAdvisory& Advisory);

UFUNCTION(BlueprintImplementableEvent, Category = "Combat Advisory")
void OnCombatAdvisoryDismissed();
```
- **ADD to VHUD.cpp**: `ShowCombatAdvisory()` — checks `CachedDifficultySubsystem->GetCurrentDifficulty() != EVDifficulty::Nullborn`; calls VTacticalAdvisorSystem::GetCombatAdvisory(Target); if `Advisory.bIsValid`, fires `OnCombatAdvisoryDataReady(Advisory)`. On Nullborn: log VeryVerbose and return.
- **GOTCHA**: VHUD does not own the widget TObjectPtr — Blueprint creates BP_VCombatAdvisoryWidget and manages its lifecycle via OnCombatAdvisoryDataReady. The C++ only provides the data.

---

## Testing Strategy

### Unit Tests
No automated tests for this phase (UE5 C++ DataAsset-backed systems are validated manually in-editor).

### Edge Cases Checklist
- [ ] Zone with no ThreatData assigned → WellSuited, Low threat, no recommendations shown (all methods return safe defaults)
- [ ] All 8 companions unrecruited → GetRecommendedCompanions returns 3 entries with bIsRecruited=false and negative scores
- [ ] Party with Null-element companion → GetPartyMatchState always returns WellSuited
- [ ] Cassin not yet recruited → GetDungeonBriefing uses approval 0 (Basic quality)
- [ ] FVCombatAdvisory with bIsValid=false → VHUD does NOT call OnCombatAdvisoryDataReady
- [ ] VInnRestSequenceWidget ShowTacticalAdvisory step → if no ThreatData, AdvanceStep() is called immediately (no wait)
- [ ] VDungeonZone NotifyFirstRoomEntered called twice → second call is silent no-op
- [ ] EVElementType::Null in DominantEnemyElements → GetZoneElementColor returns silver-white (#E4E0E0) with pulse note in comment

---

## Validation Commands

```bash
# UE5 compile check (run from Valdruun/ directory)
# Build the module to catch compile errors:
# In UE5 editor: File > Compile (or use UnrealBuildTool directly)
# Expected: 0 errors, warnings about missing BP setup are acceptable
```

### Manual Validation
- [ ] VTacticalAdvisorSystem subsystem exists in Game Instance after PIE starts
- [ ] GetRecommendedCompanions() returns exactly 3 entries for a zone with ThreatData
- [ ] GetPartyMatchState() returns WellSuited when Voidwalker (Null) class is in party
- [ ] GetCombatAdvisory() returns bIsValid=false on Nullborn difficulty
- [ ] EInnRestStep::ShowTacticalAdvisory step added without reordering existing steps
- [ ] VDungeonZone::NotifyFirstRoomEntered fires delegate exactly once per dungeon visit
- [ ] FVFastTravelEntry has 3 new fields visible in Blueprint editor

---

## Acceptance Criteria
- [ ] All 17 tasks completed
- [ ] 11 new files created (VZoneThreatData.h, VTacticalAdvisorSystem.h/.cpp, VCompanionRecommendationWidget.h/.cpp, VCombatAdvisoryWidget.h/.cpp, VZoneBiomeInfoPanel.h/.cpp, VZoneTooltipWidget.h/.cpp)
- [ ] 10 existing files updated (VTypes.h, VGameConstants.h, VZoneData.h, VWorldMapWidget.h/.cpp, VFastTravelWidget.h/.cpp, VInnRestSequenceWidget.h/.cpp, VDungeonZone.h/.cpp, VGuildPost.h/.cpp, VPartySwapWidget.h/.cpp, VHUD.h/.cpp)
- [ ] No magic numbers — all constants in VGameConstants.h
- [ ] All methods commented explaining what and why
- [ ] No silent failures — all error states logged with UE_LOG

## Completion Checklist
- [ ] EVThreatLevel, EVPartyMatchState, EVBriefingQuality added to VTypes.h
- [ ] Phase 72 constants block added to VGameConstants.h
- [ ] UVZoneThreatData.h header-only DataAsset created
- [ ] VZoneData.h has ThreatProfile field with #include of VZoneThreatData.h
- [ ] VTacticalAdvisorSystem compiles with all 5 methods implemented
- [ ] ClassElementMap populated for all 11 EVClassType values in Initialize()
- [ ] All 4 widget .h/.cpp pairs created (ZoneTooltip, BiomeInfoPanel, CompanionReco, CombatAdvisory)
- [ ] FVFastTravelEntry has 3 new fields; BuildDestinationList() populates them
- [ ] EInnRestStep has new ShowTacticalAdvisory step inserted in correct position
- [ ] VDungeonZone has OnFirstRoomEntered delegate + single-fire guard
- [ ] VGuildPost has GetBriefingForQuest() BlueprintPure
- [ ] VPartySwapWidget has SetZoneAdvisoryContext() and 2 BIEs
- [ ] VHUD has ShowCombatAdvisory() with difficulty gate + DismissCombatAdvisory()

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| AVEnemyCharacter missing GetEnemyID()/GetPrimaryWeakness() | Medium | Blocks Task 6 | Read AVEnemyCharacter.h before writing GetCombatAdvisory(); use EnemyDataAsset direct access as fallback |
| EVClassType values don't match Initialize() map entries | Medium | Wrong scoring | Read VTypes.h lines ~222+ before writing ClassElementMap population |
| EInnRestStep step insertion breaks existing step numbering | Low | Inn rest flow broken | Read the FULL enum before inserting; add at the right position |
| VQuestData.h has no ZoneID field for dungeon quests | Medium | GetBriefingForQuest() can't find zone | Read VQuestData.h first; may need to use a separate TargetZoneID field or skip Guild Post integration if field doesn't exist |
| VDungeonZone.h already has a conflicting first-room delegate | Low | Duplicate delegate | Read VDungeonZone.h fully before adding |

## Notes
- **Blueprint wiring required after this phase**: Create BP_VTacticalAdvisorSystem (child of UVTacticalAdvisorSystem), populate ZoneThreatDataRegistry TMap in class defaults. Create BP subclasses for all 4 new Abstract widgets. Wire VWorldMapWidget's hover/select bindings to Tab input for element overlay.
- **Data population**: All UVZoneThreatData asset VALUES are set by Brenden in the UE5 editor — C++ defines the fields only. Assets are named `DA_Threat_<ZoneID>` (e.g. `DA_Threat_Firstaria`).
- **Progressive intel unlock**: The gating logic lives in `BuildTooltipData()` and `PopulateForZone()` — these check `VMapRevealManager::IsZoneRevealed()` and the Voidtracker flag before populating fields. A zone that's not revealed returns `bIsRevealed = false` in FVZoneTooltipData — the tooltip widget shows nothing.
- **Score ties**: Sorted descending by Score with no secondary sort key — ties are stable (TArray::Sort is stable in UE5 for equal elements). The first 3 entries after sort are returned.
