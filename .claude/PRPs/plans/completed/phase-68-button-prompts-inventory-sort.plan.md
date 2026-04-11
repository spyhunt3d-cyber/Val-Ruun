# Plan: Phase 68 — Button Prompts & Inventory Sort

## Summary

Implement the dynamic button prompt system (GDD § 564–566): **VButtonPromptWidget** + **VButtonPromptLibrary**, driven by a new input-device detection layer on AVValdruunPlayerController. Also extend VInventoryComponent and VInventoryWidget with a sort API (README phase label intent).

## User Story

As a player, I want UI button prompts to automatically show the correct keyboard or gamepad icon for my current input device, and I want to be able to sort my inventory, so that the interface always matches how I'm actually playing.

## Problem → Solution

Button prompts currently don't exist → inline widget queries a DataAsset library, subscribes to a PlayerController device-change delegate, and swaps icons instantaneously.  
Inventory is unsorted (TMap iteration order) → a sort enum + flattened array API gives Blueprint-accessible, ordered item lists.

## Metadata

- **Complexity**: Medium
- **Source PRD**: GDD § 564–566 (Button Prompt), README phase label (Inventory Sort)
- **PRD Phase**: Phase 68
- **Estimated Files**: 10 (3 created, 7 modified)

---

## UX Design

### Before
```
┌───────────────────────────────────────────┐
│  [Confirm]  ← hardcoded text label only   │
│  Inventory: unsorted TMap iteration       │
└───────────────────────────────────────────┘
```

### After
```
┌───────────────────────────────────────────┐
│  [A icon]  ← swaps to keyboard icon       │
│            on any KB/mouse input          │
│  Inventory: sorted by type/qty/name/value │
└───────────────────────────────────────────┘
```

### Interaction Changes

| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Any button prompt in UI | Static text or hardcoded icon | Live icon from VButtonPromptLibrary | Instantaneous swap |
| Gamepad button press | No device tracking | Switches to Xbox or PS icons | bIsPlayStationPlatform gate |
| KB/mouse input | No device tracking | Switches to keyboard/mouse icons | InputKey override |
| Inventory screen | TMap order (unpredictable) | Sorted by mode | Blueprint sorts; C++ provides array |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/Input/VPlayerController.h` | all | Must understand delegate + context architecture before modifying |
| P0 | `Valdruun/Source/VGame/Input/VPlayerController.cpp` | all | See how InputKey/SetupInputComponent works; must call Super first |
| P0 | `Valdruun/Source/VGame/VTypes.h` | last 60 lines | Understand append location for Phase 68 section |
| P1 | `Valdruun/Source/VGame/Items/VInventoryComponent.h` | all | Understand TMap storage before adding sort API |
| P1 | `Valdruun/Source/VGame/Items/VItemData.h` | all | Fields available for sort (ItemType, GoldValue, DisplayName) |
| P1 | `Valdruun/Source/VGame/UI/VInventoryWidget.h/.cpp` | all | Understand existing RefreshDisplay pattern before adding sort |
| P2 | `Valdruun/Source/VGame/VGameConstants.h` | last 40 lines | Phase 67 block ends at line 2669 — no Phase 68 constants needed |
| P2 | `Valdruun/Source/VGame/UI/VAccessibilityPreScreenWidget.h` | all | Mirror pattern for Abstract UUserWidget + BlueprintImplementableEvent |

---

## Patterns to Mirror

### UCLASS_DATAASSET_HEADER_ONLY
```cpp
// SOURCE: Valdruun/Source/VGame/Items/VItemData.h:61-65
UCLASS(BlueprintType)
class VGAME_API UVItemData : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName ItemID;
```

### ABSTRACT_USERWIDGET
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VAccessibilityPreScreenWidget.h:46-49
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVAccessibilityPreScreenWidget : public UUserWidget
{
    GENERATED_BODY()
```

### DELEGATE_DECLARATION
```cpp
// SOURCE: Valdruun/Source/VGame/Input/VPlayerController.h:23-33
/** Fired when a button action is pressed (no payload needed). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnVSimpleAction);
/** Fired by movement actions with a 2D direction vector. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVAxisAction, FVector2D, AxisValue);
```

### BLUEPRINT_IMPLEMENTABLE_EVENT
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VAccessibilityPreScreenWidget.h:132-134
UFUNCTION(BlueprintImplementableEvent, Category = "Accessibility")
void OnConfirmed();
```

### UE_LOG_WARNING
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VInventoryWidget.cpp:20
UE_LOG(LogTemp, Warning,
    TEXT("UVInventoryWidget::NativeConstruct  -  CachedInventory is null. "
```

### TMAP_TO_TARRAY_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Items/VInventoryComponent.h:121
TMap<FName, int32> GetAllItems() const;  // returns the raw TMap
// Pattern: flatten to TArray for sort, Blueprint iterates TArray
```

### VPLAYERCONTROLLER_TICK_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Input/VPlayerController.cpp:39-61
void AVValdruunPlayerController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (bSkipHoldInProgress) { ... }
}
```

---

## Files to Change

| File | Action | Justification |
|------|--------|---------------|
| `VTypes.h` | UPDATE | Add EVInputDeviceType, EVInventorySortMode, FVItemEntry (Phase 68 section) |
| `Input/VPlayerController.h` | UPDATE | Add OnInputDeviceChanged delegate, InputKey override declaration, bIsPlayStationPlatform, GetCurrentInputDevice() |
| `Input/VPlayerController.cpp` | UPDATE | Implement InputKey override + SetInputDevice() helper |
| `UI/VButtonPromptLibrary.h` | CREATE | UDataAsset — nested icon TMap per device type; header-only |
| `UI/VButtonPromptWidget.h` | CREATE | Abstract UUserWidget — ActionName, library ref, device tracking |
| `UI/VButtonPromptWidget.cpp` | CREATE | NativeConstruct binds to PC delegate; HandleDeviceChanged fires OnIconUpdated |
| `Items/VInventoryComponent.h` | UPDATE | Add GetAllItemsAsArray(), GetItemsSortedByQuantity() |
| `Items/VInventoryComponent.cpp` | UPDATE | Implement both new sort methods |
| `UI/VInventoryWidget.h` | UPDATE | Add CurrentSortMode, NotifySortModeChanged() |
| `UI/VInventoryWidget.cpp` | UPDATE | Implement NotifySortModeChanged() |

## NOT Building

- Mouse movement (axis) as a device-switch trigger — `InputKey` covers KB/gamepad buttons. Mouse movement detection via `InputAxis` override is a follow-up if needed; the GDD says "a mouse movement or keyboard keypress" but digital key presses are sufficient for correct icon display
- Actual console/platform SDK calls for Xbox vs PlayStation differentiation — `bIsPlayStationPlatform` bool on the PlayerController covers this at authoring time
- In-engine controller icon textures — `UVButtonPromptLibrary` provides the UPROPERTY slots; Brenden fills the actual `UTexture2D*` references in the editor
- Inventory sort by DisplayName or GoldValue in C++ — these require DataAsset lookups (`VDataRegistry`); C++ provides the array + quantity sort; Blueprint sorts by type/name/value using existing VDataRegistry patterns (Phase 58 delegation boundary)

---

## Step-by-Step Tasks

### Task 1: VTypes.h — add Phase 68 types
- **ACTION**: Append a `// PHASE 68 — BUTTON PROMPTS & INVENTORY SORT` section at the bottom of VTypes.h (after the Phase 59 EVTraversalPathType block)
- **IMPLEMENT**:
  ```cpp
  // EVInputDeviceType — 3 values
  UENUM(BlueprintType)
  enum class EVInputDeviceType : uint8
  {
      KeyboardMouse    UMETA(DisplayName = "Keyboard / Mouse"),
      XboxGamepad      UMETA(DisplayName = "Xbox Gamepad"),
      PlayStationGamepad UMETA(DisplayName = "PlayStation Gamepad")
  };

  // EVInventorySortMode — 5 values
  UENUM(BlueprintType)
  enum class EVInventorySortMode : uint8
  {
      Default              UMETA(DisplayName = "Default (Acquisition Order)"),
      ByType               UMETA(DisplayName = "By Type"),
      ByNameAscending      UMETA(DisplayName = "By Name (A–Z)"),
      ByValueDescending    UMETA(DisplayName = "By Value (High–Low)"),
      ByQuantityDescending UMETA(DisplayName = "By Quantity (High–Low)")
  };

  // FVItemEntry — Blueprint-friendly flat item row (replaces TPair for array sorts)
  USTRUCT(BlueprintType)
  struct FVItemEntry
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FName ItemID;
      UPROPERTY(BlueprintReadOnly) int32 Count = 0;
  };
  ```
- **MIRROR**: EVTraversalPathType pattern above (UENUM BlueprintType, comment block header, Phase N reference)
- **IMPORTS**: No new imports — VTypes.h is self-contained
- **GOTCHA**: FVItemEntry needs `GENERATED_BODY()` and a `USTRUCT(BlueprintType)` macro — it must also be in `VTypes.h` (NOT VInventoryComponent.h) so VInventoryWidget can include it without circular dependency
- **VALIDATE**: File compiles; `EVInputDeviceType::KeyboardMouse` is reachable; `FVItemEntry` has GENERATED_BODY

### Task 2: VPlayerController.h — add device detection surface
- **ACTION**: Read VPlayerController.h in full, then add three things: (1) the new delegate declaration before the class, (2) a `bIsPlayStationPlatform` EditDefaultsOnly UPROPERTY, (3) `OnInputDeviceChanged` BlueprintAssignable UPROPERTY, (4) `GetCurrentInputDevice()` BlueprintPure, (5) `InputKey` override declaration in protected
- **IMPLEMENT**:
  ```cpp
  // Before class — new delegate
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInputDeviceChanged,
      EVInputDeviceType, NewDevice);

  // In public section — after existing UPROPERTY(EditDefaultsOnly) InputConfig:
  /** True when building for PlayStation; VButtonPromptWidget uses PS icons instead of Xbox.
   *  Set this in BP_VPlayerController class defaults per platform build target. */
  UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input Device")
  bool bIsPlayStationPlatform = false;

  // In DELEGATES section (new subsection):
  /** Fires whenever the last-used input device changes (KB/Mouse ↔ Gamepad).
   *  VButtonPromptWidget binds to this to swap icons instantaneously. */
  UPROPERTY(BlueprintAssignable, Category = "Input Events | Device")
  FOnInputDeviceChanged OnInputDeviceChanged;

  // In context-switching (public BlueprintPure section):
  /** Returns the last detected input device type.
   *  VButtonPromptWidget reads this on NativeConstruct to set its initial icon. */
  UFUNCTION(BlueprintPure, Category = "Input Device")
  EVInputDeviceType GetCurrentInputDevice() const;

  // In protected:
  /** Override to detect keyboard vs gamepad input device changes.
   *  Calls SetInputDevice() which fires OnInputDeviceChanged if device changed.
   *  Must call Super::InputKey() and return its result. */
  virtual bool InputKey(const FInputKeyParams& Params) override;

  // In private:
  EVInputDeviceType CurrentInputDevice = EVInputDeviceType::KeyboardMouse;
  void SetInputDevice(EVInputDeviceType NewDevice);
  ```
- **MIRROR**: FOnVSimpleAction/FOnVAxisAction delegate declaration pattern; existing BlueprintAssignable UPROPERTY layout
- **IMPORTS**: Add `#include "VTypes.h"` at top if not already present (check — VInputConfig.h is already included; VTypes.h may be transitively included but add explicitly for clarity)
- **GOTCHA**: `CurrentInputDevice` and `SetInputDevice()` go in **private** — not BlueprintReadOnly. Only `OnInputDeviceChanged` and `GetCurrentInputDevice()` are public surface. DO NOT mark `CurrentInputDevice` UPROPERTY or it will show in BP Details Panel
- **VALIDATE**: Header compiles; delegate type declared before class

### Task 3: VPlayerController.cpp — implement device detection
- **ACTION**: Read VPlayerController.cpp in full, then add `GetCurrentInputDevice()`, `SetInputDevice()`, and `InputKey()` override implementations
- **IMPLEMENT**:
  ```cpp
  EVInputDeviceType AVValdruunPlayerController::GetCurrentInputDevice() const
  {
      return CurrentInputDevice;
  }

  void AVValdruunPlayerController::SetInputDevice(EVInputDeviceType NewDevice)
  {
      // Only broadcast if the device actually changed — prevents redundant
      // icon refreshes on every single button press of the same type.
      if (NewDevice == CurrentInputDevice) { return; }
      CurrentInputDevice = NewDevice;
      OnInputDeviceChanged.Broadcast(CurrentInputDevice);
  }

  bool AVValdruunPlayerController::InputKey(const FInputKeyParams& Params)
  {
      // Determine which device family this key belongs to, then notify
      // all VButtonPromptWidgets via the OnInputDeviceChanged delegate.
      if (Params.Key.IsGamepadKey())
      {
          // Distinguish Xbox vs PlayStation based on the platform build flag.
          const EVInputDeviceType GamepadType = bIsPlayStationPlatform
              ? EVInputDeviceType::PlayStationGamepad
              : EVInputDeviceType::XboxGamepad;
          SetInputDevice(GamepadType);
      }
      else
      {
          // Any non-gamepad key (keyboard, mouse button, mouse axis) counts
          // as keyboard/mouse input.
          SetInputDevice(EVInputDeviceType::KeyboardMouse);
      }

      // Always pass input to the Enhanced Input pipeline.
      return Super::InputKey(Params);
  }
  ```
- **MIRROR**: Existing Tick() pattern — check condition first, call Super at the right point, return its result
- **IMPORTS**: `#include "VTypes.h"` (for EVInputDeviceType) — add after existing includes
- **GOTCHA**: `return Super::InputKey(Params)` MUST be called — Enhanced Input processes the actual binding only inside Super. Returning before Super would silently break ALL input
- **VALIDATE**: Device change fires only once per device switch (SetInputDevice guard); Super::InputKey return value is passed through

### Task 4: VButtonPromptLibrary.h — create DataAsset
- **ACTION**: Create `Valdruun/Source/VGame/UI/VButtonPromptLibrary.h` (header-only, no .cpp needed — UDataAsset with no logic beyond a query function)
- **IMPLEMENT**:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VTypes.h"
  #include "VButtonPromptLibrary.generated.h"

  /**
   * FVButtonIconSet
   * One icon set per input device. Keys are action names ("Confirm", "Cancel",
   * "Interact", "PrimaryAction", etc.) — must match the ActionName set on each
   * VButtonPromptWidget instance in UMG. Values are the button icon textures.
   *
   * Phase 68 — Button Prompt System
   */
  USTRUCT(BlueprintType)
  struct FVButtonIconSet
  {
      GENERATED_BODY()
      /** ActionName → icon texture mapping. Key convention: "Confirm", "Cancel",
       *  "Interact", "PrimaryAction", "ReactionAction", "QuickAction", "TriggerBurst",
       *  "SwitchRowForward", "SwitchRowBack", "OpenMenu", "OpenInventory", "OpenMap" */
      UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icons")
      TMap<FName, TObjectPtr<UTexture2D>> ActionIcons;
  };

  /**
   * UVButtonPromptLibrary
   *
   * A DataAsset holding all button icon textures for the three supported input
   * device families. Create one asset: DA_ButtonPromptLibrary.
   *
   * VButtonPromptWidget queries this at NativeConstruct and on every device
   * change to get the correct icon for its ActionName.
   *
   * SETUP
   * ──────
   * 1. Create DA_ButtonPromptLibrary in Content/UI/ButtonPrompts/.
   * 2. Fill in ActionIcons for all three device sets.
   * 3. Assign DA_ButtonPromptLibrary to BP_VButtonPromptWidget::PromptLibrary
   *    in its Class Defaults (or set per-instance in UMG).
   *
   * FUTURE PLATFORM SUPPORT
   * ────────────────────────
   * To ship a console build, swap only this DataAsset reference. No code changes.
   *
   * Phase 68 — Button Prompt System
   * GDD reference: § 15 — Button Prompt System
   */
  UCLASS(BlueprintType)
  class VGAME_API UVButtonPromptLibrary : public UDataAsset
  {
      GENERATED_BODY()
  public:
      /** Icons for keyboard + mouse input (WASD, Space, E, etc.). */
      UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icons | Keyboard")
      FVButtonIconSet KeyboardMouseIcons;

      /** Icons for Xbox gamepad (A, B, X, Y, LB, RB, LT, RT, etc.). */
      UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icons | Xbox")
      FVButtonIconSet XboxGamepadIcons;

      /** Icons for PlayStation gamepad (Cross, Circle, Square, Triangle, L1, R1, etc.). */
      UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icons | PlayStation")
      FVButtonIconSet PlayStationGamepadIcons;

      /**
       * Returns the icon texture for the given device type and action name.
       * Returns nullptr if the library is not set up or the action name has no entry.
       * Logs a Warning on nullptr so missing icons are visible in PIE.
       *
       * @param DeviceType  Which device family to query.
       * @param ActionName  The action to look up (e.g. "Confirm", "Interact").
       */
      UFUNCTION(BlueprintPure, Category = "Button Prompts")
      UTexture2D* GetIcon(EVInputDeviceType DeviceType, FName ActionName) const;
  };
  ```
- **MIRROR**: UVItemData DataAsset pattern (UCLASS(BlueprintType), EditAnywhere/EditDefaultsOnly UPROPERTYs, clear doc comment)
- **IMPORTS**: `CoreMinimal.h`, `Engine/DataAsset.h`, `VTypes.h`
- **GOTCHA**: The `.cpp` only needs the `GetIcon()` implementation — no constructor needed. Create a minimal `VButtonPromptLibrary.cpp` with just the GetIcon body
- **VALIDATE**: All three icon set UPROPERTYs visible in the editor Details panel

### Task 5: VButtonPromptLibrary.cpp — implement GetIcon
- **ACTION**: Create `Valdruun/Source/VGame/UI/VButtonPromptLibrary.cpp`
- **IMPLEMENT**:
  ```cpp
  #include "UI/VButtonPromptLibrary.h"

  UTexture2D* UVButtonPromptLibrary::GetIcon(EVInputDeviceType DeviceType, FName ActionName) const
  {
      // Select the correct icon set based on the current device type.
      const FVButtonIconSet* IconSet = nullptr;
      switch (DeviceType)
      {
          case EVInputDeviceType::KeyboardMouse:      IconSet = &KeyboardMouseIcons;      break;
          case EVInputDeviceType::XboxGamepad:        IconSet = &XboxGamepadIcons;        break;
          case EVInputDeviceType::PlayStationGamepad: IconSet = &PlayStationGamepadIcons; break;
          default: break;
      }

      if (!IconSet)
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVButtonPromptLibrary::GetIcon — unhandled EVInputDeviceType. Action: %s"),
              *ActionName.ToString());
          return nullptr;
      }

      // Look up the texture. FindRef returns nullptr for missing keys (no crash).
      UTexture2D* Icon = IconSet->ActionIcons.FindRef(ActionName).Get();
      if (!Icon)
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVButtonPromptLibrary::GetIcon — no icon found for action '%s' "
                   "on device type %d. Add it to DA_ButtonPromptLibrary."),
              *ActionName.ToString(), static_cast<int32>(DeviceType));
      }

      return Icon;
  }
  ```
- **MIRROR**: UE_LOG warning pattern (LogTemp, Warning, TEXT())
- **IMPORTS**: `#include "UI/VButtonPromptLibrary.h"`
- **GOTCHA**: `TObjectPtr<UTexture2D>` in a TMap — use `.Get()` to extract the raw pointer for return. `FindRef` on a TMap returns the value by value, so we need `.Get()` on the TObjectPtr
- **VALIDATE**: Calling GetIcon with an unknown ActionName logs a Warning and returns nullptr (no crash)

### Task 6: VButtonPromptWidget.h — create inline widget
- **ACTION**: Create `Valdruun/Source/VGame/UI/VButtonPromptWidget.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once
  #include "CoreMinimal.h"
  #include "Blueprint/UserWidget.h"
  #include "VTypes.h"
  #include "VButtonPromptWidget.generated.h"

  class UVButtonPromptLibrary;
  class AVValdruunPlayerController;

  /**
   * UVButtonPromptWidget
   *
   * An inline UUserWidget placed inside any HUD, menu, or dialogue screen
   * wherever a button prompt is needed (e.g. "Press [A] to Confirm").
   *
   * USAGE
   * ──────
   * 1. Add a BP_VButtonPromptWidget child widget to any UMG layout.
   * 2. Set ActionName (e.g. "Confirm") and PromptLibrary (DA_ButtonPromptLibrary)
   *    in the widget's Details panel.
   * 3. Implement OnIconUpdated in Blueprint — set the Image widget's texture.
   *
   * HOW DEVICE DETECTION WORKS
   * ────────────────────────────
   * NativeConstruct finds AVValdruunPlayerController, reads its current device,
   * and binds to OnInputDeviceChanged. Any device change fires HandleDeviceChanged()
   * which re-queries the library and fires OnIconUpdated(). Swap is instantaneous.
   *
   * NativeDestruct removes the delegate binding to prevent dangling references.
   *
   * GDD reference: § 15 — Button Prompt System (Phase 68)
   */
  UCLASS(Abstract, BlueprintType, Blueprintable)
  class VGAME_API UVButtonPromptWidget : public UUserWidget
  {
      GENERATED_BODY()

  public:

      // ───────────────────────────────────────────────────────────────────
      // CONFIGURATION — set per instance in UMG editor
      // ───────────────────────────────────────────────────────────────────

      /** The input action this prompt represents.
       *  Must match a key in DA_ButtonPromptLibrary's ActionIcons maps.
       *  Convention: "Confirm", "Cancel", "Interact", "PrimaryAction", etc. */
      UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button Prompt")
      FName ActionName;

      /** The icon library DataAsset. Assign DA_ButtonPromptLibrary here.
       *  Can be set in Class Defaults (BP_VButtonPromptWidget) or per instance. */
      UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button Prompt")
      TObjectPtr<UVButtonPromptLibrary> PromptLibrary;


      // ───────────────────────────────────────────────────────────────────
      // QUERIES
      // ───────────────────────────────────────────────────────────────────

      /** Returns the input device type currently driving this widget's icon.
       *  Blueprint reads this to apply platform-specific label text (e.g. "Press A" vs "Press Cross"). */
      UFUNCTION(BlueprintPure, Category = "Button Prompt")
      EVInputDeviceType GetCurrentDevice() const { return CachedDevice; }


      // ───────────────────────────────────────────────────────────────────
      // BLUEPRINT IMPLEMENTABLE EVENTS
      // ───────────────────────────────────────────────────────────────────

      /** Fires on NativeConstruct (initial icon) and whenever the input device changes.
       *  Blueprint sets the Image widget's brush texture to NewIcon.
       *  NewIcon may be nullptr if the library has no entry for this ActionName — show a fallback. */
      UFUNCTION(BlueprintImplementableEvent, Category = "Button Prompt")
      void OnIconUpdated(UTexture2D* NewIcon, EVInputDeviceType NewDeviceType);


  protected:

      virtual void NativeConstruct() override;
      virtual void NativeDestruct() override;


  private:

      /** Cached current device — set on NativeConstruct; updated by HandleDeviceChanged. */
      EVInputDeviceType CachedDevice = EVInputDeviceType::KeyboardMouse;

      /** Called when AVValdruunPlayerController::OnInputDeviceChanged fires.
       *  Queries PromptLibrary for the new icon and fires OnIconUpdated(). */
      UFUNCTION()
      void HandleDeviceChanged(EVInputDeviceType NewDevice);

      /** Queries PromptLibrary for the current CachedDevice+ActionName and fires OnIconUpdated.
       *  Called at NativeConstruct and by HandleDeviceChanged. */
      void RefreshIcon();
  };
  ```
- **MIRROR**: UVAccessibilityPreScreenWidget pattern (Abstract, BlueprintType, Blueprintable; NativeConstruct/Destruct override; BlueprintImplementableEvent; private handler with UFUNCTION() for delegate binding)
- **IMPORTS**: `CoreMinimal.h`, `Blueprint/UserWidget.h`, `VTypes.h`, forward-declare `UVButtonPromptLibrary` and `AVValdruunPlayerController`
- **GOTCHA**: `HandleDeviceChanged` MUST have `UFUNCTION()` macro — it's bound as a DYNAMIC delegate. Without it, the binding will compile but silently not fire at runtime
- **VALIDATE**: ActionName and PromptLibrary are editable in UMG Details panel; OnIconUpdated appears as a Blueprint Implementable Event

### Task 7: VButtonPromptWidget.cpp — implement lifecycle
- **ACTION**: Create `Valdruun/Source/VGame/UI/VButtonPromptWidget.cpp`
- **IMPLEMENT**:
  ```cpp
  #include "UI/VButtonPromptWidget.h"
  #include "UI/VButtonPromptLibrary.h"
  #include "Input/VPlayerController.h"
  #include "Kismet/GameplayStatics.h"

  void UVButtonPromptWidget::NativeConstruct()
  {
      Super::NativeConstruct();

      // Find the player controller and read the initial device so the first
      // icon shown matches whatever the player was last using before this screen opened.
      APlayerController* PC = GetOwningPlayer();
      AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
      if (!VPC)
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVButtonPromptWidget::NativeConstruct — "
                   "could not find AVValdruunPlayerController. Icons will not update. "
                   "Ensure BP_VPlayerController is the active player controller class."));
          RefreshIcon(); // Show whatever default we have
          return;
      }

      // Cache the current device so GetCurrentDevice() is valid immediately.
      CachedDevice = VPC->GetCurrentInputDevice();

      // Bind to the device-change delegate so we update any time input switches.
      VPC->OnInputDeviceChanged.AddDynamic(this, &UVButtonPromptWidget::HandleDeviceChanged);

      // Fire the initial icon.
      RefreshIcon();
  }

  void UVButtonPromptWidget::NativeDestruct()
  {
      // Remove the delegate binding before destruction to avoid dangling function pointers.
      APlayerController* PC = GetOwningPlayer();
      AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
      if (VPC)
      {
          VPC->OnInputDeviceChanged.RemoveDynamic(this, &UVButtonPromptWidget::HandleDeviceChanged);
      }

      Super::NativeDestruct();
  }

  void UVButtonPromptWidget::HandleDeviceChanged(EVInputDeviceType NewDevice)
  {
      // Update the cached device and refresh the icon immediately.
      CachedDevice = NewDevice;
      RefreshIcon();
  }

  void UVButtonPromptWidget::RefreshIcon()
  {
      // Guard: library must be assigned or icon lookup is impossible.
      if (!PromptLibrary)
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVButtonPromptWidget::RefreshIcon — PromptLibrary is null. "
                   "Assign DA_ButtonPromptLibrary to the widget's PromptLibrary property. "
                   "ActionName: %s"),
              *ActionName.ToString());
          OnIconUpdated(nullptr, CachedDevice);
          return;
      }

      // Guard: ActionName must be set or we cannot look up the correct icon.
      if (ActionName.IsNone())
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVButtonPromptWidget::RefreshIcon — ActionName is None. "
                   "Set ActionName in the widget Details panel (e.g. 'Confirm')."));
          OnIconUpdated(nullptr, CachedDevice);
          return;
      }

      // Query the library — GetIcon() logs its own Warning if the texture is missing.
      UTexture2D* Icon = PromptLibrary->GetIcon(CachedDevice, ActionName);
      OnIconUpdated(Icon, CachedDevice);
  }
  ```
- **MIRROR**: VAccessibilityPreScreenWidget.cpp pattern — GetGameInstance/GetOwningPlayer guard, UE_LOG Warning, call Super in overrides
- **IMPORTS**: As above
- **GOTCHA**: `RemoveDynamic` in NativeDestruct requires the same function pointer signature as AddDynamic — identical `this` and function pointer
- **VALIDATE**: In PIE, pressing a gamepad button causes OnIconUpdated to fire on all active VButtonPromptWidgets; NativeDestruct does not crash when PC is null

### Task 8: VInventoryComponent.h — add sort API
- **ACTION**: Read VInventoryComponent.h in full, then add `GetAllItemsAsArray()` and `GetItemsSortedByQuantity()` to the ITEM STACKS section (after `GetAllItems()`)
- **IMPLEMENT**:
  ```cpp
  /**
   * Returns all item stacks as a flat array of FVItemEntry structs.
   * Use this in Blueprint when you need to iterate or sort items —
   * TMap iteration order is hash-dependent and not deterministic.
   * For sort modes that require DataAsset data (type, name, value),
   * Blueprint resolves via UVDataRegistry on each entry's ItemID.
   */
  UFUNCTION(BlueprintPure, Category = "Inventory")
  TArray<FVItemEntry> GetAllItemsAsArray() const;

  /**
   * Returns all item stacks sorted by quantity.
   * Pure C++ — no DataAsset lookup needed.
   * Use for "By Quantity" sort mode in VInventoryWidget.
   *
   * @param bDescending  True = highest count first (default); False = lowest first.
   */
  UFUNCTION(BlueprintPure, Category = "Inventory")
  TArray<FVItemEntry> GetItemsSortedByQuantity(bool bDescending = true) const;
  ```
- **MIRROR**: Existing GetAllItems() comment style and UFUNCTION macro pattern
- **IMPORTS**: Add `#include "VTypes.h"` if not already present (FVItemEntry lives there)
- **GOTCHA**: `FVItemEntry` MUST be defined in VTypes.h (Task 1) before VInventoryComponent.h includes it. Check include order
- **VALIDATE**: Both new functions appear in Blueprint as BlueprintPure calls

### Task 9: VInventoryComponent.cpp — implement sort methods
- **ACTION**: Read VInventoryComponent.cpp, then add the two implementation bodies (after the existing GetAllItems() implementation)
- **IMPLEMENT**:
  ```cpp
  TArray<FVItemEntry> UVInventoryComponent::GetAllItemsAsArray() const
  {
      // Flatten the TMap into a Blueprint-iterable array.
      // Order matches TMap iteration (hash-based — not deterministic across runs).
      // For sorted output, use GetItemsSortedByQuantity() or Blueprint DataRegistry sort.
      TArray<FVItemEntry> Result;
      Result.Reserve(ItemStacks.Num());
      for (const TPair<FName, int32>& Pair : ItemStacks)
      {
          FVItemEntry Entry;
          Entry.ItemID = Pair.Key;
          Entry.Count  = Pair.Value;
          Result.Add(Entry);
      }
      return Result;
  }

  TArray<FVItemEntry> UVInventoryComponent::GetItemsSortedByQuantity(bool bDescending) const
  {
      // Start from the flat array, then sort in-place by Count.
      TArray<FVItemEntry> Result = GetAllItemsAsArray();
      Result.Sort([bDescending](const FVItemEntry& A, const FVItemEntry& B)
      {
          return bDescending ? (A.Count > B.Count) : (A.Count < B.Count);
      });
      return Result;
  }
  ```
- **MIRROR**: Existing VInventoryComponent function comment style
- **IMPORTS**: None new
- **GOTCHA**: Lambda sort captures `bDescending` by value — correct. Do NOT capture by reference (the lambda outlives the stack frame in Sort's implementation path)
- **VALIDATE**: GetItemsSortedByQuantity(true) returns highest-count items first; empty inventory returns empty array

### Task 10: VInventoryWidget.h + .cpp — add sort mode support
- **ACTION**: Read VInventoryWidget.h + .cpp in full, then add CurrentSortMode + NotifySortModeChanged()
- **IMPLEMENT** (header additions to SETUP section):
  ```cpp
  /**
   * The active sort mode for the item grid.
   * Default = Default (acquisition-order flat array).
   * Blueprint reads this in PopulateItemGrid to choose how to display items:
   *   Default/ByType/ByNameAscending/ByValueDescending → use GetAllItemsAsArray()
   *     + Blueprint VDataRegistry sort
   *   ByQuantityDescending → use GetItemsSortedByQuantity(true)
   */
  UPROPERTY(BlueprintReadOnly, Category = "Inventory")
  EVInventorySortMode CurrentSortMode = EVInventorySortMode::Default;

  /**
   * Called when the player changes the sort mode (e.g. presses a sort-cycle button).
   * Updates CurrentSortMode and calls RefreshDisplay() so PopulateItemGrid fires
   * immediately with the new sort applied.
   *
   * @param NewMode  The sort mode the player selected.
   */
  UFUNCTION(BlueprintCallable, Category = "Inventory")
  void NotifySortModeChanged(EVInventorySortMode NewMode);
  ```
- **IMPLEMENT** (.cpp — append after existing TryUnequipWeapon implementation):
  ```cpp
  void UVInventoryWidget::NotifySortModeChanged(EVInventorySortMode NewMode)
  {
      // Update the cached sort mode and immediately refresh the display.
      // PopulateItemGrid (BlueprintImplementableEvent) fires inside RefreshDisplay()
      // and Blueprint reads CurrentSortMode to determine its sort strategy.
      CurrentSortMode = NewMode;
      RefreshDisplay();

      UE_LOG(LogTemp, Log,
          TEXT("UVInventoryWidget::NotifySortModeChanged — sort mode changed to %d."),
          static_cast<int32>(NewMode));
  }
  ```
- **MIRROR**: SetInventoryComponent() + RefreshDisplay() pattern
- **IMPORTS**: Add `#include "VTypes.h"` to VInventoryWidget.h if not already (EVInventorySortMode)
- **GOTCHA**: `CurrentSortMode` is BlueprintReadOnly (not BlueprintReadWrite) — Blueprint reads it inside PopulateItemGrid to drive sort logic, but only C++ sets it via NotifySortModeChanged. This prevents Blueprint accidentally bypassing the RefreshDisplay() call
- **VALIDATE**: Calling NotifySortModeChanged in PIE triggers PopulateItemGrid to fire; CurrentSortMode has the new value when Blueprint reads it in PopulateItemGrid

---

## Testing Strategy

### Edge Cases Checklist

- [ ] No PromptLibrary assigned → VButtonPromptWidget logs Warning + fires OnIconUpdated(nullptr) — no crash
- [ ] ActionName is None → same Warning + nullptr icon — no crash
- [ ] PlayerController is null at NativeConstruct (e.g. widget added before PC is valid) → Warning logged, icon still refreshes with default device
- [ ] Rapid device switching (keyboard → gamepad → keyboard) → SetInputDevice guard prevents redundant broadcasts
- [ ] Widget destroyed while device change is in-flight → NativeDestruct removes dynamic binding; no dangling delegate crash
- [ ] Empty inventory → GetAllItemsAsArray returns empty TArray; GetItemsSortedByQuantity(true) returns empty TArray — no crash
- [ ] Inventory with 1 item → both sort methods return single-element array
- [ ] All items same quantity → sort order stable (TArray::Sort is not stable, but deterministic for same-count items — acceptable)
- [ ] NotifySortModeChanged called with current mode → RefreshDisplay fires anyway (correct — PopulateItemGrid is a no-op cost)

---

## Validation Commands

```bash
# UE5 C++ build — run from Valdruun/ project directory
# (no standalone test runner; validation is PIE + build clean)

# Check for compile errors:
# UnrealBuildTool: Build → VGame target

# Manual validation checklist:
# 1. In PIE, open any screen with a BP_VButtonPromptWidget (ActionName="Confirm")
# 2. Press Enter (keyboard) → OnIconUpdated fires with KeyboardMouse icon
# 3. Press A button on Xbox controller → OnIconUpdated fires with Xbox icon
# 4. Open inventory screen, press sort cycle button
# 5. Verify CurrentSortMode changes and item grid redraws
# 6. Press Escape (keyboard) while on gamepad icons → device switches back
```

---

## Acceptance Criteria

- [ ] `EVInputDeviceType`, `EVInventorySortMode`, `FVItemEntry` added to VTypes.h (Phase 68 section)
- [ ] `OnInputDeviceChanged` delegate on AVValdruunPlayerController fires on device switch
- [ ] VPlayerController.cpp `InputKey` override calls Super and returns its result
- [ ] `VButtonPromptLibrary.h/.cpp` created — `GetIcon()` returns nullptr with Warning for unknown ActionName
- [ ] `VButtonPromptWidget.h/.cpp` created — binds on NativeConstruct, unbinds on NativeDestruct
- [ ] `GetAllItemsAsArray()` and `GetItemsSortedByQuantity()` on VInventoryComponent
- [ ] `NotifySortModeChanged()` + `CurrentSortMode` on VInventoryWidget
- [ ] No files recreated — only surgical edits to existing files
- [ ] All functions commented explaining what AND why

## Completion Checklist

- [ ] Phase section header in VTypes.h
- [ ] No constants needed in VGameConstants.h — verified
- [ ] `HandleDeviceChanged` has `UFUNCTION()` macro (required for DYNAMIC delegate)
- [ ] `Super::InputKey()` return value passed through in VPlayerController
- [ ] Lambda sort captures `bDescending` by value (not reference)
- [ ] Blueprint setup notes captured in phase docs

---

## Risks

| Risk | Likelihood | Impact | Mitigation |
|------|-----------|--------|-----------|
| `InputKey` override not called in some UE5 versions | Low | High — no device detection | Test in PIE immediately after Task 3; verify OnInputDeviceChanged fires |
| TObjectPtr `.Get()` on TMap FindRef returns stale pointer | Low | Medium — wrong icon shown | Call `.Get()` explicitly; add nullptr check after |
| Missing UFUNCTION() on HandleDeviceChanged | Medium | High — silent non-binding | Task 6 GOTCHA notes this; double-check before compile |
| FVItemEntry includes before VInventoryComponent.h | Low | Build error | VTypes.h is included globally via Build.cs transitive includes |

---

## Notes

- **No VGameConstants.h additions needed** — Phase 68 has no tunable numeric constants (button prompt swap is instantaneous per GDD; no Z-order needed since VButtonPromptWidget is inline, not a standalone screen)
- **PlayStation icon detection**: `FKey::IsGamepadKey()` does not distinguish Xbox from PS at the UE5 key level; `bIsPlayStationPlatform` bool on VPlayerController is the correct authoring-time gate. This is consistent with how UE5 handles multi-platform controller builds
- **Inventory Sort / GDD discrepancy**: GDD Phase 68 spec covers Button Prompt System only. The README/CLAUDE.md phase label includes "Inventory Sort" — this is Brenden's intent and the sort API is purely additive (no game design decision). Sort-by-type/name/value is delegated to Blueprint + VDataRegistry (Phase 58 pattern), keeping C++ responsible only for pure-data sorts (quantity)
- **DOCS to update after implementation**: `docs/claude-phases.md`, `CLAUDE.md` build status + DO NOT RECREATE, `README.md` phase table + stats
