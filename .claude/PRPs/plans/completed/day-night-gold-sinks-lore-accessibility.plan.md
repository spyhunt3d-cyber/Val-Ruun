# Plan: Phase 81 — Day/Night Driver, Gold Sinks, Lore Reader, Dynamic Difficulty & Color Accessibility

## Summary
Phase 81 builds five independent-but-interconnected systems: a C++→Blueprint data bridge for day/night sky visuals, a structured gold-sink economy layer, a lore item reading widget, an invisible WovenPath difficulty cushion, and a centralized colorblind-safe element color system. All five follow established subsystem and widget patterns from Phases 66–80 with no new architectural patterns introduced.

## User Story
As a player of Valdruun, I want the world to feel alive through dynamic lighting that matches the time of day, meaningful ways to spend gold on the world around me, the ability to read in-world documents I find, a gentle invisible difficulty cushion on easy mode, and fully colorblind-safe UI at all times.

## Problem → Solution
Day/night is tracked by VTimeSubsystem but nothing drives the sky visuals → VDayNightVisualDriver exposes BlueprintPure getters for sky sphere/light binding.
Gold accumulates with nowhere intentional to spend it → VGoldSinkSystem adds 4 structured C++ sinks.
Lore items have no reading UI → VLoreItemReaderWidget shows multi-page parchment viewer.
WovenPath players can hit invisible walls on hard fights → VDynamicDifficultyAdjuster quietly reduces enemy stats.
Element colors are scattered and not colorblind-safe → VColorAccessibilitySystem centralizes all element color resolution.

## Metadata
- **Complexity**: Large
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` lines 1399–1561
- **PRD Phase**: Phase 81
- **Estimated Files**: 11 (5 new .h/.cpp pairs + VItemData.h modification + VGameConstants.h addition)

---

## UX Design

### Before
N/A — internal systems + widget addition

### After
- Sky sphere Blueprint can bind to `GetSunAngle()` / `GetSunColor()` / `GetAmbientIntensity()` each tick
- Gold UI surfaces 4 new spend opportunities (Ley Beacon, Temple, Fae Grove, Maren Intel)
- Readable items in inventory show a parchment reader overlay with page navigation
- WovenPath deaths silently reduce enemy HP/ATK (invisible to player)
- All element color calls go through one function that respects colorblind mode

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Inventory — readable item | No special handling | Opens VLoreItemReaderWidget | Auto-dismisses after 5s or button |
| Gold spend | Only shops/crafting | +4 structured sinks | Blueprint-surfaced per NPC/location |
| Element gem colors | Hardcoded per-system | VColorAccessibilitySystem | Single remapping point |
| Sky visuals | Unchanged blue sky | Blueprint-driven sun arc | C++ data, Blueprint rendering |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/World/VTimeSubsystem.h` | all | GetTimeOfDay(), OnTimezoneChanged delegate — VDayNightVisualDriver binds here |
| P0 | `Valdruun/Source/VGame/Economy/VCurrencyManager.h` | all | SpendGold(), CanAfford(), AddUnveiledMarks() — VGoldSinkSystem calls these |
| P0 | `Valdruun/Source/VGame/World/VDifficultySubsystem.h` | all | GetCurrentDifficulty() — VDynamicDifficultyAdjuster checks EVDifficulty::WovenPath |
| P0 | `Valdruun/Source/VGame/Items/VItemData.h` | all | DataAsset pattern, EVItemType, category groups — VItemData.h modification |
| P0 | `Valdruun/Source/VGame/Combat/VNullShieldVisualComponent.h` | all | GetElementColor() static, EVNullShieldGemShape — VColorAccessibilitySystem replaces |
| P1 | `Valdruun/Source/VGame/VTypes.h` | EVColorblindMode block | None/Protanopia/Deuteranopia/Tritanopia — 4 values |
| P1 | `Valdruun/Source/VGame/VGameConstants.h` | 3148–3239 | Phase 79–80 constants pattern; new Phase 81 block appended here |
| P1 | `Valdruun/Source/VGame/World/VWaystoneSubsystem.h` | all | UnlockBeacon() — called by RestoreLeyBeacon gold sink |
| P1 | `Valdruun/Source/VGame/Quests/VCityStanding.h` | all | ModifyStanding() — called by DonateToTemple gold sink |
| P2 | `Valdruun/Source/VGame/Core/VBlueprintQueryLibrary.h` | all | GetTimeOfDay() already exposed; Phase 81 adds GetSunAngle() etc. as new query functions |

## External Documentation
| Topic | Source | Key Takeaway |
|---|---|---|
| Phase 81 spec | `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` lines 1399–1561 | Authoritative — all values, system names, sink amounts taken from here |

---

## Patterns to Mirror

### NAMING_CONVENTION
```cpp
// SOURCE: Valdruun/Source/VGame/World/VDayNightVisualDriver.h (following existing subsystem pattern)
// Classes: VDayNightVisualDriver, VGoldSinkSystem, VDynamicDifficultyAdjuster, VColorAccessibilitySystem
// Widgets: VLoreItemReaderWidget
// Enums: EVGoldSinkType, EVLorePageState (defined in their own headers)
// Structs: FVSunVisualState, FVGoldSinkResult, FVLorePageData
// All prefixed with V / EV / FV per project convention
```

### SUBSYSTEM_PATTERN (UGameInstanceSubsystem)
```cpp
// SOURCE: Valdruun/Source/VGame/World/VUnderwaterMovementComponent.cpp Initialize
// All five systems follow UGameInstanceSubsystem pattern:
UCLASS()
class VGAME_API UVDayNightVisualDriver : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    // ...
};
// Access pattern: GI->GetSubsystem<UVDayNightVisualDriver>()
```

### BLUEPRINT_PURE_GETTER_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Core/VBlueprintQueryLibrary.h:113-117
// BlueprintPure with WorldContext for static BFLs
UFUNCTION(BlueprintPure, Category = "Valdruun|DayNight",
    meta = (WorldContext = "WorldContextObject"))
static float GetSunAngle(const UObject* WorldContextObject);
```

### DELEGATE_BINDING_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/World/VAmbientAudioManager.cpp
// Bind to existing subsystem delegates in Initialize(); unbind in Deinitialize()
void UVDayNightVisualDriver::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (UVTimeSubsystem* TimeSys = GetGameInstance()->GetSubsystem<UVTimeSubsystem>())
    {
        TimeSys->OnTimezoneChanged.AddDynamic(this, &UVDayNightVisualDriver::HandleTimezoneChanged);
    }
}
```

### GOLD_SPEND_PATTERN (from VCurrencyManager)
```cpp
// SOURCE: Valdruun/Source/VGame/Economy/VCurrencyManager.h
// Always: CanAfford() guard → SpendGold() → reward → broadcast
if (!CurrencyManager->CanAfford(Cost)) { return EResult::InsufficientGold; }
CurrencyManager->SpendGold(Cost);
CurrencyManager->AddUnveiledMarks(RewardUM);
```

### UPROPERTY_DATAASSET_SECTION_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Items/VItemData.h
// New fields added in a clearly labelled block at the END of the UPROPERTY section:
// ─── LORE / READABLE (Phase 81) ──────────────────────────────────────────────
UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore", meta = (EditCondition = "ItemType == EVItemType::Lore"))
bool bIsReadable = false;
```

### ABSTRACT_WIDGET_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VLoreItemReaderWidget.h (following VBanterWidget/VCraftingWidget)
// Abstract UUserWidget with BlueprintImplementableEvents for all visual work
UCLASS(Abstract)
class VGAME_API UVLoreItemReaderWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category = "Lore")
    void OpenForItem(const FName& ItemID, UVItemData* ItemData);
    // ... C++ handles page logic; Blueprint handles parchment visuals
};
```

### CONSTANTS_BLOCK_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/VGameConstants.h lines 3202-3238
// Each phase gets a clearly labeled block at the END of the namespace
// ─────────────────────────────────────────────────────────────────────────────
// PHASE 81 — DAY/NIGHT DRIVER, GOLD SINKS, LORE READER, DDA, COLOR ACCESSIBILITY
// ─────────────────────────────────────────────────────────────────────────────
constexpr float DayNightSunAngleNoon = 0.5f;  // etc.
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Valdruun/Source/VGame/World/VDayNightVisualDriver.h` | CREATE | C++→Blueprint bridge for sky visuals |
| `Valdruun/Source/VGame/World/VDayNightVisualDriver.cpp` | CREATE | Delegate binding + pure getter implementations |
| `Valdruun/Source/VGame/World/VGoldSinkSystem.h` | CREATE | 4 structured gold sink types |
| `Valdruun/Source/VGame/World/VGoldSinkSystem.cpp` | CREATE | Gold spend pipelines |
| `Valdruun/Source/VGame/UI/VLoreItemReaderWidget.h` | CREATE | Parchment reading widget |
| `Valdruun/Source/VGame/UI/VLoreItemReaderWidget.cpp` | CREATE | Page navigation + auto-dismiss logic |
| `Valdruun/Source/VGame/World/VDynamicDifficultyAdjuster.h` | CREATE | WovenPath invisible difficulty cushion |
| `Valdruun/Source/VGame/World/VDynamicDifficultyAdjuster.cpp` | CREATE | Per-encounter death tracking |
| `Valdruun/Source/VGame/World/VColorAccessibilitySystem.h` | CREATE | Centralized element color resolver |
| `Valdruun/Source/VGame/World/VColorAccessibilitySystem.cpp` | CREATE | Colorblind palette tables + ApplyColorblindMode |
| `Valdruun/Source/VGame/Items/VItemData.h` | UPDATE | Add 6 readable fields to Lore section |
| `Valdruun/Source/VGame/VGameConstants.h` | UPDATE | Phase 81 constants block (sun colors, sink costs, lore widget Z-order, DDA thresholds) |

## NOT Building
- Blueprint sky sphere actors or directional light actors (Blueprint work, not C++)
- VSettingsWidget changes (colorblind mode UI already exists in Phase 65 widget)
- Fettlewick trade-in logic (already in VTradeWidget per spec — no new C++ needed)
- VDamageNumberWidget creation (Phase 82+ concern; VColorAccessibilitySystem prepares the data, Blueprint uses it when the widget exists)
- VQuestManager::TrackGroveFunding (GroveFundingTotal tracking is specified as "Track in VQuestManager" — Phase 81 calls SetFlag/ModifyFlag on the existing DecisionFlags system, not a new field)

---

## Step-by-Step Tasks

### Task 1: VGameConstants.h — Phase 81 Constants Block
- **ACTION**: Append a Phase 81 constants block at the end of the ValdruunConstants namespace (before the closing `}`)
- **IMPLEMENT**:
  ```cpp
  // ─────────────────────────────────────────────────────────────────────────────
  // DAY/NIGHT VISUAL DRIVER (Phase 81)
  // ─────────────────────────────────────────────────────────────────────────────

  /** Sun position at midnight (0.0 = midnight per VTimeSubsystem convention). */
  constexpr float DayNightSunAngleMidnight = 0.0f;
  /** Sun angle at noon — direct overhead, maximum intensity. */
  constexpr float DayNightSunAngleNoon = 0.5f;
  /** Minimum ambient light intensity at night (prevents total blackout). */
  constexpr float DayNightAmbientIntensityNight = 0.1f;
  /** Maximum ambient light intensity at solar noon. */
  constexpr float DayNightAmbientIntensityNoon = 1.0f;
  /** Nullrift desaturation per zone corruption level. At 1.0 = fully grey. */
  constexpr float DayNightNullriftDesaturateMax = 1.0f;

  // ─────────────────────────────────────────────────────────────────────────────
  // GOLD SINK SYSTEM (Phase 81)
  // ─────────────────────────────────────────────────────────────────────────────

  /** Gold cost to restore one Seraphveil ley beacon via VGoldSinkSystem. */
  constexpr int32 GoldSinkLeyBeaconCost = 500;
  /** Unveiled Marks awarded per ley beacon restored. */
  constexpr int32 GoldSinkLeyBeaconUMReward = 50;
  /** Number of Seraphveil ley beacons available for restoration. */
  constexpr int32 GoldSinkLeyBeaconCount = 7;
  /** Small temple donation tier (gold). Grants +1 city standing. */
  constexpr int32 GoldSinkTempleSmall = 100;
  /** Medium temple donation tier (gold). Grants +2 standing + 10 UM. */
  constexpr int32 GoldSinkTempleMedium = 500;
  /** Large temple donation tier (gold). Grants +3 standing + codex entry. */
  constexpr int32 GoldSinkTempleLarge = 1000;
  /** UM reward for medium temple donation. */
  constexpr int32 GoldSinkTempleMediumUM = 10;
  /** City standing change for small temple donation. */
  constexpr int32 GoldSinkTempleSmallStanding = 1;
  /** City standing change for medium temple donation. */
  constexpr int32 GoldSinkTempleMediumStanding = 2;
  /** City standing change for large temple donation. */
  constexpr int32 GoldSinkTempleLargeStanding = 3;
  /** Cost per Fae Grove section restoration (Lumaveth only). 5 sections total. */
  constexpr int32 GoldSinkFaeGroveSectionCost = 200;
  /** Number of Fae Grove sections to fully restore. */
  constexpr int32 GoldSinkFaeGroveSectionCount = 5;
  /** Approval bonus to Sylara when all 5 Fae Grove sections are restored. */
  constexpr int32 GoldSinkFaeGroveFullRestoreApproval = 10;
  /** Cost of a Zone Enemy Report intelligence purchase (Maren Court). */
  constexpr int32 GoldSinkIntelZoneReport = 200;
  /** Cost of an Archon Intelligence report (Maren Court). */
  constexpr int32 GoldSinkIntelArchon = 500;
  /** Cost of a Political Dossier revealing Veilbound agents (Maren Court). */
  constexpr int32 GoldSinkIntelDossier = 800;

  // ─────────────────────────────────────────────────────────────────────────────
  // LORE ITEM READER WIDGET (Phase 81)
  // ─────────────────────────────────────────────────────────────────────────────

  /** Z-order for the lore reader — above inventory (50) and crafting (55), below character page (60). */
  constexpr int32 LoreItemReaderWidgetZOrder = 58;
  /** Auto-dismiss time in seconds if player doesn't interact (0 = no auto-dismiss). */
  constexpr float LoreItemReaderAutoDismissSeconds = 5.0f;

  // ─────────────────────────────────────────────────────────────────────────────
  // DYNAMIC DIFFICULTY ADJUSTER (Phase 81)
  // ─────────────────────────────────────────────────────────────────────────────

  /** Death count that triggers the first DDA reduction (-5% enemy HP/ATK). */
  constexpr int32 DDADeathThreshold1 = 3;
  /** Death count that triggers the second DDA reduction (-10% total). */
  constexpr int32 DDADeathThreshold2 = 5;
  /** Death count that triggers the maximum DDA reduction (-15% total). */
  constexpr int32 DDADeathThreshold3 = 8;
  /** HP/ATK modifier applied at threshold 1 (0.95 = -5%). */
  constexpr float DDAModifierTier1 = 0.95f;
  /** HP/ATK modifier applied at threshold 2 (0.90 = -10%). */
  constexpr float DDAModifierTier2 = 0.90f;
  /** HP/ATK modifier applied at threshold 3 and beyond (0.85 = -15%, floor). */
  constexpr float DDAModifierTier3 = 0.85f;
  ```
- **MIRROR**: CONSTANTS_BLOCK_PATTERN
- **IMPORTS**: None (constants header, no includes needed)
- **GOTCHA**: Append BEFORE the `} // namespace ValdruunConstants` closing brace (line 3239). Using `constexpr int32` not `constexpr float` for integer gold costs.
- **VALIDATE**: File compiles; `ValdruunConstants::GoldSinkLeyBeaconCost` is accessible from other translation units

---

### Task 2: VItemData.h — Add Readable Fields
- **ACTION**: Open VItemData.h, find the end of the UPROPERTY section, add Phase 81 readable block
- **IMPLEMENT**: Add after the last existing UPROPERTY field group:
  ```cpp
  // ─── LORE / READABLE (Phase 81) ──────────────────────────────────────────────
  // These fields are only used when ItemType == EVItemType::Lore.
  // Non-Lore items will have bIsReadable = false and empty text fields.
  // Content is intentional in-world text — write it as the character would write it.

  /** True if this lore item can be read via the VLoreItemReaderWidget. */
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
      meta = (EditCondition = "ItemType == EVItemType::Lore"))
  bool bIsReadable = false;

  /** Display title shown at the top of the parchment reader. */
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
      meta = (EditCondition = "bIsReadable", MultiLine = true))
  FText ReadableTitle;

  /** Author or source line shown below the title. */
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
      meta = (EditCondition = "bIsReadable"))
  FText ReadableAuthor;

  /** Content of page 1. Always shown first. Required if bIsReadable is true. */
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
      meta = (EditCondition = "bIsReadable", MultiLine = true))
  FText ReadableContent;

  /**
   * Total page count including page 1.
   * 1 = single page (AdditionalPages ignored), 2+ = multi-page document.
   * Must equal AdditionalPages.Num() + 1.
   */
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
      meta = (EditCondition = "bIsReadable", ClampMin = 1, ClampMax = 20))
  int32 PageCount = 1;

  /**
   * Content for pages 2 through N (index 0 = page 2, index 1 = page 3, etc.).
   * Array length must equal PageCount - 1.
   */
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lore",
      meta = (EditCondition = "bIsReadable"))
  TArray<FText> AdditionalPages;
  ```
- **MIRROR**: UPROPERTY_DATAASSET_SECTION_PATTERN
- **IMPORTS**: None (FText already included via CoreMinimal)
- **GOTCHA**: Read the full VItemData.h first to find the exact insertion point. Use `meta = (EditCondition = ...)` so non-Lore items don't show these fields cluttering the editor. `PageCount = 1` default prevents division-by-zero in page navigation.
- **VALIDATE**: File compiles; `UVItemData::bIsReadable` is accessible

---

### Task 3: VDayNightVisualDriver.h
- **ACTION**: Create header for the day/night C++→Blueprint data bridge subsystem
- **IMPLEMENT**:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "World/VTimeSubsystem.h"   // EVTimeZone, OnTimezoneChanged
  #include "VDayNightVisualDriver.generated.h"

  /**
   * UVDayNightVisualDriver
   *
   * C++→Blueprint bridge for day/night sky visual data (Phase 81).
   *
   * WHY THIS EXISTS
   * ───────────────
   * VTimeSubsystem tracks game time but does not touch UE5 rendering objects
   * (sky sphere, directional light, sky atmosphere). This subsystem converts
   * the normalized 0.0–1.0 time-of-day into meaningful visual values (sun angle,
   * sky color, ambient intensity) that Blueprint can apply to those actors each tick.
   *
   * INTENDED BLUEPRINT USAGE
   * ─────────────────────────
   * Create BP_DayNightController in each playable level.
   * In its Tick function, call:
   *   GetSunAngle(), GetSunColor(), GetAmbientIntensity(), GetMoonVisible(), GetStarIntensity()
   * and feed the results to your sky sphere actor and directional light.
   * This is intentionally Blueprint work — C++ never touches renderer actors directly.
   *
   * KINGDOM OVERRIDES
   * ──────────────────
   * Certain kingdoms apply permanent tints regardless of time:
   *   Lumaveth:  all sun colors → perpetual golden hour (#F0D878)
   *   Noxvael:   ambient always near-zero (dark realm)
   *   Embral:    red-orange tint applied to all outputs
   *   Rimvael:   GetAuroraActive() returns true during Night timezone
   *
   * NULLRIFT VISUAL OVERRIDE
   * ─────────────────────────
   * GetDesaturateMultiplier() returns 0.0 (full color) through 1.0 (full grey).
   * Blueprint multiplies output colors by (1 - DesaturateMultiplier) to grey the world
   * when Nullrift corruption is high.
   *
   * GDD reference: Phase 81
   */
  UCLASS()
  class VGAME_API UVDayNightVisualDriver : public UGameInstanceSubsystem
  {
      GENERATED_BODY()

  public:

      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;

      // ─────────────────────────────────────────────────────────────────────
      // VISUAL DATA QUERIES — call from Blueprint Tick
      // ─────────────────────────────────────────────────────────────────────

      /**
       * Sun position angle [0.0, 1.0] where 0.0 = midnight, 0.5 = noon.
       * Blueprint converts to degrees: Angle * 360.0 = yaw rotation for directional light.
       * Kingdom overrides do NOT change this value — sun arc is always accurate.
       */
      UFUNCTION(BlueprintPure, Category = "DayNight")
      float GetSunAngle() const;

      /**
       * Sky / directional light color for the current time and kingdom.
       *   Dawn:  #F4A460 (sandy brown warm)
       *   Noon:  #FFFAF0 (floral white near-neutral)
       *   Dusk:  #FF6347 (tomato red-orange)
       *   Night: #191970 (midnight blue)
       * Kingdom overrides applied on top:
       *   Lumaveth:  all times → #F0D878 (golden hour permanent)
       *   Embral:    red-orange tint blended in
       *   Noxvael:   desaturated near-black
       * Nullrift desaturation applied last via GetDesaturateMultiplier().
       */
      UFUNCTION(BlueprintPure, Category = "DayNight")
      FLinearColor GetSunColor() const;

      /**
       * Ambient scene light intensity [0.1, 1.0].
       *   Night: 0.1 (DayNightAmbientIntensityNight)
       *   Noon:  1.0 (DayNightAmbientIntensityNoon)
       *   Dawn/Dusk: interpolated
       * Noxvael override: clamps output to 0.05 regardless of time.
       */
      UFUNCTION(BlueprintPure, Category = "DayNight")
      float GetAmbientIntensity() const;

      /**
       * True when the moon should be visible (Night timezone only).
       * Blueprint shows/hides the moon mesh based on this flag.
       */
      UFUNCTION(BlueprintPure, Category = "DayNight")
      bool GetMoonVisible() const;

      /**
       * Star field intensity [0.0, 1.0].
       * 0.0 during Day/Dawn/Dusk, ramps to 1.0 deep into Night timezone.
       * Blueprint drives star particle system or sky sphere star parameter.
       */
      UFUNCTION(BlueprintPure, Category = "DayNight")
      float GetStarIntensity() const;

      /**
       * True during Night timezone in Rimvael kingdom zones.
       * Blueprint shows aurora borealis mesh/particle system.
       */
      UFUNCTION(BlueprintPure, Category = "DayNight")
      bool GetAuroraActive() const;

      /**
       * Desaturation amount [0.0, 1.0] driven by zone Nullrift level.
       * 0.0 = full color (no corruption), 1.0 = fully grey (max corruption).
       * Blueprint post-process volume desaturation = this value.
       * Called independently from GetSunColor() so Blueprint can apply
       * post-process separately from the sky sphere.
       */
      UFUNCTION(BlueprintPure, Category = "DayNight")
      float GetDesaturateMultiplier() const;

      /**
       * Convenience: all visual state packed in one struct for Blueprint.
       * Use if you prefer a single call instead of 6 individual getters.
       */
      UFUNCTION(BlueprintPure, Category = "DayNight")
      void GetFullVisualState(float& OutSunAngle, FLinearColor& OutSunColor,
          float& OutAmbientIntensity, bool& OutMoonVisible,
          float& OutStarIntensity, float& OutDesaturateMultiplier) const;

      /**
       * Call this whenever the party enters a new zone to update the kingdom
       * override and the Nullrift desaturation level.
       * VGoldSinkSystem / VGameEventDispatcher call this via HandleZoneTransitioned.
       */
      UFUNCTION(BlueprintCallable, Category = "DayNight")
      void NotifyZoneChanged(FName NewZoneID);

  private:

      /** Cached current time-of-day [0.0, 1.0] from VTimeSubsystem. */
      float CachedTimeOfDay = 0.25f;  // Dawn default

      /** Cached current timezone for quick enum comparisons. */
      EVTimeZone CachedTimeZone = EVTimeZone::Dawn;

      /** Current zone's kingdom — drives kingdom color overrides. */
      EVKingdom CachedKingdom = EVKingdom::None;

      /** Current zone's Nullrift level [0.0, 1.0] for desaturation. */
      float CachedNullriftLevel = 0.0f;

      /**
       * Delegate handler: called by VTimeSubsystem::OnTimezoneChanged.
       * Updates CachedTimeOfDay and CachedTimeZone.
       */
      UFUNCTION()
      void HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone);

      /**
       * Delegate handler: called by VGameEventDispatcher::OnZoneTransitioned.
       * Updates CachedKingdom and CachedNullriftLevel via NotifyZoneChanged.
       */
      UFUNCTION()
      void HandleZoneTransitioned(FName NewZone, FName PrevZone);

      /**
       * Apply kingdom-specific color override on top of the base time color.
       * Modifies Color in-place. Called inside GetSunColor().
       */
      void ApplyKingdomColorOverride(FLinearColor& Color) const;

      /**
       * Apply Nullrift desaturation to a color. Lerps toward grey.
       * Called inside GetSunColor() after ApplyKingdomColorOverride.
       */
      void ApplyDesaturation(FLinearColor& Color) const;
  };
  ```
- **MIRROR**: SUBSYSTEM_PATTERN, DELEGATE_BINDING_PATTERN
- **IMPORTS**: `"World/VTimeSubsystem.h"`, `"VTypes.h"` (EVKingdom)
- **GOTCHA**: VTimeSubsystem uses `DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTimezoneChanged, EVTimeZone, OldZone, EVTimeZone, NewZone)` — match exactly. `GetSunColor()` MUST apply kingdom override AND desaturation in that order.
- **VALIDATE**: Header compiles clean; all BlueprintPure functions visible in Editor

---

### Task 4: VDayNightVisualDriver.cpp
- **ACTION**: Implement all getters with correct time-of-day math
- **IMPLEMENT**: Key implementations:
  ```cpp
  // GetSunAngle: direct passthrough of time-of-day (already 0=midnight, 0.5=noon)
  float UVDayNightVisualDriver::GetSunAngle() const { return CachedTimeOfDay; }

  // GetSunColor: time-zone lookup table + kingdom override + desaturation
  FLinearColor UVDayNightVisualDriver::GetSunColor() const
  {
      // Base color from current timezone
      FLinearColor BaseColor;
      switch (CachedTimeZone)
      {
          case EVTimeZone::Dawn:  BaseColor = FLinearColor(0.957f, 0.643f, 0.376f); break; // #F4A460
          case EVTimeZone::Day:   BaseColor = FLinearColor(1.0f,   0.980f, 0.941f); break; // #FFFAF0
          case EVTimeZone::Dusk:  BaseColor = FLinearColor(1.0f,   0.388f, 0.278f); break; // #FF6347
          case EVTimeZone::Night: BaseColor = FLinearColor(0.098f, 0.098f, 0.439f); break; // #191970
          default:                BaseColor = FLinearColor::White; break;
      }
      ApplyKingdomColorOverride(BaseColor);
      ApplyDesaturation(BaseColor);
      return BaseColor;
  }

  // GetAmbientIntensity: lerp between Night floor and Noon ceiling by timezone
  float UVDayNightVisualDriver::GetAmbientIntensity() const
  {
      // Noxvael always near-dark
      if (CachedKingdom == EVKingdom::Noxvael) { return 0.05f; }
      switch (CachedTimeZone)
      {
          case EVTimeZone::Night: return ValdruunConstants::DayNightAmbientIntensityNight;
          case EVTimeZone::Day:   return ValdruunConstants::DayNightAmbientIntensityNoon;
          case EVTimeZone::Dawn:  return FMath::Lerp(ValdruunConstants::DayNightAmbientIntensityNight,
                                                     ValdruunConstants::DayNightAmbientIntensityNoon, 0.5f);
          case EVTimeZone::Dusk:  return FMath::Lerp(ValdruunConstants::DayNightAmbientIntensityNight,
                                                     ValdruunConstants::DayNightAmbientIntensityNoon, 0.4f);
          default: return 0.5f;
      }
  }

  // GetMoonVisible / GetStarIntensity: Night-only
  bool UVDayNightVisualDriver::GetMoonVisible() const { return CachedTimeZone == EVTimeZone::Night; }
  float UVDayNightVisualDriver::GetStarIntensity() const
  {
      return (CachedTimeZone == EVTimeZone::Night) ? 1.0f : 0.0f;
  }

  // GetAuroraActive: Night + Rimvael only
  bool UVDayNightVisualDriver::GetAuroraActive() const
  {
      return (CachedTimeZone == EVTimeZone::Night && CachedKingdom == EVKingdom::Rimvael);
  }

  // GetDesaturateMultiplier: direct passthrough of cached Nullrift level
  float UVDayNightVisualDriver::GetDesaturateMultiplier() const { return CachedNullriftLevel; }

  // ApplyKingdomColorOverride
  void UVDayNightVisualDriver::ApplyKingdomColorOverride(FLinearColor& Color) const
  {
      switch (CachedKingdom)
      {
          case EVKingdom::Lumaveth:
              Color = FLinearColor(0.941f, 0.847f, 0.471f); // #F0D878 permanent golden
              break;
          case EVKingdom::Noxvael:
              Color = Color * 0.1f; // near-black
              break;
          case EVKingdom::Embral:
              Color = FLinearColor::LerpUsingHSV(Color,
                  FLinearColor(1.0f, 0.384f, 0.173f), 0.3f); // blend 30% red-orange
              break;
          default: break;
      }
  }
  ```
- **MIRROR**: DELEGATE_BINDING_PATTERN (Deinitialize must unbind)
- **IMPORTS**: `"World/VTimeSubsystem.h"`, `"World/VZoneManager.h"`, `"Core/VGameEventDispatcher.h"`, `"World/VLeyLineSubsystem.h"` (for Nullrift level query)
- **GOTCHA**: `HandleZoneTransitioned` calls `GI->GetSubsystem<UVLeyLineSubsystem>()->GetNullriftLevel(NewZone)` to cache the Nullrift level — need to read VLeyLineSubsystem.h for the correct method name before implementing. Also need to look up `EVKingdom` from VZoneManager's GetCurrentZoneData.
- **VALIDATE**: All Blueprint Pure getters return correct values for Dawn/Day/Dusk/Night timezones

---

### Task 5: VGoldSinkSystem.h
- **ACTION**: Create header defining 4 sink type functions and result enum
- **IMPLEMENT**:
  ```cpp
  // EVGoldSinkResult (defined in header, not VTypes.h — local to this system)
  UENUM(BlueprintType)
  enum class EVGoldSinkResult : uint8
  {
      Success             UMETA(DisplayName = "Success"),
      InsufficientGold    UMETA(DisplayName = "Insufficient Gold"),
      AlreadyCompleted    UMETA(DisplayName = "Already Completed"),
      InvalidAmount       UMETA(DisplayName = "Invalid Amount"),
      SystemNotFound      UMETA(DisplayName = "System Not Found"),
  };
  
  // FVGoldSinkResult USTRUCT for rich Blueprint feedback
  USTRUCT(BlueprintType)
  struct FVGoldSinkResult
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) EVGoldSinkResult Result = EVGoldSinkResult::SystemNotFound;
      UPROPERTY(BlueprintReadOnly) int32 GoldSpent = 0;
      UPROPERTY(BlueprintReadOnly) int32 UMRewarded = 0;
      UPROPERTY(BlueprintReadOnly) int32 StandingGained = 0;
      UPROPERTY(BlueprintReadOnly) FText FeedbackText;  // Blueprint displays this
  };
  ```
  
  Four BlueprintCallable methods:
  - `RestoreLeyBeacon(WorldContext, FName BeaconID) → FVGoldSinkResult`
  - `DonateToTemple(WorldContext, FName CityID, int32 Amount) → FVGoldSinkResult`
  - `ContributeToGrove(WorldContext, int32 Amount) → FVGoldSinkResult`
  - `PurchaseIntelReport(WorldContext, FName ReportID) → FVGoldSinkResult`
  - `IsLeyBeaconRestorable(WorldContext, FName BeaconID) → bool` (not yet unlocked via Waystone)
  - `GetGroveFundingTotal(WorldContext) → int32` (reads DecisionFlag "FaeGroveTotal")
- **MIRROR**: GOLD_SPEND_PATTERN, ABSTRACT_WIDGET_PATTERN (for result struct)
- **IMPORTS**: `"Economy/VCurrencyManager.h"`, `"World/VWaystoneSubsystem.h"`, `"Quests/VCityStanding.h"`
- **GOTCHA**: `RestoreLeyBeacon` calls `VWaystoneSubsystem::UnlockBeacon(BeaconID)` — beacon must NOT already be unlocked (use `IsBeaconUnlocked()` as AlreadyCompleted guard). `DonateToTemple` only accepts exactly 100/500/1000 — check against constants, return InvalidAmount otherwise.
- **VALIDATE**: Header compiles; Blueprint can call all 4 sink functions

---

### Task 6: VGoldSinkSystem.cpp
- **ACTION**: Implement all 4 sink pipelines following GOLD_SPEND_PATTERN
- **IMPLEMENT** (RestoreLeyBeacon pipeline as template for others):
  ```cpp
  FVGoldSinkResult UVGoldSinkSystem::RestoreLeyBeacon(
      const UObject* WorldContextObject, FName BeaconID)
  {
      FVGoldSinkResult Out;
      // 1. Get subsystems
      UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
      UVCurrencyManager* CM = GI ? GI->GetSubsystem<UVCurrencyManager>() : nullptr;
      UVWaystoneSubsystem* WS = GI ? GI->GetSubsystem<UVWaystoneSubsystem>() : nullptr;
      if (!CM || !WS) { Out.Result = EVGoldSinkResult::SystemNotFound; return Out; }
      // 2. Already restored?
      if (WS->IsBeaconUnlocked(BeaconID))
      {
          Out.Result = EVGoldSinkResult::AlreadyCompleted;
          Out.FeedbackText = NSLOCTEXT("GoldSink","AlreadyRestored","Beacon already restored.");
          return Out;
      }
      // 3. Afford check
      if (!CM->CanAfford(ValdruunConstants::GoldSinkLeyBeaconCost))
      {
          Out.Result = EVGoldSinkResult::InsufficientGold;
          Out.FeedbackText = NSLOCTEXT("GoldSink","NeedGold","Not enough gold (500g required).");
          return Out;
      }
      // 4. Spend + reward
      CM->SpendGold(ValdruunConstants::GoldSinkLeyBeaconCost);
      CM->AddUnveiledMarks(ValdruunConstants::GoldSinkLeyBeaconUMReward);
      WS->UnlockBeacon(BeaconID);
      // TODO Blueprint: call VMapRevealManager full reveal for this beacon zone
      Out.Result = EVGoldSinkResult::Success;
      Out.GoldSpent = ValdruunConstants::GoldSinkLeyBeaconCost;
      Out.UMRewarded = ValdruunConstants::GoldSinkLeyBeaconUMReward;
      Out.FeedbackText = NSLOCTEXT("GoldSink","BeaconRestored","Ley beacon restored. The network strengthens.");
      return Out;
  }
  ```
  
  Same 5-step pipeline for DonateToTemple, ContributeToGrove, PurchaseIntelReport.
  
  ContributeToGrove uses `DecisionFlags["FaeGroveTotal"]` via VQuestManager for tracking total funding. At exactly 1000g total, call `VApprovalSystem::ModifyApproval("sylara", 10)` and set flag `"FaeGroveComplete" = 1`.
  
  PurchaseIntelReport sets quest flags: `"Intel_ZoneReport_<ReportID>"`, `"Intel_Archon_<ReportID>"`, `"Intel_Dossier_<ReportID>"` — Blueprint checks these flags to show unlocked content in VZoneThreatData / Bestiary.
- **MIRROR**: GOLD_SPEND_PATTERN
- **IMPORTS**: `"Kismet/GameplayStatics.h"`, all subsystem headers
- **GOTCHA**: `DonateToTemple` large tier (1000g) grants a codex entry — use `VCodexManager::UnlockEntry(FName)` if it has a batch unlock method, or broadcast `VGameEventDispatcher::OnSevenfoldNoteTriggered`-style flag via DecisionFlags and let Blueprint codex manager pick it up. Use the flag approach to avoid VCodexManager dependency.
- **VALIDATE**: All 4 sinks deduct gold, grant rewards, return correct result enums

---

### Task 7: VLoreItemReaderWidget.h
- **ACTION**: Create abstract widget header for multi-page parchment display
- **IMPLEMENT**:
  ```cpp
  // FVLorePageData USTRUCT (defined in this header — only used by this widget)
  USTRUCT(BlueprintType)
  struct FVLorePageData
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FText Title;
      UPROPERTY(BlueprintReadOnly) FText Author;
      UPROPERTY(BlueprintReadOnly) FText Content;    // Current page content
      UPROPERTY(BlueprintReadOnly) int32 CurrentPage = 1;
      UPROPERTY(BlueprintReadOnly) int32 TotalPages = 1;
      UPROPERTY(BlueprintReadOnly) bool bHasPreviousPage = false;
      UPROPERTY(BlueprintReadOnly) bool bHasNextPage = false;
      UPROPERTY(BlueprintReadOnly) FName KingdomTheme; // Blueprint picks parchment texture
  };

  UCLASS(Abstract)
  class VGAME_API UVLoreItemReaderWidget : public UUserWidget
  {
      GENERATED_BODY()
  public:
      // Entry point — call from VInventoryWidget when player interacts with a readable item
      UFUNCTION(BlueprintCallable, Category = "Lore")
      void OpenForItem(FName ItemID, UVItemData* ItemData);

      // Navigation — Blueprint wires left/right buttons to these
      UFUNCTION(BlueprintCallable, Category = "Lore")
      void NavigateNextPage();
      UFUNCTION(BlueprintCallable, Category = "Lore")
      void NavigatePreviousPage();

      // Dismiss — auto-dismiss timer or button press
      UFUNCTION(BlueprintCallable, Category = "Lore")
      void Dismiss();

      // Page progress for Blueprint UI (1-based)
      UFUNCTION(BlueprintPure, Category = "Lore")
      int32 GetCurrentPageNumber() const { return CurrentPageIndex + 1; }
      UFUNCTION(BlueprintPure, Category = "Lore")
      int32 GetTotalPages() const { return CachedTotalPages; }
      UFUNCTION(BlueprintPure, Category = "Lore")
      float GetAutoDismissProgress() const;  // [0,1] countdown — Blueprint countdown bar

      // BlueprintImplementableEvents (all visual work)
      UFUNCTION(BlueprintImplementableEvent, Category = "Lore")
      void OnPageReady(const FVLorePageData& PageData);
      UFUNCTION(BlueprintImplementableEvent, Category = "Lore")
      void OnDismissed();

  protected:
      virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

  private:
      // Build FVLorePageData for the current page index and call OnPageReady
      void RefreshCurrentPage();

      UPROPERTY() TObjectPtr<UVItemData> CachedItemData;
      FName CachedItemID;
      int32 CurrentPageIndex = 0;    // 0-based internal; GetCurrentPageNumber() returns 1-based
      int32 CachedTotalPages = 1;
      bool bIsShowing = false;

      // Auto-dismiss timer (0 = no timer)
      float AutoDismissElapsed = 0.0f;
      bool bAutoDismissActive = false;

      // Once-fire guard: prevent dismiss from firing twice
      bool bDismissFired = false;
  };
  ```
- **MIRROR**: ABSTRACT_WIDGET_PATTERN
- **IMPORTS**: `"Items/VItemData.h"` (for UVItemData read)
- **GOTCHA**: `NativeTick` must guard with `if (!bIsShowing || !bAutoDismissActive) return;` to have zero overhead when idle — same pattern as `VBanterWidget`. `CurrentPageIndex` is 0-based internally; `GetCurrentPageNumber()` returns 1-based for display.
- **VALIDATE**: Widget compiles; BlueprintImplementableEvents visible in Blueprint

---

### Task 8: VLoreItemReaderWidget.cpp
- **ACTION**: Implement page logic and auto-dismiss
- **IMPLEMENT**: Key logic:
  ```cpp
  void UVLoreItemReaderWidget::OpenForItem(FName ItemID, UVItemData* ItemData)
  {
      if (!IsValid(ItemData) || !ItemData->bIsReadable)
      {
          UE_LOG(LogTemp, Warning, TEXT("VLoreItemReaderWidget: item %s is not readable."),
              *ItemID.ToString());
          return;
      }
      CachedItemData = ItemData;
      CachedItemID = ItemID;
      CurrentPageIndex = 0;
      CachedTotalPages = FMath::Max(1, ItemData->PageCount);
      bDismissFired = false;
      bIsShowing = true;
      // Start auto-dismiss timer if configured
      if (ValdruunConstants::LoreItemReaderAutoDismissSeconds > 0.0f)
      {
          bAutoDismissActive = true;
          AutoDismissElapsed = 0.0f;
      }
      RefreshCurrentPage();
  }

  void UVLoreItemReaderWidget::RefreshCurrentPage()
  {
      if (!CachedItemData) { return; }
      FVLorePageData PageData;
      PageData.Title = CachedItemData->ReadableTitle;
      PageData.Author = CachedItemData->ReadableAuthor;
      // Page 0 = ReadableContent; Pages 1+ = AdditionalPages[PageIndex - 1]
      if (CurrentPageIndex == 0) { PageData.Content = CachedItemData->ReadableContent; }
      else if (CachedItemData->AdditionalPages.IsValidIndex(CurrentPageIndex - 1))
      { PageData.Content = CachedItemData->AdditionalPages[CurrentPageIndex - 1]; }
      PageData.CurrentPage = CurrentPageIndex + 1;
      PageData.TotalPages = CachedTotalPages;
      PageData.bHasPreviousPage = (CurrentPageIndex > 0);
      PageData.bHasNextPage = (CurrentPageIndex < CachedTotalPages - 1);
      // Kingdom theme from current zone — VBlueprintQueryLibrary::GetCurrentKingdom()
      PageData.KingdomTheme = FName(*UEnum::GetValueAsString(
          UVBlueprintQueryLibrary::GetCurrentKingdom(this)));
      OnPageReady(PageData);
  }
  ```
- **MIRROR**: ABSTRACT_WIDGET_PATTERN (NativeTick guard)
- **IMPORTS**: `"Core/VBlueprintQueryLibrary.h"` for kingdom theme
- **GOTCHA**: `Dismiss()` must set `bIsShowing = false; bAutoDismissActive = false;` BEFORE calling `OnDismissed()` — same reason as VGameOverWidget bChoiceMade: callback may re-open widget. `bDismissFired` guard prevents double-fire from input + timer simultaneously.
- **VALIDATE**: `OpenForItem` builds correct single-page and multi-page data; `NavigateNextPage` correctly advances index; auto-dismiss fires after 5s

---

### Task 9: VDynamicDifficultyAdjuster.h
- **ACTION**: Create header for invisible WovenPath difficulty cushion
- **IMPLEMENT**:
  ```cpp
  /**
   * UVDynamicDifficultyAdjuster
   *
   * INVISIBLE difficulty cushion for WovenPath players (Phase 81).
   *
   * CRITICAL — NEVER EXPOSE THIS TO THE PLAYER.
   * No UI, no hint, no indicator of any kind. The player must never know this system fired.
   * This is a quality-of-life safety net, not a visible difficulty slider.
   *
   * ONLY activates on EVDifficulty::WovenPath. Returns 1.0 (no change) on
   * Unveiled or Nullborn at all times — no exceptions.
   *
   * MECHANISM
   * ──────────
   * Per encounter, tracks consecutive deaths. At thresholds 3/5/8, reduces enemy
   * HP and ATK by 5%/10%/15% respectively (floor = 0.85). On victory, all state
   * for that encounter resets to 1.0 (full strength) so the system never
   * permanently weakens the game.
   */
  UCLASS()
  class VGAME_API UVDynamicDifficultyAdjuster : public UGameInstanceSubsystem
  {
      GENERATED_BODY()
  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;

      /**
       * Call from the battle manager Blueprint when the party is wiped.
       * EncounterID should be the FName ID of the enemy group or boss name.
       * No-op on Unveiled/Nullborn.
       */
      UFUNCTION(BlueprintCallable, Category = "DDA")
      void OnPlayerDeath(FName EncounterID);

      /**
       * Call from the battle manager when the encounter is won.
       * Resets all death counters and adjustments for this encounter.
       * Also call for NG+ rematches to ensure full strength.
       * No-op on Unveiled/Nullborn.
       */
      UFUNCTION(BlueprintCallable, Category = "DDA")
      void OnEncounterVictory(FName EncounterID);

      /**
       * Returns the current HP/ATK modifier for an encounter.
       * 1.0 = no adjustment, 0.95/0.90/0.85 = active reduction.
       * Battle manager multiplies spawned enemy BaseStats.MaxHP * this value
       * and BaseStats.ATK * this value at encounter start.
       * Returns 1.0 for Unveiled/Nullborn or unknown encounters.
       */
      UFUNCTION(BlueprintPure, Category = "DDA")
      float GetEncounterModifier(FName EncounterID) const;

      /** Returns true if DDA is currently active (WovenPath difficulty). */
      UFUNCTION(BlueprintPure, Category = "DDA")
      bool IsActive() const;

  private:
      /** Per-encounter death counter. Only populated for WovenPath sessions. */
      UPROPERTY()
      TMap<FName, int32> EncounterDeaths;

      /** Per-encounter active modifier. Defaults to 1.0 (no adjustment). */
      UPROPERTY()
      TMap<FName, float> EncounterModifiers;

      /**
       * Compute the modifier that should apply at the given death count.
       * 0–2 deaths: 1.0, 3–4: 0.95, 5–7: 0.90, 8+: 0.85 (floor).
       */
      float ComputeModifier(int32 DeathCount) const;
  };
  ```
- **MIRROR**: SUBSYSTEM_PATTERN
- **IMPORTS**: `"World/VDifficultySubsystem.h"`
- **GOTCHA**: `IsActive()` checks `DiffSys->GetCurrentDifficulty() == EVDifficulty::WovenPath` every call — do NOT cache difficulty at Initialize() time; player can change difficulty at any inn. `OnPlayerDeath` / `OnEncounterVictory` must begin with the WovenPath guard and silently return if not WovenPath.
- **VALIDATE**: `GetEncounterModifier` returns 1.0 for all cases on non-WovenPath; returns 0.85 after 8+ deaths on WovenPath

---

### Task 10: VDynamicDifficultyAdjuster.cpp
- **ACTION**: Implement with strictly per-encounter death tracking
- **IMPLEMENT**:
  ```cpp
  void UVDynamicDifficultyAdjuster::OnPlayerDeath(FName EncounterID)
  {
      if (!IsActive()) { return; }
      // Increment death counter
      int32& Deaths = EncounterDeaths.FindOrAdd(EncounterID, 0);
      Deaths++;
      // Recompute and store modifier
      EncounterModifiers.FindOrAdd(EncounterID, 1.0f) = ComputeModifier(Deaths);
      UE_LOG(LogTemp, VeryVerbose,
          TEXT("DDA: encounter %s — deaths %d, modifier %.2f"),
          *EncounterID.ToString(), Deaths, EncounterModifiers[EncounterID]);
  }

  void UVDynamicDifficultyAdjuster::OnEncounterVictory(FName EncounterID)
  {
      if (!IsActive()) { return; }
      EncounterDeaths.Remove(EncounterID);
      EncounterModifiers.Remove(EncounterID);
  }

  float UVDynamicDifficultyAdjuster::GetEncounterModifier(FName EncounterID) const
  {
      if (!IsActive()) { return 1.0f; }
      const float* Mod = EncounterModifiers.Find(EncounterID);
      return Mod ? *Mod : 1.0f;
  }

  float UVDynamicDifficultyAdjuster::ComputeModifier(int32 DeathCount) const
  {
      if (DeathCount >= ValdruunConstants::DDADeathThreshold3) return ValdruunConstants::DDAModifierTier3;
      if (DeathCount >= ValdruunConstants::DDADeathThreshold2) return ValdruunConstants::DDAModifierTier2;
      if (DeathCount >= ValdruunConstants::DDADeathThreshold1) return ValdruunConstants::DDAModifierTier1;
      return 1.0f;  // No adjustment yet
  }
  ```
- **MIRROR**: None (simple TMap operations)
- **IMPORTS**: `"World/VDifficultySubsystem.h"`, `"Kismet/GameplayStatics.h"`
- **GOTCHA**: Log at VeryVerbose (not Warning) — must never appear in shipping builds' logs where players might inspect them. Remove() on victory is correct — FindOrAdd on next encounter starts fresh.
- **VALIDATE**: 8 deaths on WovenPath → 0.85; victory → 1.0; 8 deaths on Unveiled → always 1.0

---

### Task 11: VColorAccessibilitySystem.h
- **ACTION**: Create centralized element color + shape resolver, replacing scattered color definitions
- **IMPLEMENT**:
  ```cpp
  /**
   * UVColorAccessibilitySystem
   *
   * Central source of truth for element colors and shapes (Phase 81).
   *
   * WHY THIS EXISTS
   * ───────────────
   * Before Phase 81, element colors were hardcoded in VNullShieldVisualComponent
   * as a static function. That function did not respect colorblind mode. Any new
   * UI system added its own color table, creating divergence.
   * This subsystem is the SINGLE call all UI makes. It reads the current colorblind
   * mode from VValdruunGameInstance::GetCurrentSettings() and returns the correct
   * color for the current player's visual needs.
   *
   * SHAPE SYSTEM
   * ─────────────
   * Every element gets a UNIQUE SHAPE in addition to color (per GDD § 13 — Accessibility).
   * This ensures colorblind players can distinguish elements by shape alone.
   * Shapes match EVNullShieldGemShape (already defined in Phase 64):
   *   Ice: Pentagon, Fire: Triangle, Water: Wave, Earth: Square, Air: Circle,
   *   Light: StarEight, Shadow: StarFour, Null: DiamondHollow, None: (dot/none)
   *
   * DAMAGE NUMBER ABBREVIATIONS
   * ─────────────────────────────
   * In colorblind mode, damage numbers show a short element label below the number:
   *   (Ice) (Fire) (H2O) (Erth) (Air) (Lght) (Shdw) (Null) (----) for None
   * Blueprint VDamageNumberWidget reads GetElementAbbreviation() and shows it
   * when IsColorblindModeActive() is true.
   */
  UCLASS()
  class VGAME_API UVColorAccessibilitySystem : public UGameInstanceSubsystem
  {
      GENERATED_BODY()
  public:
      virtual void Initialize(FSubsystemCollectionBase& Collection) override;

      /**
       * THE primary color query for all UI systems.
       * Returns the correct element color for the current colorblind mode.
       * All systems that previously called VNullShieldVisualComponent::GetElementColor()
       * should switch to calling this instead.
       *
       * @param Element  The element type to resolve.
       * @return         FLinearColor appropriate for the current accessibility setting.
       */
      UFUNCTION(BlueprintPure, Category = "Accessibility",
          meta = (WorldContext = "WorldContextObject"))
      FLinearColor GetElementColor(const UObject* WorldContextObject, EVElementType Element) const;

      /**
       * Returns the canonical shape for an element type.
       * Used by VNullShieldVisualComponent and any future gem/shield displays.
       * Same shapes as Phase 64's VNullShieldVisualComponent::GetElementShape() —
       * this is now the authoritative version.
       */
      UFUNCTION(BlueprintPure, Category = "Accessibility")
      static EVNullShieldGemShape GetElementShape(EVElementType Element);

      /**
       * Returns the short abbreviation for damage number display.
       * Only shown when IsColorblindModeActive() returns true.
       * Examples: "Ice", "Fire", "H2O", "Erth", "Air", "Lght", "Shdw", "Null", "----"
       */
      UFUNCTION(BlueprintPure, Category = "Accessibility",
          meta = (WorldContext = "WorldContextObject"))
      FText GetElementAbbreviation(const UObject* WorldContextObject, EVElementType Element) const;

      /**
       * Returns true if any non-None colorblind mode is currently active.
       * Blueprint damage number widget checks this before showing abbreviations.
       */
      UFUNCTION(BlueprintPure, Category = "Accessibility",
          meta = (WorldContext = "WorldContextObject"))
      bool IsColorblindModeActive(const UObject* WorldContextObject) const;

      /**
       * Apply a new colorblind mode. Call this when the player changes the setting.
       * Broadcasts OnColorblindModeChanged so all widgets that cache colors can refresh.
       * VNullShieldVisualComponent::RefreshGemStates() and VCombatAdvisoryWidget
       * should bind to this delegate.
       */
      UFUNCTION(BlueprintCallable, Category = "Accessibility",
          meta = (WorldContext = "WorldContextObject"))
      void ApplyColorblindMode(const UObject* WorldContextObject, EVColorblindMode NewMode);

      /** Broadcast after ApplyColorblindMode() completes. Widgets refresh gem/icon colors. */
      UPROPERTY(BlueprintAssignable, Category = "Accessibility")
      FOnColorblindModeChanged OnColorblindModeChanged;

  private:
      /** Current colorblind mode — cached from settings on Initialize and ApplyColorblindMode. */
      EVColorblindMode CachedMode = EVColorblindMode::None;

      /** Default element color table (EVColorblindMode::None). From Phase 64 VNullShieldVisualComponent. */
      static FLinearColor GetDefaultColor(EVElementType Element);

      /** Protanopia/Deuteranopia-safe color table. Shapes become primary distinguisher. */
      static FLinearColor GetProtanopiaColor(EVElementType Element);

      /** Tritanopia-safe color table. */
      static FLinearColor GetTritanopiaColor(EVElementType Element);
  };

  // Delegate declaration (above class definition)
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnColorblindModeChanged,
      EVColorblindMode, NewMode);
  ```
- **MIRROR**: SUBSYSTEM_PATTERN, BLUEPRINT_PURE_GETTER_PATTERN
- **IMPORTS**: `"VTypes.h"` (EVElementType, EVColorblindMode), `"Combat/VNullShieldVisualComponent.h"` (EVNullShieldGemShape)
- **GOTCHA**: `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam` must appear BEFORE the class definition. `GetElementColor` is a const method but reads VValdruunGameInstance settings via `WorldContextObject` — needs `const UObject*` WorldContext. Static color helper methods are `static` (no instance needed, pure lookup tables).
- **VALIDATE**: `GetElementColor(None)` for Ice returns #A8D4F0; same call with Protanopia mode returns colorblind-safe alternative

---

### Task 12: VColorAccessibilitySystem.cpp
- **ACTION**: Implement color tables and ApplyColorblindMode
- **IMPLEMENT** (color tables):
  ```cpp
  FLinearColor UVColorAccessibilitySystem::GetElementColor(
      const UObject* WorldContextObject, EVElementType Element) const
  {
      // Read cached mode (set on Initialize and ApplyColorblindMode)
      switch (CachedMode)
      {
          case EVColorblindMode::Protanopia:
          case EVColorblindMode::Deuteranopia:
              return GetProtanopiaColor(Element);
          case EVColorblindMode::Tritanopia:
              return GetTritanopiaColor(Element);
          case EVColorblindMode::None:
          default:
              return GetDefaultColor(Element);
      }
  }

  // Default colors — MUST match VNullShieldVisualComponent constants exactly
  FLinearColor UVColorAccessibilitySystem::GetDefaultColor(EVElementType Element)
  {
      switch (Element)
      {
          case EVElementType::Ice:    return FLinearColor(0.659f, 0.831f, 0.941f); // #A8D4F0
          case EVElementType::Fire:   return FLinearColor(0.910f, 0.439f, 0.188f); // #E87030
          case EVElementType::Water:  return FLinearColor(0.188f, 0.565f, 0.659f); // #3090A8
          case EVElementType::Earth:  return FLinearColor(0.565f, 0.376f, 0.188f); // #906030
          case EVElementType::Air:    return FLinearColor(0.847f, 0.910f, 0.941f); // #D8E8F0
          case EVElementType::Light:  return FLinearColor(0.941f, 0.847f, 0.282f); // #F0D848
          case EVElementType::Shadow: return FLinearColor(0.290f, 0.157f, 0.439f); // #4A2870
          case EVElementType::Null:   return FLinearColor(0.894f, 0.878f, 0.878f); // #E4E0E0
          default:                    return FLinearColor::White;
      }
  }

  // Protanopia/Deuteranopia: blue+yellow based, shapes primary
  // (red/green blind — replace red/green with blue/orange/yellow distinctly)
  FLinearColor UVColorAccessibilitySystem::GetProtanopiaColor(EVElementType Element)
  {
      switch (Element)
      {
          case EVElementType::Ice:    return FLinearColor(0.196f, 0.510f, 0.918f); // #3282EA blue
          case EVElementType::Fire:   return FLinearColor(0.933f, 0.647f, 0.059f); // #EEA60F gold-orange
          case EVElementType::Water:  return FLinearColor(0.133f, 0.773f, 0.871f); // #22C5DE cyan
          case EVElementType::Earth:  return FLinearColor(0.549f, 0.451f, 0.196f); // #8C7332 warm tan
          case EVElementType::Air:    return FLinearColor(0.914f, 0.914f, 0.914f); // #E9E9E9 near-white
          case EVElementType::Light:  return FLinearColor(1.0f,   1.0f,   0.0f  ); // #FFFF00 pure yellow
          case EVElementType::Shadow: return FLinearColor(0.255f, 0.106f, 0.553f); // #411B8D purple
          case EVElementType::Null:   return FLinearColor(0.659f, 0.659f, 0.659f); // #A8A8A8 grey
          default:                    return FLinearColor::White;
      }
  }
  ```
  
  Tritanopia safe colors (blue-yellow confusion): use red/pink/orange distinctly:
  Similar table with magenta, cyan, orange palette.
  
  `GetElementAbbreviation` returns NSLOCTEXT abbreviations:
  Ice/"Ice", Fire/"Fire", Water/"H2O", Earth/"Erth", Air/"Air", Light/"Lght", Shadow/"Shdw", Null/"Null", None/"----"
  
  `ApplyColorblindMode` stores new mode in `CachedMode`, broadcasts delegate:
  ```cpp
  CachedMode = NewMode;
  OnColorblindModeChanged.Broadcast(NewMode);
  ```
- **MIRROR**: None (pure data tables)
- **IMPORTS**: `"VTypes.h"`, `"VValdruunGameInstance.h"` (or equivalent for reading settings)
- **GOTCHA**: Default colors MUST exactly match Phase 64's `VNullShieldVisualComponent::GetElementColor()` — copy the hex values from the Phase 64 notes. `Initialize()` reads the current colorblind mode from saved settings so the state is correct from the first frame.
- **VALIDATE**: Default mode colors match Phase 64 hex values; `ApplyColorblindMode(Protanopia)` changes Ice color away from #A8D4F0

---

## Testing Strategy

### Unit Tests
| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| VDayNightVisualDriver | GetSunColor() when CachedTimeZone=Night | #191970 color | No |
| VDayNightVisualDriver | GetSunColor() when Kingdom=Lumaveth | #F0D878 (override) | Yes |
| VDayNightVisualDriver | GetDesaturateMultiplier() when Nullrift=0 | 0.0f | No |
| VGoldSinkSystem | RestoreLeyBeacon already unlocked | AlreadyCompleted result | Yes |
| VGoldSinkSystem | DonateToTemple with 300g (invalid) | InvalidAmount result | Yes |
| VGoldSinkSystem | DonateToTemple 1000g insufficient gold | InsufficientGold | Yes |
| VLoreItemReaderWidget | OpenForItem with non-readable item | logs Warning, no crash | Yes |
| VLoreItemReaderWidget | NavigateNextPage at last page | page unchanged (guard) | Yes |
| VDynamicDifficultyAdjuster | GetEncounterModifier on Unveiled | 1.0f always | Yes |
| VDynamicDifficultyAdjuster | 8 WovenPath deaths → modifier | 0.85f | No |
| VDynamicDifficultyAdjuster | Victory after 8 deaths → modifier | 1.0f (reset) | No |
| VColorAccessibilitySystem | GetElementColor(Ice, None) | #A8D4F0 | No |
| VColorAccessibilitySystem | GetElementColor(Ice, Protanopia) | Different from default | Yes |

### Edge Cases Checklist
- [x] Lore item with PageCount=1 and empty AdditionalPages — NavigateNextPage no-op
- [x] Lore item opened while another is open (bIsShowing guard)
- [x] Gold sink with 0 gold balance (CanAfford guard)
- [x] Ley beacon already in WaystoneSubsystem (AlreadyCompleted guard)
- [x] DDA on NG+ rematch (OnEncounterVictory resets counters)
- [x] Colorblind mode None (GetDefaultColor path)
- [x] DayNight with no zone set (CachedKingdom = EVKingdom::None — no override)

---

## Validation Commands

### Static Analysis
```bash
# No build system available in design phase; validate via UE5 editor compilation
# Expected: zero compilation errors, zero unresolved symbols
```

### Unit Tests
Not applicable (no GoogleTest in UE5 C++ project — validation via editor PIE and Blueprint testing)

### Build Verification
```bash
# After implementation: confirm via UE5 editor Build button (or via terminal UnrealBuildTool)
# Expected: 0 errors, 0 warnings on new files
```

### Manual Validation
- [ ] Add a readable Lore item to inventory, interact → parchment reader appears with correct text
- [ ] Navigate pages → Current/Total page numbers update correctly
- [ ] Gold sink: pay 500g at a Seraphveil beacon → beacon unlocks on world map, 50 UM awarded
- [ ] DDA: die 3 times on same WovenPath encounter → battle manager reads 0.95 modifier
- [ ] DDA: die 8 times → 0.85; win → 1.0 reset
- [ ] Set colorblind mode to Protanopia → null shield gems change color; Ice gem ≠ #A8D4F0
- [ ] Sky sphere Blueprint: bind GetSunAngle() in tick → directional light rotates with game time

---

## Acceptance Criteria
- [ ] All 12 tasks completed
- [ ] VDayNightVisualDriver exposes all 7 BlueprintPure getters with correct logic
- [ ] VGoldSinkSystem implements all 4 sinks with CanAfford guards and FVGoldSinkResult returns
- [ ] VItemData.h has 6 new readable fields under a Phase 81 comment block
- [ ] VLoreItemReaderWidget opens readable items, navigates pages, auto-dismisses
- [ ] VDynamicDifficultyAdjuster silently activates only on WovenPath, resets on victory
- [ ] VColorAccessibilitySystem centralizes all element color queries with colorblind palette tables
- [ ] VGameConstants.h has full Phase 81 constants block
- [ ] No magic numbers anywhere in new files
- [ ] Every function has a comment explaining what it does and why

## Completion Checklist
- [ ] All new .h files follow VGame prefix + UCLASS/UPROPERTY/UFUNCTION macros
- [ ] All new subsystems call Super::Initialize()/Super::Deinitialize()
- [ ] All delegates bound in Initialize are unbound in Deinitialize
- [ ] VItemData.h edit uses `EditCondition` meta to hide lore fields on non-Lore items
- [ ] VColorAccessibilitySystem default color table exactly matches Phase 64 hex values
- [ ] VDynamicDifficultyAdjuster logs at VeryVerbose only (invisible in shipping)
- [ ] Gold sink functions all follow the 5-step guard→spend→reward→flag→result pipeline
- [ ] No hardcoded values — all costs/rewards reference ValdruunConstants
- [ ] New files added to the CLAUDE.md "DO NOT RECREATE" section after implementation

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VLeyLineSubsystem::GetNullriftLevel() method name differs | Medium | VDayNightVisualDriver doesn't compile | Read VLeyLineSubsystem.h before implementing Task 4 |
| EVKingdom enum values — Lumaveth/Noxvael/Embral/Rimvael might have different spelling | Low | Kingdom override switch falls to default | Read VTypes.h EVKingdom enum before Task 4 |
| VValdruunGameInstance settings access pattern unknown | Medium | VColorAccessibilitySystem can't read current mode | Read VValdruunGameInstance.h in Task 11; fallback: read EVColorblindMode from DecisionFlags |
| VApprovalSystem::ModifyApproval signature differs | Low | FaeGrove Sylara reward won't compile | Grep for ModifyApproval before Task 6 |
| VCodexManager::UnlockEntry not available | Medium | Temple large donation codex reward blocked | Use DecisionFlag "CodexEntry_TempleXXX" as fallback; Blueprint reads and unlocks |

## Notes
- VDynamicDifficultyAdjuster is placed in `World/` per existing subsystem organization (spec says `UI/` but that directory is for widgets only — subsystems belong in `World/` or `Core/`).
- VColorAccessibilitySystem is placed in `World/` for the same reason.
- VGoldSinkSystem is a `UGameInstanceSubsystem` despite being in `World/` — it survives zone transitions since gold state is global.
- The spec mentions "Fettlewick trade-ins (already in VTradeWidget)" as the 5th gold sink — no C++ work needed there.
- VDayNightVisualDriver does NOT tick — it caches values on delegate callbacks and Blueprint reads via BlueprintPure getters each frame. This is more efficient than a subsystem tick.
