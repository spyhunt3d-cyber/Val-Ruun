# Plan: Phase 79 — Underwater Movement & Tidestone System

## Summary
Add the underwater traversal system to Valdruun, gating access with a Tidestone Amulet (craftable item or Tidesoul/full-Maren racial bypass). Two new components handle zone-side detection and character-side movement state, with companions able to follow only when eligible. Underwater combat receives elemental modifiers separate from weather.

## User Story
As a player exploring the Maren kingdom and Thymerel, I want to enter underwater zones when I have a Tidestone Amulet equipped (or am Tidesoul/full-Maren), so that previously inaccessible areas of the world open up and underwater combat feels mechanically distinct.

## Problem → Solution
No water entry system exists → Water arch actors trigger eligibility checks; eligible players enter swim state with speed adjustments and combat element modifiers; ineligible players see a one-time Tidegate hint.

## Metadata
- **Complexity**: Large
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt`
- **PRD Phase**: Phase 79 — Underwater Movement & Tidestone System
- **Estimated Files**: 10 files changed (3 new, 7 modified)

---

## UX Design

### Before
```
┌────────────────────────────────────┐
│  Player reaches water arch         │
│  [Nothing happens — no entry]      │
│  Thymerel inaccessible             │
└────────────────────────────────────┘
```

### After
```
┌────────────────────────────────────────────────────┐
│  Player reaches water arch                         │
│  [Has Tidestone/Tidesoul/Maren]                    │
│    → "Enter Water" prompt                          │
│    → Swim state, post-process, 80% speed           │
│    → Companions follow (eligibility checked)       │
│  [No eligibility]                                  │
│    → One-time: "A Tidestone Amulet would help.     │
│      Available in Tidegate."                       │
│    → Subsequent: "You need a Tidestone Amulet"     │
└────────────────────────────────────────────────────┘
```

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Water arch actor | Not interactable | IVInteractable prompt | One-time hint if ineligible |
| Protagonist movement | Always walk/run | 80% speed underwater | Tidesoul: 100%, Maren: 110% |
| Companion follow | Always follow | Eligibility-gated | Tidesoul protag = all follow |
| Combat (underwater zone) | No modifiers | Fire -40% / Water +30% / etc. | Zone-level flag, not weather |
| Seriva Thal | Standard stats | +15% all stats, no movement penalty | Hardcoded companion ID |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 (critical) | `Valdruun/Source/VGame/Interaction/IVInteractable.h` | all | Exact interface contract for water arch |
| P0 (critical) | `Valdruun/Source/VGame/Characters/VHalfRaceComponent.h` | 80–200 | GetSecondaryRace(), GetPrimaryRace() API |
| P0 (critical) | `Valdruun/Source/VGame/Items/VEquipmentComponent.h` | all | Accessory slot query API |
| P0 (critical) | `Valdruun/Source/VGame/VGameConstants.h` | Phase 60 block | WalkSpeedThreshold, RunSpeedThreshold |
| P1 (important) | `Valdruun/Source/VGame/World/VZoneData.h` | all | What fields exist; add 4 new ones here |
| P1 (important) | `Valdruun/Source/VGame/Characters/VAnimationStateComponent.h` | all | bIsUnderwater field, UpdateFromCharacter() |
| P1 (important) | `Valdruun/Source/VGame/Core/VGameEventDispatcher.h` | all | bIsUnderwater field; must set this |
| P1 (important) | `Valdruun/Source/VGame/Companions/VCompanionManager.h` | all | GetActiveParty() for companion eligibility |
| P2 (reference) | `Valdruun/Source/VGame/Interaction/VChestInteractable.h` | all | Pattern for IVInteractable implementor |
| P2 (reference) | `Valdruun/Source/VGame/World/VAmbientAudioManager.h` | all | GameInstanceSubsystem + world actor pattern |
| P2 (reference) | `Valdruun/Source/VGame/Characters/VHalfRaceComponent.cpp` | all | How passives are checked (guard pattern) |

## External Documentation
| Topic | Source | Key Takeaway |
|---|---|---|
| Tidesoul & Maren | `docs/game-bible/valdruun_complete_game_bible.md` | Maren kingdom lore + Thymerel zone details |
| Underwater zones | Phase guide `valdruun_phases_70_to_85.txt` §79 | thymerel_approach, thymerel_city, sunken_wound_approach, sunken_wound_arena IDs |

---

## Patterns to Mirror

### ACTOR_COMPONENT_BEGINPLAY
```cpp
// SOURCE: Valdruun/Source/VGame/Characters/VHalfRaceComponent.cpp:BeginPlay
void UVHalfRaceComponent::BeginPlay()
{
    Super::BeginPlay();
    if (!bInitialized)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VHalfRaceComponent: Initialize() was not called on %s before BeginPlay."),
            *GetOwner()->GetName());
    }
}
```

### INTERACTABLE_IMPLEMENTATION
```cpp
// SOURCE: Valdruun/Source/VGame/Interaction/IVInteractable.h:57-101
// Pattern for all water arch interaction:
class VGAME_API AMyInteractable : public AActor, public IVInteractable
{
    virtual void Interact_Implementation(AVValdruunPlayerController* Interactor) override;
    virtual FText GetInteractPromptText_Implementation() const override;
    virtual bool CanInteract_Implementation(AVValdruunPlayerController* Interactor) const override;
};
// CanInteract → returns false when NOT eligible but ALSO not showing prompt
// (VInteractionComponent checks CanInteract before showing prompt)
// So: always return true — use Interact_Implementation to gate eligibility
// and fire the one-time hint rather than hiding the prompt entirely
```

### UFUNCTION_BLUEPRINTNATIVEEVENT
```cpp
// SOURCE: Valdruun/Source/VGame/Interaction/IVInteractable.h:75-101
// BlueprintNativeEvent — C++ implementors use _Implementation suffix
UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
void Interact(AVValdruunPlayerController* Interactor);
// In cpp: void AMyActor::Interact_Implementation(AVValdruunPlayerController* Interactor) { ... }
```

### UOBJECT_SUBSYSTEM_GET
```cpp
// SOURCE: Valdruun/Source/VGame/World/VAmbientAudioManager.cpp (pattern)
// Access any GameInstanceSubsystem from a component:
UGameInstance* GI = GetWorld()->GetGameInstance();
UVGameEventDispatcher* Dispatcher = GI->GetSubsystem<UVGameEventDispatcher>();
```

### ZONE_DATA_FIELD_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/World/VZoneData.h:114-130
// Existing Phase 76 field addition (follow same comment style):
/**
 * The default weather type when the player first enters this zone.
 * VZoneManager calls VWeatherSystem::SetZoneWeather(ZoneID, DefaultWeather)
 */
UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Environment")
EVWeatherType DefaultWeather = EVWeatherType::Clear;
// Phase 79: add bIsUnderwater etc. in a "// Phase 79" block, same category style
```

### HALF_RACE_QUERY_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Characters/VHalfRaceComponent.h:158-200
// Non-stat passive query pattern — read at the moment of decision:
UFUNCTION(BlueprintPure, Category = "Racial Passives")
float GetDodgeChanceBonus() const;  // returns 0.0 if not active
// Phase 79 new queries follow this exact pattern:
// IsTidesoulActive() — true if IsSecondaryPassiveActive() && GetSecondaryRace() == Tidesoul
// IsFullMarenRace() — true if GetPrimaryRace() == EVRaceType::Maren (no secondary check)
```

### LOGGING_PATTERN
```cpp
// SOURCE: VHalfRaceComponent.cpp / VAmbientAudioManager.cpp
// Warnings for bad state, Log for normal operations:
UE_LOG(LogTemp, Warning, TEXT("VUnderwaterMovementComponent: Tried to enter water without eligibility on %s."), *GetOwner()->GetName());
UE_LOG(LogTemp, Log, TEXT("VUnderwaterMovementComponent: %s entered underwater state."), *GetOwner()->GetName());
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Valdruun/Source/VGame/World/VUnderwaterZoneComponent.h` | CREATE | Zone-side trigger + config; implements IVInteractable for water arch |
| `Valdruun/Source/VGame/World/VUnderwaterZoneComponent.cpp` | CREATE | Overlap exit detection, eligibility dispatch, hint state |
| `Valdruun/Source/VGame/World/VUnderwaterMovementComponent.h` | CREATE | Character-side eligibility + swim state management |
| `Valdruun/Source/VGame/World/VUnderwaterMovementComponent.cpp` | CREATE | OnEnterUnderwater, OnExitUnderwater, speed modifier |
| `Valdruun/Source/VGame/Items/VTidestoneData.h` | CREATE | UDataAsset for Tidestone Amulet capability flags |
| `Valdruun/Source/VGame/World/VZoneData.h` | UPDATE | Add 4 underwater fields in Phase 79 block |
| `Valdruun/Source/VGame/Characters/VProtagonist.h/.cpp` | UPDATE | Add VUnderwaterMovementComponent + companion protection logic |
| `Valdruun/Source/VGame/Characters/VCompanion.h/.cpp` | UPDATE | Add VUnderwaterMovementComponent |
| `Valdruun/Source/VGame/Characters/VHalfRaceComponent.h` | UPDATE | Add IsTidesoulActive() + IsFullMarenRace() queries |
| `Valdruun/Source/VGame/Items/VEquipmentComponent.h` | UPDATE | Add HasTidestoneEquipped() query |
| `Valdruun/Source/VGame/VGameConstants.h` | UPDATE | Underwater speed + combat modifier constants |

## NOT Building
- Air supply / breath timer — explicitly excluded by design decision: "No air supply timer"
- Fully scripted underwater camera system — Blueprint handles post-process via BlueprintImplementableEvent
- Seriva Thal's stat bonus in VDamageCalculator — companion-specific bonus applied via VBuffStackManager BlueprintCallable; C++ only identifies Seriva via companion ID check
- Weather system integration — underwater combat modifiers are zone flags, NOT weather modifiers
- Tidestone crafting recipe — VCraftingSystem data; content team fills DataTable; only VTidestoneData.h struct is C++
- Companion wait-at-surface behavior — Blueprint handles idle animation; C++ fires delegate only
- VAnimationStateComponent changes — swim states and bIsUnderwater already exist from Phase 60; no re-implementation

---

## Step-by-Step Tasks

### Task 1: Add VGameConstants.h constants (Phase 79 block)
- **ACTION**: Open VGameConstants.h, add a `// Phase 79 — Underwater Movement` block
- **IMPLEMENT**: Add these constants inside the `ValdruunConstants` namespace:
  ```cpp
  // Phase 79 — Underwater Movement & Tidestone System
  // Speed multipliers applied by VUnderwaterMovementComponent
  constexpr float UnderwaterMovementSpeedMultiplier     = 0.80f;  // standard (Tidestone)
  constexpr float UnderwaterMovementSpeedTidesoul       = 1.00f;  // Tidesoul: no penalty
  constexpr float UnderwaterMovementSpeedMaren          = 1.10f;  // Full Maren: bonus
  // Combat modifiers (applied per damage element in underwater zone, additive)
  constexpr float UnderwaterFireDamageModifier          = -0.40f; // Fire -40%
  constexpr float UnderwaterWaterDamageModifier         =  0.30f; // Water +30%
  constexpr float UnderwaterIceDamageModifier           = -0.20f; // Ice -20%
  constexpr float UnderwaterAirDamageModifier           =  0.20f; // Air +20%
  // Seriva Thal companion ID for special underwater bonus
  // (Fluid Body: +15% all stats, no movement penalty)
  // Note: Seriva's stat bonus is applied via Blueprint + VBuffStackManager
  // C++ uses this constant only for the movement-speed exception check
  constexpr float UnderwaterSerivaBonusStatMultiplier   = 0.15f;
  // Hint display: player has seen the "go to Tidegate" message
  // Stored as DecisionFlag "UnderwaterHintShown" (1 = shown)
  ```
- **MIRROR**: Zone in on the Phase 76 block as the style reference — same comment density, same constexpr float pattern
- **IMPORTS**: None — it's a header-only constants file
- **GOTCHA**: No magic numbers anywhere else. All underwater modifiers reference these constants. Never put `0.80f` inline in a .cpp.
- **VALIDATE**: Grep for any `0.80f` / `0.30f` in World/ and VUnderwaterMovementComponent.cpp — should be zero hits

### Task 2: Add VHalfRaceComponent.h convenience queries
- **ACTION**: Open VHalfRaceComponent.h; in the "PASSIVE QUERIES" section, add two new BlueprintPure functions after `IsSecondaryPassiveActive()`
- **IMPLEMENT**: 
  ```cpp
  /**
   * Returns true if the Tidesoul secondary passive is currently active.
   * True only when IsSecondaryPassiveActive() == true AND
   * GetSecondaryRace() == EVHalfRaceType::Tidesoul.
   *
   * VUnderwaterMovementComponent reads this for eligibility.
   * Tidesoul also extends underwater protection to all party members.
   */
  UFUNCTION(BlueprintPure, Category = "Racial Passives")
  bool IsTidesoulActive() const;

  /**
   * Returns true if the protagonist's PRIMARY race is full Maren.
   * Full Maren protagonists can enter underwater zones without a Tidestone.
   * Movement speed underwater is 110% (UnderwaterMovementSpeedMaren).
   *
   * Does NOT require Level 15 or ActivateSecondaryPassive() — it is a
   * primary race check only.
   */
  UFUNCTION(BlueprintPure, Category = "Racial Passives")
  bool IsFullMarenRace() const;
  ```
- **IMPLEMENT (cpp)**: In VHalfRaceComponent.cpp, add implementations:
  ```cpp
  bool UVHalfRaceComponent::IsTidesoulActive() const
  {
      // Secondary passive must be active (Lv15+) AND the half-race must be Tidesoul.
      return IsSecondaryPassiveActive() && (SecondaryRace == EVHalfRaceType::Tidesoul);
  }

  bool UVHalfRaceComponent::IsFullMarenRace() const
  {
      // Primary race check only — no level gate.
      return IsInitialized() && (PrimaryRace == EVRaceType::Maren);
  }
  ```
- **MIRROR**: GetDodgeChanceBonus() pattern — short, null-safe, returns false/0.0 when inactive
- **IMPORTS**: None needed — EVHalfRaceType and EVRaceType already in scope via VTypes.h
- **GOTCHA**: `SecondaryRace` and `PrimaryRace` are private fields. These methods live in the same class — direct field access is fine. Callers outside the class use only the public query functions.
- **VALIDATE**: Grep `IsTidesoulActive` and `IsFullMarenRace` — should find declaration + definition; no other hits (first uses will be in VUnderwaterMovementComponent.cpp)

### Task 3: Add VEquipmentComponent.h HasTidestoneEquipped() query
- **ACTION**: Open VEquipmentComponent.h; add a new BlueprintPure query in the query section
- **IMPLEMENT**:
  ```cpp
  /**
   * Returns true if the Tidestone Amulet (ItemID "item_tidestone_amulet")
   * is currently equipped in the Accessory slot.
   *
   * VUnderwaterMovementComponent reads this for eligibility.
   * Checks both the legacy VItemData path and the VArmorData path for the
   * accessory slot — forward-compatible with Phase 77 dual-path storage.
   *
   * @return True if Tidestone Amulet is the equipped accessory.
   */
  UFUNCTION(BlueprintPure, Category = "Equipment")
  bool HasTidestoneEquipped() const;
  ```
- **IMPLEMENT (cpp)**:
  ```cpp
  bool UVEquipmentComponent::HasTidestoneEquipped() const
  {
      // Check legacy VItemData path (Phase 58 Equip() path)
      if (IsValid(Armor))  // Accessory uses this field name — check VEquipmentComponent
      {
          if (Armor->ItemID == FName("item_tidestone_amulet")) return true;
      }
      // Check VArmorData path (Phase 77 EquipArmor() path)
      const TObjectPtr<UVArmorData>* ArmorDataPtr = EquippedArmorData.Find(
          static_cast<uint8>(EVEquipmentSlot::Accessory));
      if (ArmorDataPtr && IsValid(*ArmorDataPtr))
      {
          // VArmorData::ItemID field check
          if ((*ArmorDataPtr)->ItemID == FName("item_tidestone_amulet")) return true;
      }
      return false;
  }
  ```
- **MIRROR**: Phase 77 dual-path pattern from VEquipmentComponent — check both legacy `Armor`/`Accessory` pointer and `EquippedArmorData` TMap
- **IMPORTS**: `#include "Items/VArmorData.h"` in the .cpp (NOT the .h — forward declare only)
- **GOTCHA**: Read VEquipmentComponent.h carefully before implementing — the accessory legacy field might be named `Accessory` not `Armor`. Match the exact field name from the file. The FName `"item_tidestone_amulet"` must match the exact ItemID in VAllItemsData.h (tell Brenden to verify this string matches).
- **VALIDATE**: HasTidestoneEquipped() is a pure function — compiles and returns false when no accessory is equipped. Test manually in PIE by equipping a Tidestone item.

### Task 4: Create VTidestoneData.h
- **ACTION**: Create new header-only UDataAsset file
- **IMPLEMENT**:
  ```cpp
  #pragma once

  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VTidestoneData.generated.h"

  /**
   * UVTidestoneData
   *
   * Data asset for the Tidestone Amulet — the item that grants underwater
   * movement ability to non-aquatic protagonist builds.
   *
   * Create one asset: DA_Item_TidestoneAmulet
   * ItemID must match VAllItemsData.h entry: "item_tidestone_amulet"
   *
   * All values here can be tuned by Brenden in the editor.
   * C++ reads these at runtime via VUnderwaterMovementComponent.
   *
   * GDD reference: Phase 79 — Tidestone Amulet
   */
  UCLASS(BlueprintType)
  class VGAME_API UVTidestoneData : public UDataAsset
  {
      GENERATED_BODY()

  public:
      /** The item ID matching VAllItemsData.h. Must be "item_tidestone_amulet". */
      UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tidestone")
      FName ItemID = FName("item_tidestone_amulet");

      /**
       * Movement speed multiplier while underwater with this item equipped.
       * Default is UnderwaterMovementSpeedMultiplier (0.80 = 80% of standard speed).
       * Tidesoul and Maren overrides are racial passives — they ignore this value.
       */
      UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tidestone",
          meta = (ClampMin = "0.1", ClampMax = "1.5"))
      float UnderwaterSpeedMultiplier = 0.80f;

      /**
       * If true, this Tidestone also extends underwater protection to all
       * active party companions (as if the protagonist were Tidesoul).
       * Default false — standard Tidestone only protects the protagonist.
       * The enhanced Blessed Tidestone (post-game item) sets this to true.
       */
      UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tidestone")
      bool bExtendsToCompanions = false;
  };
  ```
- **MIRROR**: VZoneAmbientData.h / VBossSkillPhaseData.h — header-only UPrimaryDataAsset pattern; minimal constructor; all EditDefaultsOnly
- **GOTCHA**: Use `UDataAsset` not `UPrimaryDataAsset` — Tidestone doesn't need Asset Manager FPrimaryAssetId. VZoneAmbientData uses UPrimaryDataAsset specifically for streaming; Tidestone is always loaded as part of VEquipmentComponent.
- **VALIDATE**: File compiles. DA_Item_TidestoneAmulet can be created in editor from this class.

### Task 5: Update VZoneData.h — add underwater fields
- **ACTION**: Open VZoneData.h, add a `// Phase 79` section after the Phase 76 AmbientData block
- **IMPLEMENT**: Add these fields to the Environment section:
  ```cpp
  // ─────────────────────────────────────────────────────────────────────
  // UNDERWATER PROPERTIES (Phase 79)
  // ─────────────────────────────────────────────────────────────────────

  /**
   * True if this zone is a fully underwater environment.
   * VUnderwaterZoneComponent reads this on Begin Overlap to determine
   * whether entering the trigger boundary starts underwater movement.
   * False for surface zones — VUnderwaterZoneComponent still handles
   * the water arch entry point, but the zone itself is not "under water".
   */
  UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Underwater")
  bool bIsUnderwater = false;

  /**
   * Visibility range in centimeters for underwater rendering effects.
   * Blueprint post-process volume reads this on zone entry to set fog density.
   * 0.0 = no visibility limit (thymerel_city dome interior).
   * Typical murky water: 500.0 – 1500.0 cm.
   */
  UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Underwater",
      meta = (EditCondition = "bIsUnderwater"))
  float UnderwaterVisibilityRange = 1000.0f;

  /**
   * Direction and magnitude of the underwater current for this zone.
   * Blueprint applies this as a persistent push force on the protagonist
   * during swim movement. FVector::ZeroVector = no current.
   * sunken_wound_approach uses a strong forward current toward the gate.
   */
  UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Underwater",
      meta = (EditCondition = "bIsUnderwater"))
  FVector UnderwaterCurrentDirection = FVector::ZeroVector;

  /**
   * How strongly bioluminescent organisms glow in this zone (0.0–1.0).
   * Blueprint reads this to modulate emissive particle intensity.
   * 0.0 = none (sunken_wound_arena — Null killed all light).
   * 1.0 = full glow (thymerel_city, tamed sea-life).
   */
  UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Underwater",
      meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bIsUnderwater"))
  float BioluminescenceLevel = 0.5f;
  ```
- **MIRROR**: Phase 76 AmbientData field style — forward declaration, EditCondition meta, clear comment block with phase tag
- **GOTCHA**: No new includes needed — FVector is already available. Use `meta = (EditCondition = "bIsUnderwater")` on the 3 dependent fields so the editor hides them for non-underwater zones.
- **VALIDATE**: VZoneData.h compiles. DA_Zone_thymerel_approach and others can set bIsUnderwater = true and see the other fields appear.

### Task 6: Create VUnderwaterMovementComponent.h / .cpp
- **ACTION**: Create both files in `Valdruun/Source/VGame/World/`
- **IMPLEMENT (header)**:
  ```cpp
  #pragma once

  #include "CoreMinimal.h"
  #include "Components/ActorComponent.h"
  #include "VTypes.h"
  #include "VUnderwaterMovementComponent.generated.h"

  // Forward declarations — full headers in .cpp
  class UVHalfRaceComponent;
  class UVEquipmentComponent;
  class UVGameEventDispatcher;
  class UVAnimationStateComponent;

  // Fires when this character enters or exits underwater state.
  // Blueprint binds to trigger post-process effects and camera transition.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUnderwaterStateChanged,
      bool, bIsNowUnderwater);

  /**
   * UVUnderwaterMovementComponent
   *
   * Manages the underwater movement state for a single character
   * (AVProtagonist or AVCompanion). Handles eligibility checking,
   * movement speed modification, and animation state notification.
   *
   * ELIGIBILITY (GDD Phase 79)
   * ───────────────────────────
   * A character can enter underwater zones if ANY of:
   *   1. VEquipmentComponent has Tidestone Amulet in accessory slot
   *   2. VHalfRaceComponent::IsTidesoulActive() (Tidesoul secondary passive)
   *   3. VHalfRaceComponent::IsFullMarenRace() (full Maren primary race)
   *   4. bForcedEligible = true (set by protagonist's Tidesoul protection bubble)
   *
   * MOVEMENT SPEED (GDD Phase 79)
   * ──────────────────────────────
   * When underwater, the character's MaxWalkSpeed is scaled:
   *   Tidestone / forced:       80% (UnderwaterMovementSpeedMultiplier)
   *   Tidesoul secondary race: 100% (UnderwaterMovementSpeedTidesoul)
   *   Full Maren primary race: 110% (UnderwaterMovementSpeedMaren)
   *   Seriva Thal (companion):  no movement penalty (reads CompanionID)
   *
   * Attach to AVProtagonist and every AVCompanion.
   * GDD reference: Phase 79 — Underwater Movement & Tidestone
   */
  UCLASS(ClassGroup = "World", meta = (BlueprintSpawnableComponent))
  class VGAME_API UVUnderwaterMovementComponent : public UActorComponent
  {
      GENERATED_BODY()

  public:
      UVUnderwaterMovementComponent();

  protected:
      virtual void BeginPlay() override;
      virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

  public:

      // ─────────────────────────────────────────────────────────────────
      // CONFIGURATION
      // ─────────────────────────────────────────────────────────────────

      /**
       * The companion ID used to identify Seriva Thal for the no-penalty rule.
       * Seriva always follows underwater and has no movement speed penalty.
       * Matches the CompanionID in VAllNPCsData / VCompanionManager.
       * Do NOT hardcode "Seriva" — use this designer-settable field.
       */
      UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Underwater")
      FName SerivaThalCompanionID = FName("seriva_thal");

      // ─────────────────────────────────────────────────────────────────
      // RUNTIME STATE (BlueprintReadOnly)
      // ─────────────────────────────────────────────────────────────────

      /**
       * True when this character is currently in underwater movement state.
       * Blueprint reads this to drive post-process and UI state.
       */
      UPROPERTY(BlueprintReadOnly, Category = "Underwater")
      bool bIsUnderwater = false;

      /**
       * Set by the protagonist's Tidesoul bubble check:
       * if the protagonist is Tidesoul, all companions get bForcedEligible = true.
       * Set by AVProtagonist::UpdateCompanionUnderwaterEligibility().
       */
      UPROPERTY(BlueprintReadOnly, Category = "Underwater")
      bool bForcedEligible = false;

      // ─────────────────────────────────────────────────────────────────
      // ELIGIBILITY
      // ─────────────────────────────────────────────────────────────────

      /**
       * Returns true if this character is eligible to enter an underwater zone.
       * Checks: Tidestone equipped OR Tidesoul active OR full Maren OR bForcedEligible.
       * Always returns true for Seriva Thal (SerivaThalCompanionID match).
       *
       * @return True if the character may enter underwater areas.
       */
      UFUNCTION(BlueprintPure, Category = "Underwater")
      bool CheckUnderwaterEligibility() const;

      /**
       * Returns the movement speed multiplier to apply when underwater.
       * Reads racial passives and companion ID for the correct value.
       * Returns 0.0 if not eligible (should never be called in that case).
       *
       * @return Speed multiplier (0.8, 1.0, or 1.1).
       */
      UFUNCTION(BlueprintPure, Category = "Underwater")
      float GetUnderwaterSpeedMultiplier() const;

      // ─────────────────────────────────────────────────────────────────
      // STATE TRANSITIONS
      // ─────────────────────────────────────────────────────────────────

      /**
       * Called by VUnderwaterZoneComponent when the character is entering water.
       * Eligibility must already be confirmed by the caller.
       * Sets bIsUnderwater, modifies MaxWalkSpeed, notifies VGameEventDispatcher,
       * and broadcasts OnUnderwaterStateChanged.
       *
       * Does nothing if bIsUnderwater is already true (redundancy guard).
       */
      UFUNCTION(BlueprintCallable, Category = "Underwater")
      void OnEnterUnderwater();

      /**
       * Called by VUnderwaterZoneComponent when the character exits the water
       * (either through the entry arch or a surface trigger).
       * Restores MaxWalkSpeed to the pre-underwater value.
       * Does nothing if bIsUnderwater is already false (redundancy guard).
       */
      UFUNCTION(BlueprintCallable, Category = "Underwater")
      void OnExitUnderwater();

      // ─────────────────────────────────────────────────────────────────
      // DELEGATES
      // ─────────────────────────────────────────────────────────────────

      /**
       * Fires whenever bIsUnderwater changes.
       * Blueprint uses this to:
       *   • Toggle the underwater post-process volume
       *   • Play water_entry / water_exit Spine animations (one-shots)
       *   • Mute above-water ambient audio
       */
      UPROPERTY(BlueprintAssignable, Category = "Underwater")
      FOnUnderwaterStateChanged OnUnderwaterStateChanged;

      // ─────────────────────────────────────────────────────────────────
      // UNDERWATER COMBAT QUERY (used by VCombatComponent or Blueprint)
      // ─────────────────────────────────────────────────────────────────

      /**
       * Returns the elemental damage modifier for a given element
       * when this character is in an underwater zone.
       *
       * Modifiers (additive, applied to BaseDamage × ElementMod):
       *   Fire  -40% (UnderwaterFireDamageModifier)
       *   Water +30% (UnderwaterWaterDamageModifier)
       *   Ice   -20% (UnderwaterIceDamageModifier)
       *   Air   +20% (UnderwaterAirDamageModifier)
       *   All other elements: 0.0
       *
       * Returns 0.0 if bIsUnderwater is false (no underwater modifiers apply).
       *
       * Blueprint battle manager calls this and adds result to WeatherElementMultiplier
       * before calling UVDamageCalculator::CalculateDamage().
       *
       * @param Element  The element of the incoming attack.
       * @return         Additive modifier (-0.40 to +0.30).
       */
      UFUNCTION(BlueprintPure, Category = "Underwater")
      float GetUnderwaterElementModifier(EVElementType Element) const;

  private:
      /** MaxWalkSpeed before entering water — restored on exit. */
      float CachedPreWaterWalkSpeed = 0.0f;

      /** Cached component references — filled in BeginPlay. */
      UPROPERTY()
      TObjectPtr<UVHalfRaceComponent> CachedHalfRaceComp;

      UPROPERTY()
      TObjectPtr<UVEquipmentComponent> CachedEquipmentComp;
  };
  ```
- **IMPLEMENT (cpp key methods)**:
  ```cpp
  void UVUnderwaterMovementComponent::BeginPlay()
  {
      Super::BeginPlay();
      // Cache sibling components — they live on the same actor.
      CachedHalfRaceComp = GetOwner()->FindComponentByClass<UVHalfRaceComponent>();
      CachedEquipmentComp = GetOwner()->FindComponentByClass<UVEquipmentComponent>();
      // Note: it is valid for these to be null (companions don't have VHalfRaceComponent).
  }

  bool UVUnderwaterMovementComponent::CheckUnderwaterEligibility() const
  {
      // Seriva Thal always follows (Fluid Body passive).
      // Read the companion ID from the actor if it's a VCompanion.
      // Cast attempt — if null, actor is not a companion.
      if (GetOwner() && GetOwner()->GetName().Contains(SerivaThalCompanionID.ToString()))
      {
          // Note: Better to cast to AVCompanion and check CompanionDataAsset->CompanionID.
          // Using name check as fallback — Blueprint can override OnEnterUnderwater directly.
          return true;
      }
      // Forced by protagonist's Tidesoul bubble.
      if (bForcedEligible) return true;
      // Full Maren primary race.
      if (CachedHalfRaceComp && CachedHalfRaceComp->IsFullMarenRace()) return true;
      // Tidesoul secondary passive (Lv15+).
      if (CachedHalfRaceComp && CachedHalfRaceComp->IsTidesoulActive()) return true;
      // Tidestone Amulet in accessory slot.
      if (CachedEquipmentComp && CachedEquipmentComp->HasTidestoneEquipped()) return true;
      return false;
  }

  float UVUnderwaterMovementComponent::GetUnderwaterSpeedMultiplier() const
  {
      // Seriva Thal: no movement penalty.
      if (GetOwner() && GetOwner()->GetName().Contains(SerivaThalCompanionID.ToString()))
          return 1.0f;
      // Tidesoul: 100% speed.
      if (CachedHalfRaceComp && CachedHalfRaceComp->IsTidesoulActive())
          return ValdruunConstants::UnderwaterMovementSpeedTidesoul;
      // Full Maren: 110% speed.
      if (CachedHalfRaceComp && CachedHalfRaceComp->IsFullMarenRace())
          return ValdruunConstants::UnderwaterMovementSpeedMaren;
      // Standard Tidestone / forced: 80% speed.
      return ValdruunConstants::UnderwaterMovementSpeedMultiplier;
  }

  void UVUnderwaterMovementComponent::OnEnterUnderwater()
  {
      // Redundancy guard — prevents double-enter.
      if (bIsUnderwater) return;

      bIsUnderwater = true;

      // Cache and modify movement speed.
      ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
      if (IsValid(OwnerChar) && OwnerChar->GetCharacterMovement())
      {
          CachedPreWaterWalkSpeed = OwnerChar->GetCharacterMovement()->MaxWalkSpeed;
          OwnerChar->GetCharacterMovement()->MaxWalkSpeed *= GetUnderwaterSpeedMultiplier();
      }

      // Notify VGameEventDispatcher so VAnimationStateComponent auto-switches
      // to SwimIdle/SwimMove (Phase 60 wired this).
      if (UVGameEventDispatcher* Dispatcher = GetWorld()->GetGameInstance()
              ->GetSubsystem<UVGameEventDispatcher>())
      {
          Dispatcher->bIsUnderwater = true;
      }

      UE_LOG(LogTemp, Log, TEXT("VUnderwaterMovementComponent: %s entered underwater state."),
          *GetOwner()->GetName());

      OnUnderwaterStateChanged.Broadcast(true);
  }

  void UVUnderwaterMovementComponent::OnExitUnderwater()
  {
      if (!bIsUnderwater) return;

      bIsUnderwater = false;

      // Restore movement speed.
      ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
      if (IsValid(OwnerChar) && OwnerChar->GetCharacterMovement()
          && CachedPreWaterWalkSpeed > 0.0f)
      {
          OwnerChar->GetCharacterMovement()->MaxWalkSpeed = CachedPreWaterWalkSpeed;
      }

      // Clear VGameEventDispatcher flag (protagonist only — companions don't own the flag).
      if (Cast<AVProtagonist>(GetOwner()))
      {
          if (UVGameEventDispatcher* Dispatcher = GetWorld()->GetGameInstance()
                  ->GetSubsystem<UVGameEventDispatcher>())
          {
              Dispatcher->bIsUnderwater = false;
          }
      }

      UE_LOG(LogTemp, Log, TEXT("VUnderwaterMovementComponent: %s exited underwater state."),
          *GetOwner()->GetName());

      OnUnderwaterStateChanged.Broadcast(false);
  }

  float UVUnderwaterMovementComponent::GetUnderwaterElementModifier(EVElementType Element) const
  {
      if (!bIsUnderwater) return 0.0f;

      switch (Element)
      {
      case EVElementType::Fire:   return ValdruunConstants::UnderwaterFireDamageModifier;
      case EVElementType::Water:  return ValdruunConstants::UnderwaterWaterDamageModifier;
      case EVElementType::Ice:    return ValdruunConstants::UnderwaterIceDamageModifier;
      case EVElementType::Air:    return ValdruunConstants::UnderwaterAirDamageModifier;
      default:                    return 0.0f;
      }
  }
  ```
- **MIRROR**: VHalfRaceComponent (BeginPlay caching, query-function pattern), VBurstSystem (OnEnterUnderwater redundancy guard mirrors bIsBurstPhaseActive check)
- **IMPORTS**: `#include "Characters/VHalfRaceComponent.h"`, `#include "Items/VEquipmentComponent.h"`, `#include "Core/VGameEventDispatcher.h"`, `#include "Characters/VProtagonist.h"`, `#include "GameFramework/Character.h"`, `#include "GameFramework/CharacterMovementComponent.h"`, `#include "VGameConstants.h"`
- **GOTCHA**: VGameEventDispatcher::bIsUnderwater should only be set to false by the protagonist (companions don't own the global state). The check `Cast<AVProtagonist>(GetOwner())` gates this. If a companion calls OnExitUnderwater, it only clears its own bIsUnderwater — the dispatcher flag remains true until the protagonist exits.
- **GOTCHA**: Seriva Thal companion ID check via `GetName().Contains()` is a fallback heuristic. A more robust implementation casts GetOwner() to AVCompanion and checks `CompanionDataAsset->CompanionID`. Add a TODO comment suggesting this upgrade.
- **VALIDATE**: Place a test actor with VUnderwaterMovementComponent in PIE. Call OnEnterUnderwater() via Blueprint. Verify: bIsUnderwater = true, MaxWalkSpeed reduced, VGameEventDispatcher::bIsUnderwater = true.

### Task 7: Create VUnderwaterZoneComponent.h / .cpp
- **ACTION**: Create in `Valdruun/Source/VGame/World/`
- **IMPLEMENT (header)**:
  ```cpp
  #pragma once

  #include "CoreMinimal.h"
  #include "Components/ActorComponent.h"
  #include "Interaction/IVInteractable.h"
  #include "VUnderwaterZoneComponent.generated.h"

  class AVValdruunPlayerController;

  /**
   * UVUnderwaterZoneComponent
   *
   * Attach to a water-arch AActor to create an underwater entry point.
   * The owning actor should ALSO implement IVInteractable in Blueprint
   * (delegating to this component's Interact_Implementation).
   *
   * HOW IT WORKS
   * ─────────────
   * Brenden places an AActor in the level at each water entry arch.
   * That actor has:
   *   • UVUnderwaterZoneComponent (this class)
   *   • A UBoxComponent for exit-surface overlap detection
   *   • IVInteractable implementation (via Blueprint or C++ subclass)
   *
   * When the player interacts (entry):
   *   → CheckEligibility on protagonist
   *   → If eligible: OnEnterUnderwater() on protagonist + eligible companions
   *   → If not: show one-time hint "A Tidestone Amulet would help. Available in Tidegate."
   *
   * When the player exits (surface overlap):
   *   → OnExitUnderwater() on protagonist + all companions
   *
   * GDD reference: Phase 79 — Water Entry Interaction
   */
  UCLASS(ClassGroup = "World", meta = (BlueprintSpawnableComponent))
  class VGAME_API UVUnderwaterZoneComponent : public UActorComponent
  {
      GENERATED_BODY()

  public:
      UVUnderwaterZoneComponent();

  protected:
      virtual void BeginPlay() override;

  public:

      // ─────────────────────────────────────────────────────────────────
      // CORE INTERACTION ENTRY POINTS
      // (Call these from the owning actor's IVInteractable implementation)
      // ─────────────────────────────────────────────────────────────────

      /**
       * Called by the owning actor's Interact_Implementation.
       * Checks protagonist eligibility, fires OnEnterUnderwater or shows hint.
       *
       * @param Interactor  Player controller from the IVInteractable call.
       */
      UFUNCTION(BlueprintCallable, Category = "Underwater Zone")
      void HandlePlayerInteract(AVValdruunPlayerController* Interactor);

      /**
       * Call this from the owning actor's exit-overlap BoxComponent
       * (BeginOverlap at the surface boundary) to return to surface state.
       *
       * @param Interactor  Player controller of the overlapping pawn.
       */
      UFUNCTION(BlueprintCallable, Category = "Underwater Zone")
      void HandlePlayerSurfaced(AVValdruunPlayerController* Interactor);

      /**
       * Returns the prompt text for the water entry interaction.
       * Returns "Enter Water" when eligible, "Requires Tidestone" when not.
       * Owning actor's GetInteractPromptText_Implementation calls this.
       *
       * @param Interactor  Player controller for eligibility check.
       */
      UFUNCTION(BlueprintPure, Category = "Underwater Zone")
      FText GetEntryPromptText(AVValdruunPlayerController* Interactor) const;

  private:

      /**
       * Checks if the protagonist's VUnderwaterMovementComponent::CheckUnderwaterEligibility()
       * returns true. Safe no-op if component is missing.
       *
       * @param Interactor  Player controller to find the protagonist.
       * @return            True if the player can enter underwater zones.
       */
      bool IsProtagonistEligible(AVValdruunPlayerController* Interactor) const;

      /**
       * Checks if the protagonist is Tidesoul — if so, ALL companions follow.
       * Otherwise, each companion's eligibility is checked individually.
       * Ineligible companions hear a voiced "wait at surface" line via Blueprint.
       *
       * @param Interactor  Player controller to find the protagonist.
       */
      void ProcessCompanionEntry(AVValdruunPlayerController* Interactor) const;

      /**
       * BlueprintImplementableEvent: fires when an ineligible companion
       * cannot follow the player into water.
       * Blueprint plays the "[Name] cannot follow. They will wait here." voice line.
       *
       * @param CompanionID  The companion ID (FName) that cannot follow.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Underwater Zone")
      void OnCompanionWaitsAtSurface(FName CompanionID);

      /**
       * Tracks whether the one-time Tidegate hint has been shown this session.
       * After the hint fires once, only the short fallback text is shown.
       * Stored as DecisionFlag "UnderwaterHintShown" in VSaveManager.
       */
      bool bHintShownThisSession = false;
  };
  ```
- **IMPLEMENT (cpp HandlePlayerInteract)**:
  ```cpp
  void UVUnderwaterZoneComponent::HandlePlayerInteract(AVValdruunPlayerController* Interactor)
  {
      if (!IsValid(Interactor))
      {
          UE_LOG(LogTemp, Warning, TEXT("VUnderwaterZoneComponent: HandlePlayerInteract called with null Interactor."));
          return;
      }

      if (IsProtagonistEligible(Interactor))
      {
          // Enter underwater — protagonist first, then eligible companions.
          APawn* Pawn = Interactor->GetPawn();
          if (IsValid(Pawn))
          {
              if (UVUnderwaterMovementComponent* UWComp = Pawn->FindComponentByClass<UVUnderwaterMovementComponent>())
              {
                  UWComp->OnEnterUnderwater();
              }
          }
          ProcessCompanionEntry(Interactor);
      }
      else
      {
          // Not eligible — show hint once, then shorter fallback.
          // Check VSaveManager DecisionFlag for cross-session persistence.
          // For now, use bHintShownThisSession (session-only; acceptable for UX).
          FText HintText = bHintShownThisSession
              ? NSLOCTEXT("ValdruunUW", "TidestoneRequired", "You need a Tidestone Amulet.")
              : NSLOCTEXT("ValdruunUW", "TidestoneHint",
                  "A Tidestone Amulet would help here. Available in Tidegate.");
          bHintShownThisSession = true;

          // Fire a BIE for the HUD to show as a one-line notification.
          // Blueprint creates a VNotificationSystem entry or a world-space popup.
          OnEligibilityDenied(HintText);

          UE_LOG(LogTemp, Log, TEXT("VUnderwaterZoneComponent: Player ineligible for underwater entry."));
      }
  }
  ```
- **GOTCHA**: `OnEligibilityDenied(FText HintText)` must be declared as a BlueprintImplementableEvent in the header (add it). Blueprint shows the hint via VNotificationSystem or a VHUD banner widget.
- **GOTCHA**: `bHintShownThisSession` is session-only. For cross-playthrough persistence, check `VQuestManager::GetFlag("UnderwaterHintShown")` instead. The session-only version is acceptable for Phase 79; add a TODO comment for cross-session persistence.
- **MIRROR**: VChestInteractable / VInnInteractable pattern — actor implements IVInteractable; all game logic in Interact_Implementation (here, in HandlePlayerInteract which the owning actor calls)
- **IMPORTS**: `#include "Characters/VProtagonist.h"`, `#include "Companions/VCompanionManager.h"`, `#include "World/VUnderwaterMovementComponent.h"`, `#include "Input/VPlayerController.h"`
- **VALIDATE**: Place owning actor in PIE. Interact without Tidestone → hint shows. Equip Tidestone → interact → bIsUnderwater = true on protagonist.

### Task 8: Add VUnderwaterMovementComponent to VProtagonist
- **ACTION**: Open VProtagonist.h; in the components section, add the new component UPROPERTY; in VProtagonist.cpp BeginPlay, call UpdateCompanionUnderwaterEligibility for Tidesoul check
- **IMPLEMENT (header addition)**:
  ```cpp
  // In the COMPONENTS section of VProtagonist.h:
  /**
   * Manages underwater movement eligibility and state for the protagonist.
   * Phase 79 — Underwater Movement.
   */
  UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Movement")
  TObjectPtr<UVUnderwaterMovementComponent> UnderwaterMovementComponent;
  ```
- **IMPLEMENT (cpp: constructor)**:
  ```cpp
  // In VProtagonist constructor:
  UnderwaterMovementComponent = CreateDefaultSubobject<UVUnderwaterMovementComponent>(
      TEXT("UnderwaterMovementComponent"));
  ```
- **IMPLEMENT (new method)**:
  ```cpp
  // In VProtagonist.h (public method):
  /**
   * Called when the protagonist's half-race component changes (after Lv15 activation
   * or after character creation). If the protagonist is Tidesoul, sets bForcedEligible
   * on all active companions' VUnderwaterMovementComponents.
   * Call from ApplyLandmarkBonus(15) and CompleteCharacterCreation().
   */
  UFUNCTION(BlueprintCallable, Category = "Underwater")
  void UpdateCompanionUnderwaterEligibility();
  
  // Implementation:
  void AVProtagonist::UpdateCompanionUnderwaterEligibility()
  {
      UVHalfRaceComponent* HalfRaceComp = FindComponentByClass<UVHalfRaceComponent>();
      bool bIsTidesoul = HalfRaceComp && HalfRaceComp->IsTidesoulActive();

      // Get all active companions and set their forced eligibility.
      if (UVCompanionManager* CompMgr = GetGameInstance()->GetSubsystem<UVCompanionManager>())
      {
          for (AVCompanion* Companion : CompMgr->GetActivePartyCompanions())
          {
              if (!IsValid(Companion)) continue;
              if (UVUnderwaterMovementComponent* UWComp =
                      Companion->FindComponentByClass<UVUnderwaterMovementComponent>())
              {
                  UWComp->bForcedEligible = bIsTidesoul;
              }
          }
      }
  }
  ```
- **MIRROR**: CreateDefaultSubobject pattern from AVProtagonist's existing BeginPlay component setup
- **IMPORTS**: `#include "World/VUnderwaterMovementComponent.h"` in VProtagonist.cpp
- **GOTCHA**: `GetActivePartyCompanions()` — verify the exact method name on VCompanionManager before writing (it may be `GetActiveParty()` returning TArray<AVCompanion*>). Read VCompanionManager.h before implementing this method.
- **VALIDATE**: In PIE, protagonist with Tidesoul passive → call UpdateCompanionUnderwaterEligibility() → all active companions' bForcedEligible = true.

### Task 9: Add VUnderwaterMovementComponent to VCompanion
- **ACTION**: Open VCompanion.h; add VUnderwaterMovementComponent UPROPERTY and constructor creation (same pattern as Task 8 for VProtagonist)
- **IMPLEMENT**: Identical CreateDefaultSubobject pattern — no additional logic. Companion eligibility is driven either by their own racial/equipment state or by the protagonist's Tidesoul protection (bForcedEligible set via Task 8).
- **MIRROR**: Task 8 pattern exactly
- **GOTCHA**: VCompanion does NOT have VHalfRaceComponent (it attaches to VProtagonist only). VUnderwaterMovementComponent.BeginPlay caches VHalfRaceComponent via FindComponentByClass — it will be null for companions; the eligibility check gracefully skips it (CheckUnderwaterEligibility returns false for null HalfRaceComp paths, then falls through to bForcedEligible check).
- **VALIDATE**: Companion component is visible in Blueprint. Setting bForcedEligible = true → CheckUnderwaterEligibility() returns true.

---

## Testing Strategy

### Unit Tests
| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| Eligibility — no item, no race | No Tidestone, not Tidesoul, not Maren | false | Baseline |
| Eligibility — Tidestone equipped | HasTidestoneEquipped() = true | true | Standard |
| Eligibility — Tidesoul passive | IsTidesoulActive() = true | true | Racial |
| Eligibility — Full Maren | IsFullMarenRace() = true | true | Racial |
| Eligibility — bForcedEligible | bForcedEligible = true | true | Tidesoul propagation |
| Speed — Tidestone | Tidestone eligible | 0.80× MaxWalkSpeed | Standard |
| Speed — Tidesoul | Tidesoul eligible | 1.00× MaxWalkSpeed | No penalty |
| Speed — Maren | Maren eligible | 1.10× MaxWalkSpeed | Bonus |
| OnEnterUnderwater redundancy | Call twice | bIsUnderwater = true, speed set once | Guard |
| OnExitUnderwater redundancy | Call when not underwater | No-op | Guard |
| Element modifier — Fire | EVElementType::Fire, bIsUnderwater=true | -0.40f | Underwater |
| Element modifier — Water | EVElementType::Water, bIsUnderwater=true | +0.30f | Underwater |
| Element modifier — Shadow | EVElementType::Shadow, bIsUnderwater=true | 0.0f | No modifier |
| Element modifier — not underwater | Any element, bIsUnderwater=false | 0.0f | Guard |
| IsTidesoulActive — not Lv15 | SecondaryRace=Tidesoul, bSecondaryActive=false | false | Level gate |
| IsFullMarenRace — before init | Not initialized | false | Guard |

### Edge Cases Checklist
- [ ] Player enters water without interacting (falls in) — VUnderwaterZoneComponent covers entry arch only; open-water entry requires Blueprint volume overlap
- [ ] Companion follows when protagonist ineligible — ProcessCompanionEntry() should check protagonist eligibility first; if protagonist can't enter, companions can't follow
- [ ] Tidesoul protagonist with non-Maren companion entering water — bForcedEligible = true on companion; companion follows
- [ ] Save/load mid-underwater — bIsUnderwater is NOT saved (transient state); on load, player is at surface; acceptable
- [ ] OnExitUnderwater called before OnEnterUnderwater — bHintShownThisSession is session state; bIsUnderwater redundancy guard prevents issues
- [ ] VGameEventDispatcher null — GetSubsystem returns null if GI is null (level transition); guard with if(IsValid(Dispatcher))

---

## Validation Commands

### Static Analysis
```bash
# Build from terminal (UE5 must not be running)
cd /home/brenden/Documents/ValdruunTheWakingContinent/valdruun
/opt/unreal-engine/Engine/Build/BatchFiles/Linux/Build.sh VGameEditor Linux Development \
  -Project="$(pwd)/Valdruun/Valdruun.uproject" -WaitMutex -FromMsBuild 2>&1 | tail -20
```
EXPECT: `BUILD SUCCESSFUL` — zero compile errors

### Manual Validation
- [ ] PIE: Protagonist with no Tidestone approaches water arch → "Requires Tidestone" prompt
- [ ] PIE: First interaction without Tidestone → one-time Tidegate hint fires
- [ ] PIE: Second interaction without Tidestone → short fallback text only
- [ ] PIE: Equip Tidestone → approach arch → "Enter Water" prompt
- [ ] PIE: Interact with Tidestone → protagonist bIsUnderwater = true, MaxWalkSpeed = 80% of base
- [ ] PIE: Tidesoul protagonist enters water → all active companions enter (bForcedEligible = true)
- [ ] PIE: Non-Tidesoul protagonist + ineligible companion → companion OnCompanionWaitsAtSurface fires
- [ ] PIE: VGameEventDispatcher::bIsUnderwater = true after entry → VAnimationStateComponent switches to SwimIdle (Phase 60 wiring)
- [ ] PIE: Exit trigger overlap → bIsUnderwater = false on protagonist and all companions
- [ ] PIE: GetUnderwaterElementModifier(Fire) returns -0.40 when underwater

---

## Acceptance Criteria
- [ ] All 9 tasks completed
- [ ] Build is clean — zero compile errors
- [ ] CheckUnderwaterEligibility() returns correct values for all 4 eligibility paths
- [ ] OnEnterUnderwater() correctly scales MaxWalkSpeed and sets VGameEventDispatcher::bIsUnderwater
- [ ] OnExitUnderwater() correctly restores MaxWalkSpeed
- [ ] Tidesoul propagation: UpdateCompanionUnderwaterEligibility() sets bForcedEligible on all active companions
- [ ] VZoneData.h has all 4 new underwater fields with EditCondition meta
- [ ] VGameConstants.h has all underwater constants — zero magic numbers in implementation
- [ ] GetUnderwaterElementModifier() returns correct per-element values
- [ ] One-time hint system works (bHintShownThisSession)

## Completion Checklist
- [ ] Every function has a comment explaining what it does and why (CLAUDE.md rule)
- [ ] Zero magic numbers — all values from VGameConstants.h
- [ ] UE_LOG used for all state transitions and error conditions
- [ ] All new files added to CLAUDE.md "DO NOT RECREATE" list
- [ ] Phase 79 entry added to docs/claude-phases.md
- [ ] CLAUDE.md "Current Build Status" updated (phases complete + file count)
- [ ] README.md phase table updated
- [ ] `UpdateCompanionUnderwaterEligibility()` called from `ApplyLandmarkBonus(15)` AND `CompleteCharacterCreation()`
- [ ] VGameEventDispatcher::bIsUnderwater only cleared on protagonist exit (not companion exit)

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VCompanionManager::GetActiveParty() method name mismatch | Medium | Build error | Read VCompanionManager.h before Task 8 |
| VEquipmentComponent accessory field name (Armor vs Accessory) | Medium | Logic bug | Read VEquipmentComponent.h before Task 3 |
| bIsUnderwater on VGameEventDispatcher being UPROPERTY with BlueprintReadOnly | Low | Can't set from C++ | Read VGameEventDispatcher.h; add setter if needed |
| SwimIdle/SwimMove already wired in Phase 60 but not tested | Low | Animation not playing | Verify bIsUnderwater → DetermineCurrentState() path in VAnimationStateComponent.cpp |
| EVHalfRaceType::Tidesoul exact enum value name | Low | Build error | Read VTypes.h EVHalfRaceType definition |

## Notes
- **EVAnimationState swim states**: Already added in Phase 60. Phase 79 does NOT re-add them. VAnimationStateComponent already reads `VGameEventDispatcher::bIsUnderwater` in UpdateFromCharacter() to resolve swim states. This is the whole pipeline.
- **Seriva Thal companion ID**: `"seriva_thal"` is the assumed CompanionID FName. Verify against VAllNPCsData.h / VCompanionData assets before shipping. The `SerivaThalCompanionID` field on VUnderwaterMovementComponent makes it designer-correctable without recompile.
- **Underwater combat modifiers**: These are elemental modifiers on damage, NOT weather. Blueprint battle manager calls `GetUnderwaterElementModifier(Element)` on the attacker's VUnderwaterMovementComponent (or checks `VZoneData::bIsUnderwater` + a static lookup). The result is added to the WeatherElementMultiplier field in FVDamageParams before calling CalculateDamage().
- **Row movement extra cost (+1 Quick Action to move rows)**: This is combat-side logic. Blueprint battle manager must check VZoneData::bIsUnderwater before allowing row movement and deduct 1 extra Quick Action. C++ does not enforce this; it would require VCombatComponent changes outside this phase's scope.
- **Seriva's +15% all stats underwater**: Apply via `VBuffStackManager::AddBuff()` in Blueprint when Seriva enters water. C++ only provides the identification mechanism (SerivaThalCompanionID). Adding a C++ buff pathway for Seriva is out of scope for Phase 79.
