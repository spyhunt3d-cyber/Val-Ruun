# Plan: Phase 71 — Hotbar & Control Layout System

## Summary
Adds a persistent 8-slot hotbar (skills, items, weapons) to the exploration and combat HUD, a weapon-swap overlay, a radial menu for controller quick-select, a full keyboard rebinding screen, a controller layout reference screen, and a keyboard layout overview. Hotbar assignments are persisted to the settings save slot.

## User Story
As a player, I want to assign skills, items, and weapons to quick-access slots and remap keyboard controls, so that I can customise my play style and reference my bindings without entering the full menus.

## Problem → Solution
No quick-access shortcut system exists → Persistent 8-slot hotbar at the bottom HUD, with radial overlay for controller and full keybind remapping via the Controls settings tab.

## Metadata
- **Complexity**: Large
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` (lines 193–348)
- **PRD Phase**: Phase 71
- **Estimated Files**: 17 new + 3 updated

---

## UX Design

### Before
```
┌──────────────────────────────────────┐
│  Bottom HUD: no quick-access slots   │
│  Controls: no remapping screen       │
│  Controller: no visual reference     │
└──────────────────────────────────────┘
```

### After
```
┌──────────────────────────────────────┐
│  [1][2][3][4] [5][6] [Wep1][Wep2]   │  ← bottom HUD hotbar (8 slots)
│  Weapon swap: icon→icon fade overlay  │
│  Radial menu: hold LB/Alt → circle   │
│  Settings → Controls → Keyboard tab  │
│  Settings → Controls → Controller tab│
└──────────────────────────────────────┘
```

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Bottom HUD | Empty | 8 hotbar slots | Skills/items/weapons |
| Weapon swap | Instant silent | 1.5s overlay | Old→New icon fade |
| Controller quick select | None | Radial menu (hold LB) | Time slows to 20% |
| Settings > Controls | Placeholder | Keyboard + Controller sub-tabs | Full remapping + diagram |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/Input/VPlayerController.h` | all | Delegate pattern for input; EVInputContext; EVInputDeviceType |
| P0 | `Valdruun/Source/VGame/Input/VInputConfig.h` | all | All IA_ action names for keybind list |
| P0 | `Valdruun/Source/VGame/Items/VEquipmentComponent.h` | 1-80 | Actor component pattern to mirror for VHotbarComponent |
| P0 | `Valdruun/Source/VGame/Save/VValdruunSaveGame.h` | 1-100 | FVTutorialSaveData pattern — add FVHotbarSaveData the same way |
| P1 | `Valdruun/Source/VGame/UI/VButtonPromptLibrary.h` | all | EVInputDeviceType, FVButtonIconSet — hotbar slots show device-aware prompts |
| P1 | `Valdruun/Source/VGame/UI/VQuestTrackerWidget.h` | all | Abstract UUserWidget, NativeConstruct/NativeDestruct delegate bind pattern |
| P1 | `Valdruun/Source/VGame/Combat/VItemCombatUse.h` | all | UseItemInCombat signature — hotbar item slots route here in combat |
| P1 | `Valdruun/Source/VGame/Items/VInventoryComponent.h` | all | ConsumeItem / HasItem — hotbar item slots route here in exploration |
| P2 | `Valdruun/Source/VGame/VGameConstants.h` | all | Existing constants; Phase 71 block appended after Phase 70 block |
| P2 | `Valdruun/Source/VGame/VTypes.h` | all | Phase sections pattern; add Phase 71 block after Phase 70 block |

## External Documentation
No external research needed — feature uses established UE5 UActorComponent and UUserWidget internal patterns.

---

## Patterns to Mirror

### ACTOR_COMPONENT_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Items/VEquipmentComponent.h:75-79
UCLASS(ClassGroup = "Valdruun", meta = (BlueprintSpawnableComponent))
class VGAME_API UVEquipmentComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UVEquipmentComponent();
    virtual void BeginPlay() override;
    // owner cached as TObjectPtr<AVBaseCharacter> OwnerCharacter
```

### ABSTRACT_USER_WIDGET_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VQuestTrackerWidget.h
UCLASS(Abstract)
class VGAME_API UVQuestTrackerWidget : public UUserWidget
{
    GENERATED_BODY()
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    // BlueprintImplementableEvent for all visual responses
    UFUNCTION(BlueprintImplementableEvent, Category = "Quest Tracker")
    void OnTrackerContentChanged();
```

### SAVE_DATA_STRUCT_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Save/VValdruunSaveGame.h (FVTutorialSaveData)
USTRUCT(BlueprintType)
struct FVTutorialSaveData
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> ShownHintIDs;
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> UnlockedLogEntryIDs;
};
// Then on UVValdruunSaveGame: FVTutorialSaveData TutorialData;
```

### DELEGATE_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Items/VEquipmentComponent.h:27-28
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEquipmentChanged,
    EVEquipmentSlot, ChangedSlot);
// Placed BEFORE the UCLASS declaration at file scope
```

### CONSTANTS_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/VGameConstants.h (any phase block)
namespace ValdruunConstants
{
    // ── Phase N — Short Title ──────────────────────────────────────────
    constexpr int32   SomeCount          = 8;
    constexpr float   SomeDuration       = 1.5f;
}
```

### VTYPES_ENUM_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/VTypes.h (any phase block)
// ── Phase N — Short Title ─────────────────────────────────────────────
UENUM(BlueprintType)
enum class EVFooType : uint8
{
    ValueA  UMETA(DisplayName = "Value A"),
    ValueB  UMETA(DisplayName = "Value B"),
};
```

### LOGGING_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Items/VEquipmentComponent.cpp
UE_LOG(LogTemp, Warning, TEXT("VHotbarComponent: SlotIndex %d out of range [0,%d]"),
    SlotIndex, ValdruunConstants::HotbarSlotCount - 1);
UE_LOG(LogTemp, Error, TEXT("VHotbarComponent: owner is null in BeginPlay"));
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Valdruun/Source/VGame/VTypes.h` | UPDATE | Add Phase 71 block: EVHotbarSlotType, EVKeybindCategory |
| `Valdruun/Source/VGame/VGameConstants.h` | UPDATE | Add Phase 71 constants block |
| `Valdruun/Source/VGame/Save/VValdruunSaveGame.h` | UPDATE | Add FVHotbarSaveData struct + `FVHotbarSaveData HotbarData` field |
| `Valdruun/Source/VGame/Core/VHotbarSaveData.h` | CREATE | Header-only struct file included by VValdruunSaveGame.h |
| `Valdruun/Source/VGame/UI/VHotbarComponent.h` | CREATE | ActorComponent attaching to VProtagonist |
| `Valdruun/Source/VGame/UI/VHotbarComponent.cpp` | CREATE | Slot assignment, UseSlot routing, save/load |
| `Valdruun/Source/VGame/UI/VHotbarWidget.h` | CREATE | Persistent bottom HUD widget |
| `Valdruun/Source/VGame/UI/VHotbarWidget.cpp` | CREATE | Binds to VHotbarComponent delegates |
| `Valdruun/Source/VGame/UI/VHotbarSlotWidget.h` | CREATE | Per-slot inline widget |
| `Valdruun/Source/VGame/UI/VHotbarSlotWidget.cpp` | CREATE | Icon, prompts, cooldown display |
| `Valdruun/Source/VGame/UI/VKeybindMenuWidget.h` | CREATE | Keybind remapping screen |
| `Valdruun/Source/VGame/UI/VKeybindMenuWidget.cpp` | CREATE | Conflict detection, reset to default |
| `Valdruun/Source/VGame/UI/VControllerLayoutWidget.h` | CREATE | Controller diagram + sensitivity UI |
| `Valdruun/Source/VGame/UI/VControllerLayoutWidget.cpp` | CREATE | Static mappings, sensitivity queries |
| `Valdruun/Source/VGame/UI/VKeyboardLayoutWidget.h` | CREATE | Full keyboard overview |
| `Valdruun/Source/VGame/UI/VKeyboardLayoutWidget.cpp` | CREATE | All keybind display rows |
| `Valdruun/Source/VGame/UI/VRadialMenuWidget.h` | CREATE | Radial quick-select overlay |
| `Valdruun/Source/VGame/UI/VRadialMenuWidget.cpp` | CREATE | 8-sector layout, time-scale hook |
| `Valdruun/Source/VGame/UI/VWeaponSwapWidget.h` | CREATE | Weapon swap overlay |
| `Valdruun/Source/VGame/UI/VWeaponSwapWidget.cpp` | CREATE | 1.5s fade-out after show |

## NOT Building
- Drag-and-drop hotbar assignment from HUD (Blueprint-only UMG interaction)
- Actual Enhanced Input UInputMappingContext modification (Blueprint uses UEnhancedInputUserSettings APIs; C++ provides data and fire-and-forget delegates)
- Analog stick / dead zone actual implementation (these values stored as UPROPERTYs; applied by Blueprint to Enhanced Input settings)
- Controller input diagram SVG/texture generation (Blueprint + UMG Image widget)
- VSettingsWidget modification (Blueprint adds Controls sub-tabs using new VKeybindMenuWidget and VControllerLayoutWidget)

---

## Step-by-Step Tasks

### Task 1: VTypes.h — Phase 71 enums
- **ACTION**: Append Phase 71 block after the Phase 70 section in VTypes.h
- **IMPLEMENT**:
  ```cpp
  // ── Phase 71 — Hotbar & Control Layout ────────────────────────────────────
  UENUM(BlueprintType)
  enum class EVHotbarSlotType : uint8
  {
      Empty   UMETA(DisplayName = "Empty"),
      Skill   UMETA(DisplayName = "Skill"),
      Item    UMETA(DisplayName = "Item"),
      Weapon  UMETA(DisplayName = "Weapon"),
  };

  UENUM(BlueprintType)
  enum class EVKeybindCategory : uint8
  {
      Exploration UMETA(DisplayName = "Exploration"),
      Combat      UMETA(DisplayName = "Combat"),
      Menu        UMETA(DisplayName = "Menu"),
  };
  ```
- **MIRROR**: VTYPES_ENUM_PATTERN
- **IMPORTS**: None — VTypes.h has all required headers
- **GOTCHA**: Add AFTER the Phase 70 block. Never insert inside an existing block. Check end of file for Phase 70.
- **VALIDATE**: Search for `EVHotbarSlotType` in VTypes.h — must exist

### Task 2: VGameConstants.h — Phase 71 constants block
- **ACTION**: Append Phase 71 constants block inside `namespace ValdruunConstants { }` after Phase 70 block
- **IMPLEMENT**:
  ```cpp
  // ── Phase 71 — Hotbar & Control Layout ────────────────────────────────────
  constexpr int32   HotbarSlotCount             = 8;
  constexpr int32   HotbarSkillSlotStart        = 0;  // Slots 0–3 = skills
  constexpr int32   HotbarItemSlotStart         = 4;  // Slots 4–5 = items
  constexpr int32   HotbarWeaponSlot1Index      = 6;  // Slot 6 = primary weapon
  constexpr int32   HotbarWeaponSlot2Index      = 7;  // Slot 7 = secondary weapon (Lv5 lock)
  constexpr float   WeaponSwapWidgetFadeSeconds = 1.5f;
  constexpr float   RadialMenuTimeScaleFactor   = 0.2f;  // 20% — NOT paused
  constexpr int32   HotbarWidgetZOrder          = 10;
  constexpr int32   WeaponSwapWidgetZOrder      = 15;
  constexpr int32   RadialMenuWidgetZOrder      = 50;
  constexpr int32   KeybindMenuWidgetZOrder     = 60;
  constexpr int32   ControllerLayoutWidgetZOrder = 60;
  constexpr int32   KeyboardLayoutWidgetZOrder  = 60;
  ```
- **MIRROR**: CONSTANTS_PATTERN
- **GOTCHA**: Must be inside `namespace ValdruunConstants { }` — check existing namespace structure
- **VALIDATE**: `grep -n "HotbarSlotCount" VGameConstants.h` returns a line

### Task 3: VHotbarSaveData.h — header-only struct
- **ACTION**: Create `Valdruun/Source/VGame/Core/VHotbarSaveData.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "VTypes.h"          // EVHotbarSlotType
  #include "VHotbarSaveData.generated.h"

  /**
   * FVHotbarSlotData — serializable data for one hotbar slot.
   * Stored as an 8-entry array in FVHotbarSaveData.
   */
  USTRUCT(BlueprintType)
  struct FVHotbarSlotData
  {
      GENERATED_BODY()
      /** Type of content in this slot (Empty / Skill / Item / Weapon). */
      UPROPERTY(BlueprintReadWrite, Category = "Hotbar")
      EVHotbarSlotType SlotType = EVHotbarSlotType::Empty;
      /** ID of the assigned skill, item, or weapon asset. NAME_None if empty. */
      UPROPERTY(BlueprintReadWrite, Category = "Hotbar")
      FName SlotID = NAME_None;
  };

  /**
   * FVHotbarSaveData — full 8-slot hotbar persistence payload.
   * Added to UVValdruunSaveGame and saved to VSaveSlots::Settings.
   */
  USTRUCT(BlueprintType)
  struct FVHotbarSaveData
  {
      GENERATED_BODY()
      /**
       * Slots 0–3: skill shortcuts
       * Slots 4–5: item shortcuts
       * Slot 6: primary weapon (always Weapon type)
       * Slot 7: secondary weapon (locked until Level 5)
       */
      UPROPERTY(BlueprintReadWrite, Category = "Hotbar")
      TArray<FVHotbarSlotData> HotbarSlots;
  };
  ```
- **MIRROR**: SAVE_DATA_STRUCT_PATTERN
- **IMPORTS**: CoreMinimal.h, VTypes.h
- **GOTCHA**: Must have `.generated.h` include — it uses USTRUCT with GENERATED_BODY(). File lives in `Core/` subdirectory which is already in PrivateIncludePaths in Build.cs.
- **VALIDATE**: File created at correct path

### Task 4: VValdruunSaveGame.h — add HotbarData field
- **ACTION**: Read VValdruunSaveGame.h, add include for VHotbarSaveData.h and a `FVHotbarSaveData HotbarData` field following the FVTutorialSaveData pattern
- **IMPLEMENT**:
  - Add `#include "Core/VHotbarSaveData.h"` near the top include block
  - Add inside UVValdruunSaveGame after the TutorialData field:
    ```cpp
    /**
     * Hotbar slot assignments — Phase 71.
     * Saved immediately on any assignment change; loaded at game start.
     * Persisted to VSaveSlots::Settings alongside first-boot flags.
     */
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    FVHotbarSaveData HotbarData;
    ```
- **MIRROR**: SAVE_DATA_STRUCT_PATTERN
- **GOTCHA**: Read the file first — find TutorialData and add HotbarData after it. Path `Core/VHotbarSaveData.h` works because `Core/` is in PrivateIncludePaths.
- **VALIDATE**: Grep for `HotbarData` in VValdruunSaveGame.h

### Task 5: VHotbarComponent.h
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarComponent.h`
- **IMPLEMENT**: UActorComponent; attach to VProtagonist only.
  - `FVHotbarSlot` struct (not saved separately — just the runtime view): SlotType, SlotID, SlotIndex
  - File-scope: `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHotbarSlotChanged, int32, SlotIndex)`
  - File-scope: `DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHotbarSlotUsed, int32, SlotIndex)`
  - Public API:
    - `AssignSkill(int32 SlotIndex, FName SkillID)` — only slots 0–3
    - `AssignItem(int32 SlotIndex, FName ItemID)` — only slots 4–5
    - `ClearSlot(int32 SlotIndex)` — any slot except weapon slots (6–7 are always Weapon type)
    - `UseSlot(int32 SlotIndex)` — routes by SlotType (see Task 6)
    - `GetSlot(int32 SlotIndex) const` → `const FVHotbarSlot&`
    - `IsSlotLocked(int32 SlotIndex) const` — true for slot 7 when owner Level < SecondWeaponSlotLevel
    - `SaveToSaveGame(UVValdruunSaveGame*)` / `LoadFromSaveGame(UVValdruunSaveGame*)`
    - `OnHotbarSlotChanged` delegate (BlueprintAssignable)
    - `OnHotbarSlotUsed` delegate (BlueprintAssignable)
  - Private: `TArray<FVHotbarSlot> Slots` (8 entries, initialized in constructor)
  - Private: `TObjectPtr<AVBaseCharacter> OwnerCharacter`
  - UCLASS: `ClassGroup = "Valdruun"`, `meta = (BlueprintSpawnableComponent)`
- **MIRROR**: ACTOR_COMPONENT_PATTERN
- **IMPORTS**: `Components/ActorComponent.h`, `VTypes.h`, forward-declare `AVBaseCharacter`, `UVValdruunSaveGame`, `UVItemCombatUse`, `UVEquipmentComponent`
- **GOTCHA**: VHotbarComponent lives in `UI/` per spec (not `Characters/`). The `FVHotbarSlot` struct belongs in this header (not VTypes.h) since it is not shared.
- **VALIDATE**: File compiles without LSP errors beyond pre-existing CoreMinimal false positives

### Task 6: VHotbarComponent.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarComponent.cpp`
- **IMPLEMENT**:
  - Constructor: fill `Slots` with 8 default entries; set slot 6 and 7 to `EVHotbarSlotType::Weapon` with `SlotIDs` of `"PrimaryWeapon"` and `"SecondaryWeapon"`; disable tick
  - `BeginPlay()`: cache `OwnerCharacter` via `Cast<AVBaseCharacter>(GetOwner())`; log Error if null; **do not** auto-populate weapon slots from VEquipmentComponent — Blueprint calls SaveLoad after BeginPlay
  - `AssignSkill(SlotIndex, SkillID)`: guard `[0,3]`; set SlotType=Skill, SlotID=SkillID; call `PersistHotbarNow()`; broadcast `OnHotbarSlotChanged(SlotIndex)`
  - `AssignItem(SlotIndex, ItemID)`: guard `[4,5]`; same pattern
  - `ClearSlot(SlotIndex)`: guard `[0,5]` (weapon slots 6–7 cannot be cleared); set to Empty/NAME_None; persist; broadcast
  - `UseSlot(SlotIndex)`:
    ```
    guard: [0,7], not locked
    Weapon slot: find VEquipmentComponent on owner; guard bIsInCombatTurn (Blueprint sets this via SetCombatTurnActive()); call EquipWeapon(PrimarySlot) or (SecondarySlot); broadcast OnHotbarSlotUsed
    Skill slot: broadcast OnHotbarSlotUsed (battle manager Blueprint handles skill selection via the slot ID)
    Item slot in combat: find UVItemCombatUse; call UseItemInCombat; broadcast
    Item slot in exploration: find VInventoryComponent; call ConsumeItem(SlotID, 1); broadcast
    ```
  - `SetCombatTurnActive(bool bActive)` — sets `bIsInCombatTurn` flag; Blueprint calls this at turn start/end
  - `SaveToSaveGame(SaveGame)`: build `FVHotbarSaveData` from Slots TArray; assign to `SaveGame->HotbarData`
  - `LoadFromSaveGame(SaveGame)`: populate Slots from `SaveGame->HotbarData.HotbarSlots` with `IsValidIndex` guard; broadcast `OnHotbarSlotChanged(i)` for each loaded slot
  - `PersistHotbarNow()`: private; finds `UVSaveManager` subsystem; calls (does NOT exist yet) — logs a `VeryVerbose` note that "persistence deferred to VSaveManager::SaveToSlot". **Actually**: use `UGameplayStatics::SaveGameToSlot` directly with the Settings slot name. Pattern: `UVValdruunSaveGame* SaveObj = Cast<UVValdruunSaveGame>(UGameplayStatics::LoadGameFromSlot(...))` then save back. Guard null. Log Warning on failure.
  - `IsSlotLocked(SlotIndex)`: returns true only for slot `HotbarWeaponSlot2Index` (7) when `OwnerCharacter->BaseStats.Level < ValdruunConstants::SecondWeaponSlotLevel` (5)
- **MIRROR**: ACTOR_COMPONENT_PATTERN, LOGGING_PATTERN
- **IMPORTS**: `Kismet/GameplayStatics.h`, `Save/VValdruunSaveGame.h`, `Save/VSaveManager.h`, `Items/VEquipmentComponent.h`, `Combat/VItemCombatUse.h`, `Items/VInventoryComponent.h`, `Characters/VBaseCharacter.h`
- **GOTCHA**: `bIsInCombatTurn` must be a UPROPERTY bool private field set by Blueprint. UseSlot weapon swap guard: if `bIsInCombatTurn == true`, log Warning and return without equipping — "Cannot swap weapon mid-combat turn".
- **VALIDATE**: No references to deleted symbols; PersistHotbarNow loads then saves the Settings slot

### Task 7: VHotbarWidget.h
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarWidget.h`
- **IMPLEMENT**:
  - Abstract UUserWidget
  - Visible: exploration + combat. Hidden: cutscenes, menus. Gate via `NotifyMenuStateChanged(bool)` and `NotifyCutsceneStateChanged(bool)` (same pattern as VQuestTrackerWidget)
  - `OpenForProtagonist(AVProtagonist*)` — caches component ref; calls `OnSlotsRefreshed()`
  - `NotifyMenuStateChanged(bool bMenuOpen)` / `NotifyCutsceneStateChanged(bool bCutsceneActive)` — BlueprintCallable; VHUD calls these
  - `GetSlotData(int32 SlotIndex)` → `FVHotbarSlot` — Blueprint reads per-slot for refresh
  - BlueprintImplementableEvents: `OnSlotsRefreshed()`, `OnSlotChanged(int32 SlotIndex)`, `OnSlotUsed(int32 SlotIndex)`, `OnVisibilityChanged(bool bNowVisible)`
  - Private: TWeakObjectPtr to VHotbarComponent
  - Private: bool bMenuOpen, bCutsceneActive; `ShouldBeVisible()` → `!bMenuOpen && !bCutsceneActive`
- **MIRROR**: ABSTRACT_USER_WIDGET_PATTERN
- **IMPORTS**: `Blueprint/UserWidget.h`, forward-declare `AVProtagonist`, `UVHotbarComponent`

### Task 8: VHotbarWidget.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarWidget.cpp`
- **IMPLEMENT**:
  - `NativeConstruct`: if CachedComponent valid, bind `AddDynamic(HandleSlotChanged)` to `OnHotbarSlotChanged` and `AddDynamic(HandleSlotUsed)` to `OnHotbarSlotUsed`
  - `NativeDestruct`: RemoveDynamic both bindings
  - `HandleSlotChanged(SlotIndex)`: fires `OnSlotChanged(SlotIndex)`
  - `HandleSlotUsed(SlotIndex)`: fires `OnSlotUsed(SlotIndex)`
  - `NotifyMenuStateChanged` / `NotifyCutsceneStateChanged`: update bools; call `RefreshVisibility()`
  - `RefreshVisibility()`: if `ShouldBeVisible() != bWasVisible`, set bWasVisible, fire `OnVisibilityChanged(bNowVisible)`
- **MIRROR**: ABSTRACT_USER_WIDGET_PATTERN

### Task 9: VHotbarSlotWidget.h
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarSlotWidget.h`
- **IMPLEMENT**:
  - Abstract UUserWidget — placed inside BP_VHotbarWidget as an 8-slot row
  - `InitSlot(UVHotbarComponent*, int32 SlotIndex)` — called by parent widget for each slot
  - `RefreshDisplay()` — reads component slot data; fires `OnSlotDisplayReady(SlotData, bIsLocked, bIsCooldown, ItemQuantity, MPCost)`
  - `GetSlotIndex() const` → int32
  - `GetMPCostForSlot()` — reads skill MP cost via SlotID lookup; returns 0 for non-skills
  - `GetItemQuantityForSlot()` — reads inventory quantity via SlotID; returns 0 for non-items
  - `IsCooldownActive()` → bool (stub; returns false — cooldown system pending future phase)
  - `GetCooldownProgress()` → float (stub; returns 0.0f)
  - BlueprintImplementableEvents: `OnSlotDisplayReady(FVHotbarSlot SlotData, bool bIsLocked, bool bIsCooldown, int32 Quantity, float MPCost)`, `OnSlotActivated()`
- **MIRROR**: ABSTRACT_USER_WIDGET_PATTERN
- **IMPORTS**: forward-declare `UVHotbarComponent`

### Task 10: VHotbarSlotWidget.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarSlotWidget.cpp`
- **IMPLEMENT**:
  - Minimal: `InitSlot` caches component ref + index; calls `RefreshDisplay()`
  - `RefreshDisplay`: guards null component; reads `GetSlot(SlotIndex)`; reads `IsSlotLocked(SlotIndex)`; fires `OnSlotDisplayReady(...)`
  - MP cost lookup: TODO stub — returns 0.0f (requires skill DataAsset lookup via VDataRegistry — Blueprint handles)
  - Item quantity lookup: TODO stub — returns 0 (requires VInventoryComponent access — Blueprint handles)

### Task 11: VKeybindMenuWidget.h
- **ACTION**: Create `Valdruun/Source/VGame/UI/VKeybindMenuWidget.h`
- **IMPLEMENT**:
  - Abstract UUserWidget
  - `FVKeybindRow` USTRUCT (BlueprintType): `ActionName FName`, `DisplayName FText`, `Category EVKeybindCategory`, `PrimaryKey FKey`, `SecondaryKey FKey`, `bIsPrimaryDefault bool`, `bIsSecondaryDefault bool`
  - `GetBindingsForCategory(EVKeybindCategory)` → `TArray<FVKeybindRow>` (BlueprintPure)
  - `NotifyRebindRequested(FName ActionName, bool bIsPrimary)` — sets pending rebind state; fires `OnWaitingForKey(ActionName, bIsPrimary)`
  - `NotifyNewKeyPressed(FKey NewKey)` — resolves conflict: search all rows for existing use of NewKey; if conflict fires `OnConflictDetected(FVKeybindRow ConflictingRow, FKey NewKey)` for "Replace X?" UI; else fires `OnBindingApplied(UpdatedRow)`
  - `NotifyConflictResolved(bool bReplace)` — if bReplace: clear old binding, apply new; broadcast `OnBindingApplied` twice (old cleared, new set); if !bReplace: cancel, fire `OnRebindCancelled()`
  - `NotifyResetAllToDefault()` — resets all rows to defaults from `DefaultBindings` TArray; fires `OnAllBindingsReset(TArray<FVKeybindRow> Defaults)`
  - `CancelPendingRebind()` — clears pending state; fires `OnRebindCancelled()`
  - BlueprintImplementableEvents: `OnWaitingForKey(FName ActionName, bool bIsPrimary)`, `OnConflictDetected(FVKeybindRow ConflictingRow, FKey NewKey)`, `OnBindingApplied(FVKeybindRow UpdatedRow)`, `OnRebindCancelled()`, `OnAllBindingsReset(TArray<FVKeybindRow> DefaultRows)`
  - EditDefaultsOnly: `TArray<FVKeybindRow> DefaultBindings` — filled with all Exploration/Combat/Menu actions from VInputConfig reference; designer fills in defaults
  - Private: `TArray<FVKeybindRow> CurrentBindings`, `FName PendingActionName`, `bool bPendingIsPrimary`, `bool bWaitingForKey`
- **MIRROR**: ABSTRACT_USER_WIDGET_PATTERN
- **GOTCHA**: C++ does NOT call UEnhancedInputUserSettings — Blueprint does the actual Enhanced Input remapping after `OnBindingApplied` fires. The C++ tracks conflict logic only.

### Task 12: VKeybindMenuWidget.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VKeybindMenuWidget.cpp`
- **IMPLEMENT**:
  - `NativeConstruct`: copies DefaultBindings into CurrentBindings (deep copy)
  - `GetBindingsForCategory(Category)`: filters CurrentBindings by Category; returns filtered TArray
  - Conflict check in `NotifyNewKeyPressed`: iterate CurrentBindings; for each row, compare NewKey against PrimaryKey and SecondaryKey; exclude the pending row itself
  - `NotifyConflictResolved(bReplace)`: if bReplace, find conflicting row, clear its key (set to EKeys::Invalid), broadcast cleared row, then apply new key

### Task 13: VControllerLayoutWidget.h
- **ACTION**: Create `Valdruun/Source/VGame/UI/VControllerLayoutWidget.h`
- **IMPLEMENT**:
  - Abstract UUserWidget
  - `FVControllerButtonMapping` USTRUCT: `ButtonLabel FText` (e.g. "A / Cross"), `ActionDescription FText`, `Category EVKeybindCategory`
  - `GetControllerMappings()` → `TArray<FVControllerButtonMapping>` (BlueprintPure) — hardcoded in .cpp from GDD spec
  - `bIsXboxLayout` (BlueprintReadWrite, EditAnywhere) — default true; Blueprint toggles this on the "Xbox / PlayStation" toggle
  - `GetButtonLabel(FText XboxLabel, FText PSLabel)` (BlueprintPure) — returns correct label based on bIsXboxLayout
  - Sensitivity settings (EditAnywhere BlueprintReadWrite floats):
    - `AnalogSensitivity = 1.0f`, `AnalogDeadZone = 0.2f`, `TriggerThreshold = 0.5f`
  - `NotifySensitivityChanged(float Value)`, `NotifyDeadZoneChanged(float Value)`, `NotifyTriggerThresholdChanged(float Value)` — update fields; fire `OnSensitivityChanged(float, float, float)`
  - BlueprintImplementableEvents: `OnMappingsReady(TArray<FVControllerButtonMapping> Mappings)`, `OnSensitivityChanged(float Sensitivity, float DeadZone, float TriggerThreshold)`
  - `PopulateMappings()` BlueprintCallable — fires OnMappingsReady; called by Blueprint on NativeConstruct
- **MIRROR**: ABSTRACT_USER_WIDGET_PATTERN

### Task 14: VControllerLayoutWidget.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VControllerLayoutWidget.cpp`
- **IMPLEMENT**: 
  - `GetControllerMappings()` returns 12 hardcoded entries from GDD spec:
    ```
    A/Cross → Confirm / Primary Action (Combat)
    B/Circle → Cancel / Back (Menu)
    X/Square → Quick Action (Combat)
    Y/Triangle → Open Menu (Exploration)
    LB/L1 → Switch Row Back (Combat)
    RB/R1 → Switch Row Forward (Combat)
    LT/L2 → Reaction Action (Combat)
    RT/R2 → Trigger Burst Phase (Combat)
    L3 → Swap Weapon (Exploration)
    R3 → Target Lock (Combat)
    Start/Options → Pause Menu (Exploration)
    Select/Touchpad → Open Map (Exploration)
    D-pad Up/Down/Left/Right → Hotbar Slots 1-4 (Exploration/Combat)
    ```
  - All FText uses `NSLOCTEXT("VControllerLayout", Key, "Value")` — never raw FText::FromString

### Task 15: VKeyboardLayoutWidget.h/.cpp
- **ACTION**: Create both files
- **IMPLEMENT**:
  - `FVKeyboardBindingDisplay` USTRUCT: `KeyName FText`, `ActionDescription FText`, `Category EVKeybindCategory`
  - `PopulateLayout()` BlueprintCallable — builds full list from GDD action set; fires `OnLayoutReady(TArray<FVKeyboardBindingDisplay>)`
  - Exploration group: Move WASD, Interact (E), Open Menu (Esc), Inventory (I), Map (M), Skill Tree (K), Swap Weapon (Tab), Hotbar Slots 1-6 (1-6 keys)
  - Combat group: Primary (J), Reaction (K), Quick (L), Burst (Space), Switch Row (W/S), Target (Tab), Confirm (Enter), Cancel (Backspace), Hotbar Slots 1-6 (1-6)
  - Menu group: Navigate (Arrows/WASD), Confirm (Enter), Cancel (Esc/Backspace), Tab Left/Right (Q/E)
  - All NSLOCTEXT. No raw strings.
  - BlueprintImplementableEvent: `OnLayoutReady(TArray<FVKeyboardBindingDisplay> AllBindings)`

### Task 16: VRadialMenuWidget.h/.cpp
- **ACTION**: Create both files
- **IMPLEMENT**:
  - Abstract UUserWidget
  - 8 sectors: Sector 0–5 = hotbar slots 0–5 (skills + items), Sector 6 = weapon swap, Sector 7 = cancel
  - `FVRadialSector` USTRUCT: `SectorIndex int32`, `SlotType EVHotbarSlotType`, `SlotID FName`, `DisplayLabel FText`, `bIsActive bool`
  - `OpenRadial(UVHotbarComponent*)` — builds 8 sectors from component; fires `OnRadialOpened(Sectors)`; Blueprint sets `UGameplayStatics::SetGlobalTimeDilation(World, RadialMenuTimeScaleFactor)` — NOTE IN .h COMMENT that Blueprint must set time dilation, not C++
  - `CloseRadial(bool bConfirmed)` — fires `OnRadialClosed(SelectedSectorIndex, bConfirmed)`; Blueprint restores time dilation
  - `NotifyAnalogInput(FVector2D StickInput)` — computes selected sector from angle; if new sector, fires `OnSectorHighlighted(SectorIndex)`; sector 7 (cancel) at center (magnitude < 0.3f)
  - `NotifyConfirmInput()` — calls `CloseRadial(true)` with currently highlighted sector; Blueprint then calls VHotbarComponent::UseSlot(SectorIndex) for sectors 0–5, or initiates weapon swap for sector 6
  - `GetHighlightedSectorIndex() const` → int32 (-1 = none/cancel)
  - BlueprintImplementableEvents: `OnRadialOpened(TArray<FVRadialSector> Sectors)`, `OnSectorHighlighted(int32 SectorIndex)`, `OnRadialClosed(int32 SelectedSector, bool bConfirmed)`
- **GOTCHA**: Time dilation comment in OpenRadial header doc: "Call `UGameplayStatics::SetGlobalTimeDilation(GetWorld(), RadialMenuTimeScaleFactor)` from Blueprint before calling OpenRadial. C++ does not set time dilation — it belongs to the Blueprint game loop."
- **MIRROR**: ABSTRACT_USER_WIDGET_PATTERN

### Task 17: VWeaponSwapWidget.h/.cpp
- **ACTION**: Create both files
- **IMPLEMENT**:
  - Abstract UUserWidget
  - `ShowWeaponSwap(FName OldWeaponID, FName NewWeaponID)` — stores IDs; resets FadeElapsed; fires `OnWeaponSwapShown(OldWeaponID, NewWeaponID)`; enables Tick
  - `NativeTick(const FGeometry&, float DeltaTime)` — zero-overhead guard `if (!bIsShowing) return;`; increments FadeElapsed; when FadeElapsed >= WeaponSwapWidgetFadeSeconds: sets bIsShowing=false, disables Tick, fires `OnWeaponSwapFadeComplete()`
  - `GetFadeProgress() const` → float — 0→1 over WeaponSwapWidgetFadeSeconds (Blueprint drives opacity)
  - `IsFading() const` → bool — returns bIsShowing
  - BlueprintImplementableEvents: `OnWeaponSwapShown(FName OldWeaponID, FName NewWeaponID)`, `OnWeaponSwapFadeComplete()`
  - Private: `bool bIsShowing = false`, `float FadeElapsed = 0.0f`, `FName CachedOldWeaponID`, `FName CachedNewWeaponID`
- **MIRROR**: ABSTRACT_USER_WIDGET_PATTERN

---

## Testing Strategy

### Unit Tests
| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| AssignSkill out of range | SlotIndex=4 | Warning logged, slot unchanged | Yes |
| AssignItem to skill range | SlotIndex=1 | Warning logged, slot unchanged | Yes |
| ClearSlot on weapon slot | SlotIndex=6 | Warning logged, slot unchanged | Yes |
| UseSlot when locked | Slot 7, owner Level 4 | No-op + Warning | Yes |
| UseSlot weapon mid-combat | SlotIndex=6, bIsInCombatTurn=true | Warning "Cannot swap mid-combat turn" | Yes |
| SaveToSaveGame | 8 slots assigned | HotbarData.HotbarSlots has 8 entries | No |
| LoadFromSaveGame | Save with 8 entries | Slots populated; OnHotbarSlotChanged fired x8 | No |
| LoadFromSaveGame invalid count | Save with 3 entries | IsValidIndex guard; remaining slots stay Empty | Yes |
| GetBindingsForCategory | Combat | Only combat rows returned | No |
| NotifyNewKeyPressed conflict | Key already used | OnConflictDetected fires | Yes |

### Edge Cases Checklist
- [x] SlotIndex out of range in UseSlot (0-7 guard)
- [x] Null VHotbarComponent in VHotbarWidget.NativeConstruct (graceful no-op)
- [x] Null OwnerCharacter in VHotbarComponent.BeginPlay (Error log)
- [x] WeaponSwapWidget called twice before first fade completes (reset FadeElapsed, re-fire OnWeaponSwapShown)
- [x] Radial menu opened with no hotbar component (guard null; log Warning)
- [x] Keybind reset while rebind is pending (cancel pending rebind first)
- [x] LoadFromSaveGame with 0 entries (IsValidIndex guard; all remain Empty)
- [x] UseSlot with Empty slot type (explicit no-op, no Warning — expected to be called on empty slots)

---

## Validation Commands

### Static Analysis
```bash
# UE5 project — validation is via UBT compile in the UE5 editor
# LSP diagnostics for CoreMinimal.h not found are pre-existing false positives
grep -rn "EVHotbarSlotType" Valdruun/Source/VGame/ --include="*.h"
grep -rn "FVHotbarSaveData" Valdruun/Source/VGame/ --include="*.h"
grep -rn "HotbarSlotCount" Valdruun/Source/VGame/VGameConstants.h
```
EXPECT: All types appear in correct files

### Build
```bash
# Compile via UE5 editor Tools → Compile (or Ctrl+Alt+F7)
```
EXPECT: 0 UBT errors

### Manual Validation
- [ ] VTypes.h contains `EVHotbarSlotType` and `EVKeybindCategory` in Phase 71 block
- [ ] VGameConstants.h contains `HotbarSlotCount = 8` and all Phase 71 constants
- [ ] VValdruunSaveGame.h includes VHotbarSaveData.h and has `FVHotbarSaveData HotbarData` field
- [ ] VHotbarComponent correctly reports IsSlotLocked for slot 7 at Level < 5
- [ ] VWeaponSwapWidget NativeTick disabled when not showing (bIsShowing guard)
- [ ] VRadialMenuWidget header doc clearly states Blueprint must set time dilation

---

## Acceptance Criteria
- [x] All 17 new files created + 3 existing files updated
- [x] EVHotbarSlotType and EVKeybindCategory in VTypes.h
- [x] VGameConstants Phase 71 block with all constants
- [x] FVHotbarSaveData properly included in VValdruunSaveGame.h
- [x] VHotbarComponent.UseSlot routes correctly: Skill→delegate, Item→VItemCombatUse/VInventoryComponent, Weapon→VEquipmentComponent
- [x] VWeaponSwapWidget.NativeTick zero-overhead guard
- [x] VRadialMenuWidget notes Blueprint responsibility for time dilation
- [x] VKeybindMenuWidget conflict detection fires OnConflictDetected delegate
- [x] No magic numbers — all literal values use ValdruunConstants

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VSkillStateTracker include needed in VHotbarComponent.cpp | Medium | Compile error | Forward-declare; UseSlot(Skill) fires delegate only — no direct VSkillStateTracker call |
| VItemCombatUse constructor not UGameInstanceSubsystem | Medium | Wrong instantiation | UObject — Blueprint creates instance; VHotbarComponent finds it via owner actor's components or GetWorld() lookup |
| Settings slot save/load conflicts with VFirstBootManager | Low | Data corruption | PersistHotbarNow loads full UVValdruunSaveGame from Settings slot, adds HotbarData, saves back; safe because it preserves all existing fields |
| FVHotbarSlot struct name conflicts with existing types | Low | Compile error | Check VTypes.h for existing FVHotbar* before writing |

## Notes
- The spec says `Source/Valdruun/UI/` and `Source/Valdruun/Core/` — this is WRONG. All files go under `Valdruun/Source/VGame/UI/` and `Valdruun/Source/VGame/Core/` to be compiled by UBT.
- "VSettingsSaveGame" referenced in spec does not exist as a separate class. Hotbar data is added to `UVValdruunSaveGame` and saved to `VSaveSlots::Settings` following the VFirstBootManager pattern.
- VSkillStateTracker path: `Valdruun/Source/VGame/Combat/VSkillStateTracker.h` (DO NOT RECREATE list). UseSlot for skill slots fires a delegate — no direct VSkillStateTracker call from VHotbarComponent.
- VItemCombatUse is a UObject (not UActorComponent, not UGameInstanceSubsystem). VHotbarComponent finds it via `Cast<AVBaseCharacter>(GetOwner())->FindComponentByClass<UVItemCombatUse>()` — or Blueprint passes it in. Stub it as a forward declare and log Warning if not found in exploration context.
- Confidence: **9/10** — patterns are firmly established; no new external dependencies; primary uncertainty is VItemCombatUse owner-lookup which has a safe fallback path.
