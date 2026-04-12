# Plan: Phase 71 — Hotbar & Control Layout System

## Summary
Adds a 4-slot exploration hotbar (assign and quick-use consumables from the HUD), a
companion assign-from-inventory sub-panel, and a read-only control-layout reference
screen that auto-adapts to the current input device. The hotbar persists through saves
and integrates with the existing `OnInputContextChanged` delegate (Phase 69) for
context-aware visibility.

## User Story
As a player, I want to assign consumable items to quick-use hotbar slots so that I can
use them from the exploration HUD without opening the full inventory menu, and I want a
control reference screen so I can check which buttons do what at any time.

## Problem → Solution
No quick-use mechanism exists for consumables in exploration. Players must open the full
inventory, scroll to the item, and select it manually. → A 4-slot hotbar widget on the
exploration HUD maps consumables to quick-use inputs. A complementary control-layout
screen (sourced from the existing `VPlatformHookLibrary`) gives players a full
button-reference card.

## Metadata
- **Complexity**: Medium
- **Source PRD**: N/A (phased plan doc)
- **PRD Phase**: 71
- **Estimated Files**: 10 (8 created, 2 modified)

---

## UX Design

### Before
```
┌────────────────────────────────────────┐
│  Exploration HUD — no quick-use strip  │
│  Quest tracker (35) | Subtitle (95)    │
│                                        │
│  To use an item:                       │
│  Pause → Inventory → Scroll → Select   │
└────────────────────────────────────────┘
```

### After
```
┌────────────────────────────────────────┐
│  [  ] [  ] [  ] [  ]  ← hotbar (Z 40) │
│  slot1 slot2 slot3 slot4               │
│  Quest tracker visible below           │
│                                        │
│  Pause → Controls → see full layout    │
└────────────────────────────────────────┘
```

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Exploration HUD | No quick-use | 4-slot hotbar strip | Hidden in Combat/Menu/Cutscene |
| Inventory screen | No slot assignment | "Assign to Hotbar" option | Only for Consumable items |
| Pause menu | No button reference | Controls tab | Auto-updates on device change |
| Save/load | No hotbar state | Hotbar persisted | `FVHotbarSaveData` in `FVProtagonistSaveData` |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/UI/VQuestTrackerWidget.h/.cpp` | all | Exact OnInputContextChanged bind/unbind pattern to mirror |
| P0 | `Valdruun/Source/VGame/Input/VPlayerController.h` | all | OnInputContextChanged + OnInputDeviceChanged delegate signatures |
| P0 | `Valdruun/Source/VGame/UI/VPlatformHookLibrary.h/.cpp` | all | GetButtonLabel() signature for VControlLayoutWidget |
| P1 | `Valdruun/Source/VGame/Items/VInventoryComponent.h` | all | GetAllItemsAsArray() / AddItem() / RemoveItem() |
| P1 | `Valdruun/Source/VGame/Items/VItemData.h` | all | EVItemType::Consumable filter; ItemID, DisplayName fields |
| P1 | `Valdruun/Source/VGame/Save/VValdruunSaveGame.h` | 44–131 | FVProtagonistSaveData structure — where HotbarData field goes |
| P1 | `Valdruun/Source/VGame/VGameConstants.h` | Phase 68/69 blocks | How to add a Phase 71 constants block |
| P2 | `Valdruun/Source/VGame/UI/VButtonPromptWidget.h/.cpp` | all | NativeConstruct/Destruct + HandleDeviceChanged() UFUNCTION pattern |
| P2 | `Valdruun/Source/VGame/Input/VInputConfig.h` | all | EVInputContext enum values (Exploration/Combat/Menu/Cutscene) |

## External Documentation
N/A — feature uses established internal patterns only.

---

## Patterns to Mirror

### NAMING_CONVENTION
```cpp
// SOURCE: VQuestTrackerWidget.h:1-10 (Abstract widget pattern)
UCLASS(Abstract)
class VGAME_API UVQuestTrackerWidget : public UUserWidget
{
    GENERATED_BODY()
// ...
private:
    bool bIsVisible = false;  // redundancy guard — prevents duplicate show/hide broadcasts
```

### CONTEXT_CHANGE_BINDING
```cpp
// SOURCE: VQuestTrackerWidget.cpp:NativeConstruct
// Bind OnInputContextChanged in NativeConstruct; unbind in NativeDestruct.
// UFUNCTION() macro is REQUIRED on the handler — without it AddDynamic compiles
// but silently never fires at runtime.
UFUNCTION()
void HandleInputContextChanged(EVInputContext OldContext, EVInputContext NewContext);
```

### DEVICE_CHANGE_BINDING
```cpp
// SOURCE: VButtonPromptWidget.cpp:NativeConstruct
// OnInputDeviceChanged — same bind/unbind lifecycle as OnInputContextChanged.
// CachedDevice is updated in HandleDeviceChanged before calling RefreshDisplay().
UFUNCTION()
void HandleDeviceChanged(EVInputDeviceType NewDevice);
```

### SAVE_STRUCT_PATTERN
```cpp
// SOURCE: VValdruunSaveGame.h:23-35 (FVActiveQuestSaveData)
USTRUCT(BlueprintType)
struct FVHotbarSaveData
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadWrite, Category = "Save")
    TArray<FName> SlotItemIDs;  // always 4 entries; NAME_None = empty slot
};
```

### CONSTANTS_BLOCK_PATTERN
```cpp
// SOURCE: VGameConstants.h (Phase 69 block)
// Each phase adds a clearly labelled block inside the ValdruunConstants namespace.
// ── Phase 71: Hotbar & Control Layout ──────────────────────────────────────────
constexpr int32 HotbarSlotCount              = 4;
constexpr int32 HotbarWidgetZOrder           = 40;
constexpr int32 ControlLayoutWidgetZOrder    = 65;
```

### DELEGATE_FILE_SCOPE
```cpp
// SOURCE: VPlayerController.h (Phase 68/69 pattern)
// DECLARE_DYNAMIC_MULTICAST_DELEGATE variants MUST be at file scope,
// before the UCLASS() macro.  Never inside a class body.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnHotbarSlotChanged,
    int32, SlotIndex,
    FName, ItemID      // NAME_None when slot is cleared
);
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Valdruun/Source/VGame/VGameConstants.h` | UPDATE | Phase 71 constants block |
| `Valdruun/Source/VGame/Save/VValdruunSaveGame.h` | UPDATE | `FVHotbarSaveData` struct + field on `FVProtagonistSaveData` |
| `Valdruun/Source/VGame/Characters/VHotbarComponent.h` | CREATE | 4-slot data component on protagonist |
| `Valdruun/Source/VGame/Characters/VHotbarComponent.cpp` | CREATE | Assign/use/clear/save/load logic |
| `Valdruun/Source/VGame/UI/VHotbarWidget.h` | CREATE | Exploration HUD hotbar strip |
| `Valdruun/Source/VGame/UI/VHotbarWidget.cpp` | CREATE | Context-aware show/hide + slot refresh |
| `Valdruun/Source/VGame/UI/VHotbarAssignWidget.h` | CREATE | Inventory sub-panel for assigning items to slots |
| `Valdruun/Source/VGame/UI/VHotbarAssignWidget.cpp` | CREATE | Consumable filter + slot assignment |
| `Valdruun/Source/VGame/UI/VControlLayoutWidget.h` | CREATE | Read-only button-reference screen |
| `Valdruun/Source/VGame/UI/VControlLayoutWidget.cpp` | CREATE | Layout sections built from VPlatformHookLibrary |

## NOT Building
- Any new Enhanced Input Action assets or IMC changes — input binding wiring is Blueprint's job
- Actual item effect application on hotbar use — `VItemCombatUse` handles combat; overworld use just removes the item from inventory and fires a delegate for Blueprint to play VFX
- Gamepad radial hotbar UI — 4-slot linear strip only
- Hotbar for companions — protagonist only
- Controller remapping / key rebinding — that is a future accessibility phase

---

## Step-by-Step Tasks

### Task 1: Add Phase 71 constants to VGameConstants.h
- **ACTION**: Append a Phase 71 block inside `namespace ValdruunConstants` after the Phase 69 block
- **IMPLEMENT**:
  ```cpp
  // ── Phase 71: Hotbar & Control Layout ──────────────────────────────────
  constexpr int32  HotbarSlotCount           = 4;
  constexpr int32  HotbarWidgetZOrder        = 40;
  constexpr int32  ControlLayoutWidgetZOrder = 65;
  ```
- **MIRROR**: Phase 69 constants block pattern in VGameConstants.h
- **IMPORTS**: None — already inside the namespace
- **GOTCHA**: `HotbarSlotCount = 4` — use this constant everywhere; never hardcode `4` in any loop bounds
- **VALIDATE**: File compiles with clangd; block appears after Phase 69 constants

### Task 2: Add FVHotbarSaveData to VValdruunSaveGame.h
- **ACTION**: (a) Add `FVHotbarSaveData` USTRUCT before `FVProtagonistSaveData`. (b) Add `FVHotbarSaveData HotbarData` field to `FVProtagonistSaveData`
- **IMPLEMENT**:
  ```cpp
  // After FVActiveQuestSaveData, before FVProtagonistSaveData:
  USTRUCT(BlueprintType)
  struct FVHotbarSaveData
  {
      GENERATED_BODY()

      /**
       * Item IDs assigned to each hotbar slot.
       * Always exactly HotbarSlotCount (4) entries.
       * NAME_None means the slot is empty.
       * VSaveManager restores this by calling VHotbarComponent::LoadFromSaveData().
       */
      UPROPERTY(BlueprintReadWrite, Category = "Save")
      TArray<FName> SlotItemIDs;
  };
  ```
  Then inside `FVProtagonistSaveData`, after `EquippedWeaponSlot1`:
  ```cpp
  /** The four hotbar slot assignments for quick-use consumables. */
  UPROPERTY(BlueprintReadWrite, Category = "Save")
  FVHotbarSaveData HotbarData;
  ```
- **MIRROR**: `FVActiveQuestSaveData` pattern (lines 23-35 of VValdruunSaveGame.h)
- **IMPORTS**: None (VValdruunSaveGame.h already includes CoreMinimal.h)
- **GOTCHA**: `FVHotbarSaveData` must be declared BEFORE `FVProtagonistSaveData` because the field is inline (not a pointer). Declaration order matters in C++.
- **VALIDATE**: `FVProtagonistSaveData` now has a `HotbarData` field; no forward-declare issues

### Task 3: Create VHotbarComponent.h
- **ACTION**: Create `Valdruun/Source/VGame/Characters/VHotbarComponent.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once

  #include "CoreMinimal.h"
  #include "Components/ActorComponent.h"
  #include "Save/VValdruunSaveGame.h"  // FVHotbarSaveData
  #include "VHotbarComponent.generated.h"

  // Fires whenever a slot is assigned or cleared.
  // SlotIndex: 0-3. ItemID: NAME_None when slot is cleared.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
      FOnHotbarSlotChanged, int32, SlotIndex, FName, ItemID);

  // Fires after UseItemInSlot() successfully consumes an item.
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
      FOnHotbarItemUsed, int32, SlotIndex, FName, ItemID, int32, RemainingCount);

  /**
   * UVHotbarComponent
   *
   * Manages 4 quick-use hotbar slots for the protagonist.
   * Slots store consumable item IDs by FName — the actual inventory
   * quantity lives in VInventoryComponent.
   *
   * Attach to AVProtagonist only. Serialized via FVHotbarSaveData inside
   * FVProtagonistSaveData.
   */
  UCLASS(ClassGroup = (VGame), meta = (BlueprintSpawnableComponent))
  class VGAME_API UVHotbarComponent : public UActorComponent
  {
      GENERATED_BODY()

  public:

      UVHotbarComponent();

      // ─── SLOT API ──────────────────────────────────────────────────────

      /**
       * Assign an item to a hotbar slot.
       * ItemID must be an EVItemType::Consumable item that exists in the
       * protagonist's VInventoryComponent. Fires OnHotbarSlotChanged.
       * @param SlotIndex  0–3. Logs a warning and returns false if out of range.
       * @param ItemID     FName item identifier. NAME_None clears the slot.
       * @return           True on success; false if SlotIndex invalid or item
       *                   is not in inventory.
       */
      UFUNCTION(BlueprintCallable, Category = "Hotbar")
      bool AssignItemToSlot(int32 SlotIndex, FName ItemID);

      /**
       * Attempt to use the item in the given slot from the overworld.
       * Checks the slot is not empty and the item is still in inventory.
       * Removes one copy from inventory and fires OnHotbarItemUsed.
       * If RemainingCount reaches 0, the slot is NOT auto-cleared —
       * the player decides whether to reassign or leave the slot empty
       * as a reminder to restock.
       *
       * NOTE: This function does NOT apply the item's effect.
       * Blueprint must listen to OnHotbarItemUsed and call the appropriate
       * subsystem (VStatusEffectManager, VCharacterStats, etc.) to apply effects.
       *
       * @param SlotIndex  0–3.
       * @return           True if the item was consumed; false if slot empty,
       *                   SlotIndex out of range, or item not in inventory.
       */
      UFUNCTION(BlueprintCallable, Category = "Hotbar")
      bool UseItemInSlot(int32 SlotIndex);

      /**
       * Clear a hotbar slot without consuming an item.
       * Fires OnHotbarSlotChanged(SlotIndex, NAME_None).
       * No-op if the slot is already empty.
       */
      UFUNCTION(BlueprintCallable, Category = "Hotbar")
      void ClearSlot(int32 SlotIndex);

      /**
       * Returns the ItemID assigned to this slot, or NAME_None if empty.
       */
      UFUNCTION(BlueprintPure, Category = "Hotbar")
      FName GetSlotItem(int32 SlotIndex) const;

      /** Returns true if the slot has no item assigned. */
      UFUNCTION(BlueprintPure, Category = "Hotbar")
      bool IsSlotEmpty(int32 SlotIndex) const;

      /** Returns how many of the slot's item the player currently has. 0 if empty or not found. */
      UFUNCTION(BlueprintPure, Category = "Hotbar")
      int32 GetSlotItemCount(int32 SlotIndex) const;

      // ─── PERSISTENCE ───────────────────────────────────────────────────

      /** Called by VSaveManager::CollectSaveData(). Writes hotbar state to the save struct. */
      UFUNCTION(BlueprintCallable, Category = "Hotbar|Save")
      void SaveToSaveData(FVHotbarSaveData& OutData) const;

      /** Called by VSaveManager::ApplySaveData(). Restores hotbar state from a loaded save. */
      UFUNCTION(BlueprintCallable, Category = "Hotbar|Save")
      void LoadFromSaveData(const FVHotbarSaveData& InData);

      // ─── DELEGATES ─────────────────────────────────────────────────────

      /** Broadcast when any slot is assigned or cleared. */
      UPROPERTY(BlueprintAssignable, Category = "Hotbar|Events")
      FOnHotbarSlotChanged OnHotbarSlotChanged;

      /** Broadcast when an item is successfully used from a slot. */
      UPROPERTY(BlueprintAssignable, Category = "Hotbar|Events")
      FOnHotbarItemUsed OnHotbarItemUsed;

  protected:

      virtual void BeginPlay() override;

  private:

      /**
       * The four slot assignments. Always exactly HotbarSlotCount entries.
       * Initialized to NAME_None (empty) in the constructor.
       */
      UPROPERTY()
      TArray<FName> HotbarSlots;

      /** Cached VInventoryComponent from the owning protagonist. Set in BeginPlay(). */
      UPROPERTY()
      TWeakObjectPtr<class UVInventoryComponent> CachedInventory;

      /**
       * Checks that SlotIndex is in [0, HotbarSlotCount) and logs a warning if not.
       * Returns true if valid.
       */
      bool IsValidSlotIndex(int32 SlotIndex) const;
  };
  ```
- **MIRROR**: Component pattern from VHalfRaceComponent.h; delegate file-scope pattern from VPlayerController.h
- **IMPORTS**: `CoreMinimal.h`, `Components/ActorComponent.h`, `Save/VValdruunSaveGame.h`
- **GOTCHA**: `FOnHotbarSlotChanged` and `FOnHotbarItemUsed` must appear at file scope BEFORE the UCLASS() macro
- **VALIDATE**: Header parses without clangd errors; all delegates and UPROPERTY macros are syntactically correct

### Task 4: Create VHotbarComponent.cpp
- **ACTION**: Create `Valdruun/Source/VGame/Characters/VHotbarComponent.cpp`
- **IMPLEMENT**: Full implementation with BeginPlay caching `CachedInventory`, `AssignItemToSlot` validating SlotIndex + checking inventory has item + broadcasting, `UseItemInSlot` checking slot non-empty + calling inventory RemoveItem(1) + broadcasting, `ClearSlot` with empty-check guard, `SaveToSaveData`/`LoadFromSaveData` normalizing the array to HotbarSlotCount entries
- Key details:
  - Constructor: `HotbarSlots.Init(NAME_None, ValdruunConstants::HotbarSlotCount);`
  - `BeginPlay()`: `CachedInventory = GetOwner()->FindComponentByClass<UVInventoryComponent>();`
  - `AssignItemToSlot()`: validates SlotIndex, validates ItemID != NAME_None if assigning (NAME_None is valid — it means "clear"), checks `CachedInventory->GetItemCount(ItemID) > 0`, sets slot, broadcasts
  - `GetSlotItemCount()`: `CachedInventory.IsValid() ? CachedInventory->GetItemCount(HotbarSlots[SlotIndex]) : 0`
  - `LoadFromSaveData()`: copies InData.SlotItemIDs; if saved array has fewer than HotbarSlotCount entries (old save), pads with NAME_None; if more, truncates
- **MIRROR**: VHalfRaceComponent.cpp BeginPlay caching pattern
- **IMPORTS**: `VHotbarComponent.h`, `Items/VInventoryComponent.h`, `VGameConstants.h`
- **GOTCHA**: `VInventoryComponent::GetItemCount(FName)` must exist. If it doesn't, use `GetItemsSortedByQuantity` or iterate `GetAllItemsAsArray()` instead. Check VInventoryComponent.h before assuming.
- **VALIDATE**: All methods implemented; BeginPlay caches inventory correctly

### Task 5: Create VHotbarWidget.h
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarWidget.h`
- **IMPLEMENT**: Abstract UUserWidget mirroring VQuestTrackerWidget structure, binding to both `OnHotbarSlotChanged` (from VHotbarComponent) and `OnInputContextChanged` (from VPlayerController). Key differences vs quest tracker: also refreshes count badges on slot update.
  ```cpp
  /**
   * UVHotbarWidget
   *
   * Exploration HUD strip showing 4 quick-use consumable slots.
   * Visible in Exploration context only; hidden in Combat/Menu/Cutscene.
   * Binds to VHotbarComponent::OnHotbarSlotChanged for slot icon updates
   * and VPlayerController::OnInputContextChanged for context-aware visibility.
   *
   * Blueprint must:
   *   - Implement OnSlotRefreshed(SlotIndex, ItemID, Count, bIsEmpty)
   *   - Implement OnHotbarShown() / OnHotbarHidden() for animations
   */
  UCLASS(Abstract)
  class VGAME_API UVHotbarWidget : public UUserWidget
  {
  public:
      // NativeConstruct: cache VHotbarComponent, bind both delegates, RefreshAllSlots(), sync context
      // NativeDestruct: unbind both delegates
      // RefreshAllSlots(): iterates HotbarSlotCount slots, calls RefreshSlot() for each
      // RefreshSlot(int32): reads VHotbarComponent->GetSlotItem(i), GetSlotItemCount(i), fires OnSlotRefreshed
      // HandleSlotChanged(int32, FName): calls RefreshSlot(SlotIndex)
      // HandleInputContextChanged(EVInputContext, EVInputContext): SetHotbarVisible(NewContext == Exploration)
      // SetHotbarVisible(bool): redundancy guard bIsVisible; fires OnHotbarShown/Hidden
  ```
- **MIRROR**: VQuestTrackerWidget.h exactly — same Abstract pattern, same bIsVisible guard, same UFUNCTION() requirement
- **GOTCHA**: Both `HandleSlotChanged` and `HandleInputContextChanged` MUST have `UFUNCTION()` macros. Without `UFUNCTION()` the `AddDynamic()` calls compile silently but callbacks never fire at runtime.
- **VALIDATE**: All BlueprintImplementableEvents declared; redundancy guard present; both UFUNCTION() handlers declared

### Task 6: Create VHotbarWidget.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarWidget.cpp`
- **IMPLEMENT**: NativeConstruct finds VPlayerController → cast to AVValdruunPlayerController → binds `OnInputContextChanged`; finds protagonist pawn → VHotbarComponent → binds `OnHotbarSlotChanged`; calls RefreshAllSlots(); syncs initial visibility with `GetCurrentInputContext() == EVInputContext::Exploration`. NativeDestruct: RemoveDynamic both bindings.
- Key detail: VHotbarComponent lives on the protagonist actor. Access pattern:
  ```cpp
  if (APlayerController* PC = GetOwningPlayer())
  {
      if (APawn* Pawn = PC->GetPawn())
      {
          CachedHotbar = Pawn->FindComponentByClass<UVHotbarComponent>();
      }
  }
  ```
- **MIRROR**: VQuestTrackerWidget.cpp NativeConstruct/Destruct exactly
- **IMPORTS**: `VHotbarWidget.h`, `Characters/VHotbarComponent.h`, `Input/VPlayerController.h`, `VGameConstants.h`
- **GOTCHA**: VPlayerController is `AVValdruunPlayerController` — check exact class name in VPlayerController.h before casting
- **VALIDATE**: Binds both delegates; NativeDestruct removes both; initial context sync correct

### Task 7: Create VHotbarAssignWidget.h
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarAssignWidget.h`
- **IMPLEMENT**:
  ```cpp
  /**
   * UVHotbarAssignWidget
   *
   * Inventory sub-panel that opens over (or beside) the main inventory
   * screen to let the player assign a consumable to a specific hotbar slot.
   *
   * Call OpenForSlot(int32) to set the target slot, then the widget
   * fires OnFilteredInventoryReady(Items) — an array of FVItemEntry for
   * EVItemType::Consumable items only.  Blueprint populates the item list.
   *
   * When the player selects an item, Blueprint calls NotifyItemSelected(FName)
   * which routes to VHotbarComponent::AssignItemToSlot() and closes the panel.
   */
  UCLASS(Abstract)
  class VGAME_API UVHotbarAssignWidget : public UUserWidget
  {
  public:
      /** Open the assignment panel for the given slot (0–3). */
      UFUNCTION(BlueprintCallable, Category = "Hotbar|Assign")
      void OpenForSlot(int32 SlotIndex);

      /** Called by Blueprint when the player confirms an item selection. */
      UFUNCTION(BlueprintCallable, Category = "Hotbar|Assign")
      void NotifyItemSelected(FName ItemID);

      /** Called by Blueprint to close without assigning. */
      UFUNCTION(BlueprintCallable, Category = "Hotbar|Assign")
      void NotifyCancelled();

      /**
       * Fires when OpenForSlot() builds the consumable list.
       * Blueprint should bind this to populate the item selection list.
       *
       * NOTE: C++ fires this with an empty array and a log message.
       * Blueprint must resolve FVItemEntry.ItemID → UVItemData* via VDataRegistry
       * to get DisplayName and Count for each entry. This is the same
       * Blueprint-delegation boundary used by VEquipmentWidget::BuildFilteredInventory().
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar|Assign")
      void OnFilteredInventoryReady(const TArray<FVItemEntry>& ConsumableItems, int32 TargetSlotIndex);

      /** Fires when an item is successfully assigned. Blueprint can close the panel. */
      UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar|Assign")
      void OnItemAssigned(int32 SlotIndex, FName ItemID);

      /** Fires when the player cancels. Blueprint closes the panel. */
      UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar|Assign")
      void OnAssignCancelled();

  private:
      int32 TargetSlotIndex = 0;
      TWeakObjectPtr<UVHotbarComponent> CachedHotbar;
      TWeakObjectPtr<UVInventoryComponent> CachedInventory;
  };
  ```
- **MIRROR**: VEquipmentWidget BuildFilteredInventory delegation pattern — C++ fires the BIE with an empty array; Blueprint does the DataAsset resolution
- **IMPORTS**: `VTypes.h` (FVItemEntry), `CoreMinimal.h`, `Blueprint/UserWidget.h`
- **GOTCHA**: `FVItemEntry` lives in `VTypes.h` (added in Phase 68) — include `VTypes.h`, not `VInventoryComponent.h`
- **VALIDATE**: OnFilteredInventoryReady declared as BIE; TargetSlotIndex cached correctly

### Task 8: Create VHotbarAssignWidget.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VHotbarAssignWidget.cpp`
- **IMPLEMENT**:
  - `OpenForSlot(int32)`: caches TargetSlotIndex; finds VHotbarComponent + VInventoryComponent via GetOwningPlayer()->GetPawn(); calls `GetAllItemsAsArray()` on inventory; logs note that Blueprint must filter by Consumable type via DataRegistry; fires `OnFilteredInventoryReady(AllItems, TargetSlotIndex)` — Blueprint filters to Consumable, C++ passes all items to avoid DataRegistry dependency
  - `NotifyItemSelected(FName)`: calls `CachedHotbar->AssignItemToSlot(TargetSlotIndex, ItemID)`; on success fires `OnItemAssigned(TargetSlotIndex, ItemID)`; on failure logs Warning
  - `NotifyCancelled()`: fires `OnAssignCancelled()`
- **MIRROR**: VEquipmentWidget::BuildFilteredInventory() Blueprint-delegation rationale
- **IMPORTS**: `VHotbarAssignWidget.h`, `Characters/VHotbarComponent.h`, `Items/VInventoryComponent.h`, `Items/VItemData.h`
- **GOTCHA**: Do NOT call VDataRegistry from C++ to filter by type — DataAsset lookup requires the async pipeline available in Blueprint. Pass all items; Blueprint filters. Same approach as VEquipmentWidget (Phase 58).
- **VALIDATE**: OpenForSlot correctly fires BIE; NotifyItemSelected calls AssignItemToSlot

### Task 9: Create VControlLayoutWidget.h
- **ACTION**: Create `Valdruun/Source/VGame/UI/VControlLayoutWidget.h`
- **IMPLEMENT**:
  ```cpp
  /**
   * FVControlRow
   * One action-to-button mapping row in the control layout screen.
   */
  USTRUCT(BlueprintType)
  struct FVControlRow
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly, Category = "Controls")
      FText ActionDisplayName;   // e.g. "Confirm", "Use Item", "Open Map"
      UPROPERTY(BlueprintReadOnly, Category = "Controls")
      FText ButtonLabel;         // e.g. "A", "Cross", "Enter"
  };

  /**
   * FVControlLayoutSection
   * A named group of control rows (e.g. "Exploration", "Combat").
   */
  USTRUCT(BlueprintType)
  struct FVControlLayoutSection
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly, Category = "Controls")
      FText SectionTitle;
      UPROPERTY(BlueprintReadOnly, Category = "Controls")
      TArray<FVControlRow> Rows;
  };

  /**
   * UVControlLayoutWidget
   *
   * Read-only button-reference screen. Shows all mapped actions for the
   * current input device, grouped by context (Exploration / Combat / Menu / Universal).
   * Sources button labels from UVPlatformHookLibrary::GetButtonLabel().
   * Auto-refreshes when VPlayerController::OnInputDeviceChanged fires.
   */
  UCLASS(Abstract)
  class VGAME_API UVControlLayoutWidget : public UUserWidget
  {
  public:
      // NativeConstruct: cache VPC, bind OnInputDeviceChanged, call PopulateLayout()
      // NativeDestruct: unbind OnInputDeviceChanged
      // PopulateLayout(): builds 4 FVControlLayoutSection entries; fires OnLayoutReady(Sections)
      // HandleDeviceChanged(EVInputDeviceType): calls PopulateLayout()

      /** Force a layout refresh for the given device type. Blueprint can call this. */
      UFUNCTION(BlueprintCallable, Category = "Controls")
      void PopulateLayout();

      /** Returns the cached device type used for the last PopulateLayout() call. */
      UFUNCTION(BlueprintPure, Category = "Controls")
      EVInputDeviceType GetCurrentDevice() const { return CachedDevice; }

      /** Fired when PopulateLayout() completes with the full section data. */
      UFUNCTION(BlueprintImplementableEvent, Category = "Controls")
      void OnLayoutReady(const TArray<FVControlLayoutSection>& Sections, EVInputDeviceType DeviceType);

  private:
      UFUNCTION()
      void HandleDeviceChanged(EVInputDeviceType NewDevice);

      EVInputDeviceType CachedDevice = EVInputDeviceType::KeyboardMouse;

      // Builds one FVControlRow for the given action name using VPlatformHookLibrary.
      FVControlRow BuildRow(const FString& ActionName, const FText& DisplayName) const;
  };
  ```
- **MIRROR**: `VButtonPromptWidget.h` — HandleDeviceChanged() UFUNCTION pattern; same bind in NativeConstruct
- **IMPORTS**: `CoreMinimal.h`, `Blueprint/UserWidget.h`, `VTypes.h` (EVInputDeviceType), `VPlatformHookLibrary.h`
- **GOTCHA**: `FVControlLayoutSection` and `FVControlRow` must be declared at file scope, BEFORE the UCLASS() — they are used as BIE parameters
- **VALIDATE**: Both structs declared; HandleDeviceChanged has UFUNCTION(); OnLayoutReady declared as BIE

### Task 10: Create VControlLayoutWidget.cpp
- **ACTION**: Create `Valdruun/Source/VGame/UI/VControlLayoutWidget.cpp`
- **IMPLEMENT**: NativeConstruct caches VPC, binds HandleDeviceChanged, reads `GetCurrentInputDevice()` for CachedDevice, calls PopulateLayout(). NativeDestruct removes binding. `PopulateLayout()` builds 4 sections:

  **Section 1 — Exploration**:
  - "Use Skill Tree" → GetButtonLabel(this, "SwitchRowDown", CachedDevice) ← wait, actually the actions in VPlatformHookLibrary are the 11 it already knows. Let me use the ones that exist: Interact, OpenMenu — and add custom display names. For actions not in VPlatformHookLibrary's table, the label will return empty FText which we handle gracefully.
  - Actually: use the 11 actions from VPlatformHookLibrary for what's relevant per section. For actions not in the table, the widget shows the action name with a fallback note.

  **Sections** (using only the 11 actions from VPlatformHookLibrary):
  - Exploration: Interact → "Interact with NPC/Object"; OpenMenu → "Pause Menu"; Skip → "Skip Dialogue"
  - Combat: PrimaryAction → "Primary Skill"; ReactionAction → "Reaction Skill"; QuickAction → "Quick Action"; TriggerBurst → "Burst Phase"; SwitchRowForward → "Move Forward Row"; SwitchRowBack → "Move Back Row"; Confirm → "Confirm"; Cancel → "Cancel"
  - Menu: Confirm → "Confirm Selection"; Cancel → "Go Back"; OpenMenu → "Close Menu"
  - Universal: Confirm → "Confirm"; Cancel → "Cancel"; Skip → "Skip"

  `BuildRow(ActionName, DisplayName)`:
  ```cpp
  FVControlRow UVControlLayoutWidget::BuildRow(const FString& ActionName, const FText& DisplayName) const
  {
      FVControlRow Row;
      Row.ActionDisplayName = DisplayName;
      Row.ButtonLabel = UVPlatformHookLibrary::GetButtonLabel(this, ActionName, CachedDevice);
      // If label is empty, show "—" as a readable fallback instead of a blank cell.
      if (Row.ButtonLabel.IsEmpty())
      {
          Row.ButtonLabel = FText::FromString(TEXT("—"));
      }
      return Row;
  }
  ```
- **MIRROR**: VPlatformHookLibrary::GetButtonLabel() call pattern from VPlatformHookLibrary.cpp
- **IMPORTS**: `VControlLayoutWidget.h`, `VPlatformHookLibrary.h`, `Input/VPlayerController.h`, `Kismet/GameplayStatics.h`
- **GOTCHA**: VPlatformHookLibrary::GetButtonLabel() requires a `WorldContextObject` (first param). Pass `this` from within the UUserWidget method.
- **VALIDATE**: PopulateLayout() fires OnLayoutReady with 4 sections; BuildRow() handles empty labels gracefully

---

## Testing Strategy

### Unit Tests
N/A — UE5 UActorComponent and UUserWidget systems require Blueprint/runtime testing; no GoogleTest harness for UMG or ActorComponent logic.

### Edge Cases Checklist
- [ ] Slot index out of range (0-3): `IsValidSlotIndex()` logs Warning + returns false; no crash
- [ ] Use item when count = 0 (item was consumed elsewhere): `VInventoryComponent::RemoveItem` fails; `UseItemInSlot` returns false; slot NOT auto-cleared
- [ ] Load save with fewer than 4 slots (old save): `LoadFromSaveData()` pads to HotbarSlotCount with NAME_None
- [ ] Load save with NAME_None slot: renders as empty slot (no crash on GetSlotItemCount)
- [ ] OnInputDeviceChanged fires before NativeConstruct: CachedDevice defaults to KeyboardMouse; first PopulateLayout in NativeConstruct uses correct device from GetCurrentInputDevice()
- [ ] Widget destroyed while timer running: NativeDestruct unbinds delegates; no dangling callbacks
- [ ] VHotbarComponent is null (widget on non-protagonist pawn): Warn + graceful no-op in RefreshAllSlots

---

## Validation Commands

### Static Analysis
```bash
# clangd false positives (CoreMinimal.h, UCLASS etc.) are pre-existing UE5 issues — not real errors.
# Real errors are: undeclared identifiers, missing includes, mismatched param types.
grep -r "UVHotbarComponent\|UVHotbarWidget\|UVHotbarAssignWidget\|UVControlLayoutWidget" \
    Valdruun/Source/VGame/ --include="*.h" --include="*.cpp" -l
```
EXPECT: 10 files listed

### Unit Tests
N/A — UE5 widget/component testing is runtime-only.

### Build
Not verifiable locally — requires UBT to compile UE5 modules.

### Manual Validation (Blueprint required)
- [ ] Create `BP_VHotbarComponent` (child of UVHotbarComponent); attach to BP_VProtagonist
- [ ] Hotbar strip appears in exploration; hides on combat/menu/cutscene context change
- [ ] Assign consumable to slot via VHotbarAssignWidget; slot icon + count updates
- [ ] Use slot item: count decrements; OnHotbarItemUsed fires
- [ ] Open Controls screen from pause menu; labels match current device
- [ ] Save game; reload; hotbar slots restored correctly

---

## Acceptance Criteria
- [ ] All 10 tasks completed
- [ ] VHotbarComponent saves/loads via FVHotbarSaveData on FVProtagonistSaveData
- [ ] VHotbarWidget hides in all non-Exploration contexts
- [ ] VHotbarAssignWidget correctly delegates inventory resolution to Blueprint (Consumable filter)
- [ ] VControlLayoutWidget auto-refreshes on device change
- [ ] No hardcoded `4` — all slot loops use `ValdruunConstants::HotbarSlotCount`
- [ ] All UFUNCTION() macros present on AddDynamic callback targets
- [ ] BuildRow() never crashes on unknown action names (returns "—" fallback)

## Completion Checklist
- [ ] Code follows discovered delegate bind/unbind patterns
- [ ] Error handling: all null-guard failures use UE_LOG(LogTemp, Warning, ...)
- [ ] No per-frame polling — all updates driven by delegates
- [ ] Self-contained — no questions needed during implementation

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| `VInventoryComponent::GetItemCount(FName)` doesn't exist | Low | Medium | Use `GetAllItemsAsArray()` + linear scan as fallback |
| `VPlayerController` class name differs from `AVValdruunPlayerController` | Low | Low | Read VPlayerController.h header before casting |
| FVItemEntry not in VTypes.h (moved) | Very Low | Low | Verify include path before writing VHotbarAssignWidget.h |

## Notes
- `VHotbarAssignWidget::OnFilteredInventoryReady` fires with ALL inventory items (not filtered) — Blueprint filters by `ItemType == Consumable` via `UVDataRegistry`. This mirrors the established `VEquipmentWidget::BuildFilteredInventory()` Blueprint-delegation boundary from Phase 58. The comment in the .cpp must explain this pattern clearly.
- The hotbar does NOT integrate with `VItemCombatUse` (Phase 64). Combat item use goes through the battle manager's existing item-use flow. `UseItemInSlot()` is strictly for overworld/exploration use.
- `VControlLayoutWidget` sources its 11 action labels from `VPlatformHookLibrary`'s existing table — no new actions are added. Future phases can extend the table in VPlatformHookLibrary.cpp.
- **Blueprint setup summary**: (1) BP_VHotbarComponent on BP_VProtagonist. (2) BP_VHotbarWidget (child of Abstract, ZOrder 40) added by VHUD on exploration begin. (3) BP_VHotbarAssignWidget opened from inventory screen "Assign" button. Implement `OnFilteredInventoryReady` to filter items by Consumable type using VDataRegistry. (4) BP_VControlLayoutWidget (ZOrder 65) in pause menu Controls tab; implement `OnLayoutReady` to build section UI from the data.
```
