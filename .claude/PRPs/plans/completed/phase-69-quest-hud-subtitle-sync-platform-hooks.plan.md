# Plan: Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks

## Summary

Three complementary UI/input systems: **VQuestTrackerWidget** — a context-aware quest name + objective overlay in the exploration HUD; **VSubtitleWidget** — a subtitle display layer driven by dialogue and cinematic systems; **VPlatformHookLibrary** — a static BFL that maps action names to platform-correct button labels ("Press A" / "Press Cross" / "Press Enter"). A targeted addition to VPlayerController adds `OnInputContextChanged` so both widgets can reactively show/hide without polling.

## User Story

As a player, I want a persistent quest tracker on screen during exploration, subtitles during dialogue and cutscenes that scale with my accessibility settings, and button prompts that show the correct label text for my platform, so that navigating the world and following the story feels polished and accessible.

## Problem → Solution

No quest HUD → VQuestTrackerWidget binds to VQuestManager delegates, hides contextually via VPlayerController.OnInputContextChanged.  
No subtitle layer → VSubtitleWidget provides a driven API (ShowSubtitle / HideSubtitle / SyncWithDialogue) that Blueprint wires to dialogue and cinematic events.  
No button label text → VPlatformHookLibrary static lookup table maps 11 action names × 3 device types to localized FText labels; world-context version reads current device automatically.

## Metadata

- **Complexity**: Large
- **Source PRD**: GDD §§ 3.1, 11.4, 15; README phase 69
- **PRD Phase**: Phase 69
- **Estimated Files**: 10 (6 created, 4 modified)

---

## UX Design

### Before
```
┌────────────────────────────────────────────┐
│  Exploration HUD — no quest info shown     │
│  Cutscene voice — no text overlay          │
│  Button prompts — icon only, no text label │
└────────────────────────────────────────────┘
```

### After
```
┌────────────────────────────────────────────┐
│  [Quest Name]   ← top-right, exploration  │
│  › Objective text…                         │
│                                            │
│  [Subtitle line at bottom]  ← cutscenes   │
│                                            │
│  Press A / Press Cross  ← platform label  │
└────────────────────────────────────────────┘
```

### Interaction Changes

| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Exploration HUD | No quest info | Quest name + current objective | Auto-hides in Combat/Cutscene/Menu |
| Quest cycling | No shortcut | Cycle input → next active quest | Blueprint wires input; CycleTrackedQuest() is the C++ target |
| Cutscene/dialogue voice | No text overlay | Subtitle widget driven by caller | Blueprint routes dialogue/cinematic text to ShowSubtitle() |
| Subtitle text size | Fixed | Scales with accessibility EVTextSize setting | Reads from VValdruunGameInstance settings |
| Button prompt labels | Icon only | "Press A" / "Press Cross" / "Press Enter" | VPlatformHookLibrary::GetCurrentButtonLabel() |
| Widget visibility | No context awareness | Quest tracker + subtitle react to EVInputContext | OnInputContextChanged fires from VPlayerController |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/Input/VPlayerController.h` | 1–170 | Understand context API; this file gets the OnInputContextChanged delegate |
| P0 | `Valdruun/Source/VGame/Input/VPlayerController.cpp` | 189–295 | See exact SetInputContext* body structure; delegate fires after CurrentContext assignment |
| P0 | `Valdruun/Source/VGame/Quests/VQuestManager.h` | all | Delegate signatures (OnQuestStarted, OnObjectiveCompleted, OnQuestCompleted), FVQuestInstance, GetActiveQuests() |
| P0 | `Valdruun/Source/VGame/Quests/VQuestData.h` | all | Fields: QuestID, DisplayName (FText), ObjectiveIDs, ObjectiveDescriptions |
| P1 | `Valdruun/Source/VGame/UI/VButtonPromptWidget.h/.cpp` | all | Phase 68 NativeConstruct/NativeDestruct delegate binding pattern to mirror exactly |
| P1 | `Valdruun/Source/VGame/UI/VDialogueWidget.h` | all | NativeConstruct binding style; bSubtitlesEnabled reading from settings |
| P1 | `Valdruun/Source/VGame/VTypes.h` | last 60 lines | Append location for Phase 69 section |
| P2 | `Valdruun/Source/VGame/VGameConstants.h` | last 40 lines | Append location for Phase 69 block |
| P2 | `Valdruun/Source/VGame/UI/VChapterAnnouncementWidget.h` | 1–80 | BlueprintImplementableEvent with struct parameter pattern |

---

## External Documentation

| Topic | Source | Key Takeaway |
|---|---|---|
| N/A | N/A | Feature uses established internal patterns only |

---

## Patterns to Mirror

### NATIVECONSTRUCT_DELEGATE_BIND
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VButtonPromptWidget.cpp (NativeConstruct)
void UVButtonPromptWidget::NativeConstruct()
{
    Super::NativeConstruct();
    AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(GetOwningPlayer());
    if (VPC)
    {
        CachedDevice = VPC->GetCurrentInputDevice();
        VPC->OnInputDeviceChanged.AddDynamic(this, &UVButtonPromptWidget::HandleDeviceChanged);
    }
    RefreshIcon();
}
void UVButtonPromptWidget::NativeDestruct()
{
    AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(GetOwningPlayer());
    if (VPC)
    {
        VPC->OnInputDeviceChanged.RemoveDynamic(this, &UVButtonPromptWidget::HandleDeviceChanged);
    }
    Super::NativeDestruct();
}
```

### UFUNCTION_REQUIRED_FOR_DYNAMIC_DELEGATE
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VButtonPromptWidget.h (private section)
// UFUNCTION() is MANDATORY on all AddDynamic targets — without it UE5 reflection
// cannot locate the function and the binding silently never fires.
UFUNCTION()
void HandleDeviceChanged(EVInputDeviceType NewDevice);
```

### GAMEINSTANCE_SUBSYSTEM_BIND
```cpp
// SOURCE: Valdruun/Source/VGame/Quests/VQuestManager.h — delegate types
// Pattern: get GI subsystem, guard null, AddDynamic, pair RemoveDynamic in NativeDestruct
UGameInstance* GI = GetGameInstance();
UVQuestManager* QM = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;
if (QM)
{
    QM->OnQuestStarted.AddDynamic(this, &UVQuestTrackerWidget::HandleQuestStarted);
}
```

### CONTEXT_SWITCH_DELEGATE_FIRE
```cpp
// SOURCE: Valdruun/Source/VGame/Input/VPlayerController.cpp:193-212
// Pattern: set CurrentContext, then broadcast — new context is already set when
// listeners read GetCurrentInputContext() inside their handler.
CurrentContext = EVInputContext::Exploration;
OnInputContextChanged.Broadcast(OldContext, EVInputContext::Exploration);
UE_LOG(LogTemp, Log, TEXT("...Input context → Exploration."));
```

### BLUEPRINT_IMPLEMENTABLE_STRUCT_EVENT
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VChapterAnnouncementWidget.h
// Pattern for passing a data struct to Blueprint via BIE:
UFUNCTION(BlueprintImplementableEvent, Category = "Quest Tracker")
void OnTrackedQuestChanged(const FVQuestTrackerEntry& Entry);
```

### ABSTRACT_USERWIDGET_HEADER
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VButtonPromptWidget.h:1-10
#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "VGameConstants.h"
#include "VQuestTrackerWidget.generated.h"
// Forward declarations — full headers in .cpp only.
class UVQuestManager;
class AVValdruunPlayerController;
UCLASS(Abstract)
class VGAME_API UVQuestTrackerWidget : public UUserWidget { GENERATED_BODY() };
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `VGame/VTypes.h` | UPDATE | Add Phase 69 block: `EVSubtitleSource` enum |
| `VGame/VGameConstants.h` | UPDATE | Add Phase 69 constants block (Z-orders, durations) |
| `VGame/Input/VPlayerController.h` | UPDATE | Add `FOnInputContextChanged` delegate declaration + `OnInputContextChanged` UPROPERTY |
| `VGame/Input/VPlayerController.cpp` | UPDATE | Fire `OnInputContextChanged` in all four SetInputContext*/ExitMenuContext methods |
| `VGame/UI/VQuestTrackerWidget.h` | CREATE | Abstract UUserWidget — quest name + objective overlay |
| `VGame/UI/VQuestTrackerWidget.cpp` | CREATE | NativeConstruct/Destruct bindings + quest cycling + context-hide logic |
| `VGame/UI/VSubtitleWidget.h` | CREATE | Abstract UUserWidget — subtitle display driven by external callers |
| `VGame/UI/VSubtitleWidget.cpp` | CREATE | ShowSubtitle / HideSubtitle / SyncWithDialogue + settings read |
| `VGame/UI/VPlatformHookLibrary.h` | CREATE | UBlueprintFunctionLibrary — static button label lookup |
| `VGame/UI/VPlatformHookLibrary.cpp` | CREATE | GetButtonLabel / GetCurrentButtonLabel static implementations |

## NOT Building

- Objective distance arrow / compass integration (that lives in VCompassWidget — separate system)
- Quest log / journal full-screen UI (Phase 84)
- Subtitle timing from audio metadata (no MetaSounds subtitle track yet; caller provides FText)
- Auto-advance subtitle paging (dialogue handles its own paging via VDialogueWidget)
- Online platform trophy/achievement hooks (no platform SDK linked yet)
- Platform-specific screenshot/video blocking (no platform SDK linked yet)
- Any VQuestManager modification (read-only; this phase binds to its existing delegates only)

---

## Step-by-Step Tasks

### Task 1: VTypes.h — EVSubtitleSource
- **ACTION**: Append a Phase 69 block at the end of VTypes.h
- **IMPLEMENT**:
  ```cpp
  // ─── Phase 69 ────────────────────────────────────────────────────────────
  
  /**
   * Identifies where a subtitle came from. Blueprint can apply different
   * visual treatment (position, font weight) based on the source.
   *
   * None     — no subtitle active
   * Dialogue — subtitle mirroring NPC dialogue spoken in the dialogue system
   * Cutscene — subtitle shown during a pre-rendered or sequencer cinematic
   */
  UENUM(BlueprintType)
  enum class EVSubtitleSource : uint8
  {
      None     UMETA(DisplayName = "None"),
      Dialogue UMETA(DisplayName = "Dialogue"),
      Cutscene UMETA(DisplayName = "Cutscene")
  };
  ```
- **MIRROR**: ABSTRACT_USERWIDGET_HEADER for enum placement style
- **IMPORTS**: None (VTypes.h is self-contained)
- **GOTCHA**: Append AFTER the Phase 68 block. Never insert mid-file; enum ordering in a header does not matter but sequential phase blocks aid readability and merge conflict prevention.
- **VALIDATE**: File opens without syntax error; EVSubtitleSource appears 3 values in enum

---

### Task 2: VGameConstants.h — Phase 69 constants block
- **ACTION**: Append after the Phase 68 block
- **IMPLEMENT**:
  ```cpp
  // ─── Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks ──────────────
  
  /** Z-order for VQuestTrackerWidget — persistent exploration overlay; below minimap (40+). */
  inline constexpr int32 QuestTrackerWidgetZOrder = 35;
  
  /** Z-order for VSubtitleWidget — above exploration HUD, below chapter announcements (110). */
  inline constexpr int32 SubtitleWidgetZOrder = 95;
  
  /** Seconds for the VQuestTrackerWidget flash animation when cycling quests. */
  inline constexpr float QuestTrackerCycleFlashSeconds = 0.15f;
  
  /** Fade-in/out duration for VSubtitleWidget show/hide transitions. */
  inline constexpr float SubtitleFadeSeconds = 0.25f;
  ```
- **MIRROR**: Phase 68 block style in VGameConstants.h (inline constexpr in ValdruunConstants namespace)
- **IMPORTS**: None
- **GOTCHA**: Confirm the constants are placed inside the `namespace ValdruunConstants { }` block that wraps the file — all constants must be namespaced.
- **VALIDATE**: 4 constants added; correct type (int32 for ZOrders, float for durations)

---

### Task 3: VPlayerController.h — OnInputContextChanged delegate
- **ACTION**: Add delegate declaration before the class + `OnInputContextChanged` UPROPERTY inside the class
- **IMPLEMENT**:
  Add after the existing `FOnInputDeviceChanged` declaration (around line 40):
  ```cpp
  /**
   * Fired when the active input context changes.
   * VQuestTrackerWidget and VSubtitleWidget bind to this to show/hide reactively.
   * OldContext is EVInputContext::None when the game first activates a context.
   *
   * Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks
   */
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInputContextChanged,
      EVInputContext, OldContext,
      EVInputContext, NewContext);
  ```
  Add in the Delegates section of the class body (after `OnInputDeviceChanged`):
  ```cpp
  /**
   * Fires whenever SetInputContextExploration/Combat/Menu/Cutscene or ExitMenuContext
   * is called. OldContext is the context that was active before the switch.
   * Widgets bind here to reactively show/hide without per-frame polling.
   *
   * Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks
   */
  UPROPERTY(BlueprintAssignable, Category = "Input Events | Context")
  FOnInputContextChanged OnInputContextChanged;
  ```
- **MIRROR**: `FOnInputDeviceChanged` declaration + `OnInputDeviceChanged` UPROPERTY pattern (Phase 68 block)
- **IMPORTS**: None — EVInputContext is already included via `Input/VInputConfig.h`
- **GOTCHA**: `FOnInputContextChanged` must be declared at file scope (before the class), not inside the class body. UE5 DECLARE_DYNAMIC_MULTICAST_DELEGATE must be at global/namespace scope.
- **VALIDATE**: Delegate declaration precedes class; UPROPERTY is BlueprintAssignable; no new #includes needed

---

### Task 4: VPlayerController.cpp — Fire OnInputContextChanged
- **ACTION**: In each of the four context-switch methods, capture OldContext, then broadcast after setting CurrentContext
- **IMPLEMENT** (same pattern in all 4 methods):

  In `SetInputContextExploration()`, before the `UE_LOG` call:
  ```cpp
  // Phase 69: broadcast context change so widgets can show/hide reactively.
  const EVInputContext OldContext = CurrentContext;
  CurrentContext = EVInputContext::Exploration;
  OnInputContextChanged.Broadcast(OldContext, EVInputContext::Exploration);
  ```
  Remove the old bare `CurrentContext = EVInputContext::Exploration;` line.

  Same pattern for `SetInputContextCombat()`:
  ```cpp
  const EVInputContext OldContext = CurrentContext;
  CurrentContext = EVInputContext::Combat;
  OnInputContextChanged.Broadcast(OldContext, EVInputContext::Combat);
  ```

  `SetInputContextCutscene()`:
  ```cpp
  const EVInputContext OldContext = CurrentContext;
  CurrentContext = EVInputContext::Cutscene;
  OnInputContextChanged.Broadcast(OldContext, EVInputContext::Cutscene);
  ```

  `ExitMenuContext()` — broadcasts re-entry to the base context:
  After `bMenuContextActive = false;`, add:
  ```cpp
  // Phase 69: re-broadcast the base context so widgets know the menu closed.
  OnInputContextChanged.Broadcast(EVInputContext::Menu, CurrentContext);
  ```
  `SetInputContextMenu()` — broadcasts entering Menu:
  After the AddMappingContext call, add:
  ```cpp
  // Phase 69: broadcast Menu context activation.
  OnInputContextChanged.Broadcast(CurrentContext, EVInputContext::Menu);
  ```

- **MIRROR**: CONTEXT_SWITCH_DELEGATE_FIRE pattern
- **IMPORTS**: None — delegate type is declared in the header
- **GOTCHA**: OldContext must be captured BEFORE writing CurrentContext (capture-then-assign), so the broadcast receives the correct old value. `ExitMenuContext` broadcasts (Menu → CurrentContext) because CurrentContext holds the base that's being restored. `SetInputContextMenu` broadcasts (CurrentContext → Menu) because the base remains active but Menu is now the effective context.
- **VALIDATE**: 5 modifications total (SetInputContextExploration, SetInputContextCombat, SetInputContextCutscene, SetInputContextMenu, ExitMenuContext); each calls Broadcast with correct old+new pair

---

### Task 5: VQuestTrackerWidget.h — Create
- **ACTION**: Create header file
- **IMPLEMENT**:
  ```cpp
  #pragma once
  
  #include "CoreMinimal.h"
  #include "Blueprint/UserWidget.h"
  #include "VTypes.h"
  #include "VQuestTrackerWidget.generated.h"
  
  class UVQuestManager;
  class AVValdruunPlayerController;
  
  
  /**
   * FVQuestTrackerEntry
   *
   * Data snapshot for the currently tracked quest. Passed to Blueprint via
   * OnTrackedQuestChanged so Blueprint only needs to read this struct — it
   * never queries VQuestManager directly.
   *
   * CurrentObjectiveIndex is the index into QuestData->ObjectiveDescriptions
   * for the first incomplete objective (the one the player is working toward).
   */
  USTRUCT(BlueprintType)
  struct FVQuestTrackerEntry
  {
      GENERATED_BODY()
  
      UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
      FName QuestID;
  
      UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
      FText QuestDisplayName;
  
      UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
      FText CurrentObjectiveText;
  
      /** Index of the active objective in QuestData->ObjectiveDescriptions. */
      UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
      int32 CurrentObjectiveIndex = 0;
  
      /** Total objectives in this quest (completed + pending). */
      UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
      int32 TotalObjectives = 0;
  
      /** How many objectives are already done. */
      UPROPERTY(BlueprintReadOnly, Category = "Quest Tracker")
      int32 CompletedObjectives = 0;
  };
  
  
  /**
   * UVQuestTrackerWidget
   *
   * A persistent exploration HUD overlay showing the tracked quest name and
   * its current active objective. Automatically hides when the player enters
   * Combat, a Menu, or a Cutscene (GDD § 3.1 — HUD visibility rules).
   *
   * WHAT THIS DOES (C++ layer)
   * ────────────────────────────
   * - Binds to VQuestManager delegates to stay in sync with quest state.
   * - Binds to VPlayerController::OnInputContextChanged to show/hide reactively.
   * - Manages a TrackedQuestID and an ordered list of active quest IDs for cycling.
   * - All visual work is in Blueprint via BlueprintImplementableEvents.
   *
   * LIFECYCLE
   * ──────────
   * Blueprint creates this widget and adds it to the viewport at game start.
   * It lives for the entire session — Show/Hide is handled via OnVisibilityChanged,
   * not Add/RemoveFromParent.
   *
   * GDD reference: § 3.1 — Exploration HUD
   */
  UCLASS(Abstract)
  class VGAME_API UVQuestTrackerWidget : public UUserWidget
  {
      GENERATED_BODY()
  
  public:
  
      // ─────────────────────────────────────────────────────────────────────
      // LIFECYCLE
      // ─────────────────────────────────────────────────────────────────────
  
      virtual void NativeConstruct() override;
      virtual void NativeDestruct() override;
  
  
      // ─────────────────────────────────────────────────────────────────────
      // PUBLIC API
      // ─────────────────────────────────────────────────────────────────────
  
      /**
       * Set the quest that will be displayed on the tracker.
       * Does nothing if QuestID is not in the active quest list.
       */
      UFUNCTION(BlueprintCallable, Category = "Quest Tracker")
      void TrackQuest(FName QuestID);
  
      /**
       * Advance to the next active quest in the cycling list.
       * Wraps around from the last quest to the first.
       * Called by Blueprint from the quest-cycle input shortcut.
       */
      UFUNCTION(BlueprintCallable, Category = "Quest Tracker")
      void CycleTrackedQuest();
  
      /**
       * Returns the tracker data for the currently tracked quest.
       * Returns a default (empty) FVQuestTrackerEntry if no quest is tracked.
       */
      UFUNCTION(BlueprintPure, Category = "Quest Tracker")
      FVQuestTrackerEntry GetTrackerEntry() const;
  
      /**
       * Returns true when the tracker should be visible:
       *   - Exploration context is active
       *   - At least one quest is being tracked
       * Returns false during Combat, Menu, and Cutscene contexts.
       */
      UFUNCTION(BlueprintPure, Category = "Quest Tracker")
      bool ShouldBeVisible() const;
  
      /**
       * Returns the FName of the currently tracked quest, or NAME_None.
       */
      UFUNCTION(BlueprintPure, Category = "Quest Tracker")
      FName GetTrackedQuestID() const { return TrackedQuestID; }
  
  
      // ─────────────────────────────────────────────────────────────────────
      // BLUEPRINT IMPLEMENTABLE EVENTS
      // ─────────────────────────────────────────────────────────────────────
  
      /**
       * Fires when the tracked quest or its active objective changes.
       * Blueprint updates the quest name and objective text widgets from Entry.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Quest Tracker")
      void OnTrackedQuestChanged(const FVQuestTrackerEntry& Entry);
  
      /**
       * Fires when a quest is cycled. Blueprint plays the brief flash animation.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Quest Tracker")
      void OnQuestCycled();
  
      /**
       * Fires when visibility should change based on input context.
       * Blueprint sets the widget's render opacity or plays a fade animation.
       * bVisible=true → Exploration + quests active. bVisible=false → all other contexts.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Quest Tracker")
      void OnVisibilityChanged(bool bVisible);
  
  
  private:
  
      // ─────────────────────────────────────────────────────────────────────
      // INTERNAL HELPERS
      // ─────────────────────────────────────────────────────────────────────
  
      /** Build the FVQuestTrackerEntry for QuestID from VQuestManager data. */
      FVQuestTrackerEntry BuildEntry(FName QuestID) const;
  
      /** Rebuild ActiveQuestIDs from VQuestManager::GetActiveQuests(). */
      void RefreshActiveQuestList();
  
      /**
       * Broadcast OnTrackedQuestChanged with fresh data for TrackedQuestID.
       * No-op if TrackedQuestID is NAME_None.
       */
      void BroadcastCurrentEntry();
  
  
      // ─────────────────────────────────────────────────────────────────────
      // DELEGATE HANDLERS — must have UFUNCTION() for AddDynamic to work
      // ─────────────────────────────────────────────────────────────────────
  
      UFUNCTION()
      void HandleQuestStarted(FName QuestID);
  
      UFUNCTION()
      void HandleObjectiveCompleted(FName QuestID, FName ObjectiveID);
  
      UFUNCTION()
      void HandleQuestCompleted(FName QuestID);
  
      UFUNCTION()
      void HandleInputContextChanged(EVInputContext OldContext, EVInputContext NewContext);
  
  
      // ─────────────────────────────────────────────────────────────────────
      // STATE
      // ─────────────────────────────────────────────────────────────────────
  
      /** The quest currently shown on the tracker. NAME_None = nothing tracked. */
      UPROPERTY()
      FName TrackedQuestID = NAME_None;
  
      /**
       * Ordered list of active quest IDs used for cycling.
       * Rebuilt in RefreshActiveQuestList() whenever quests start or complete.
       */
      UPROPERTY()
      TArray<FName> ActiveQuestIDs;
  
      /** Index into ActiveQuestIDs for the current tracked quest (used by CycleTrackedQuest). */
      int32 TrackedQuestCycleIndex = 0;
  
      /** Current input context — cached by HandleInputContextChanged to avoid repeated GetCurrentInputContext() calls. */
      EVInputContext CachedInputContext = EVInputContext::None;
  
      /** Weak ref — may become invalid if VQuestManager is torn down before the widget. */
      TWeakObjectPtr<UVQuestManager> CachedQuestManager;
  };
  ```
- **MIRROR**: ABSTRACT_USERWIDGET_HEADER, UFUNCTION_REQUIRED_FOR_DYNAMIC_DELEGATE
- **IMPORTS**: `Blueprint/UserWidget.h`, `VTypes.h` (EVInputContext, via VInputConfig include chain), forward declarations for UVQuestManager + AVValdruunPlayerController
- **GOTCHA**: All four Handle* methods need `UFUNCTION()` — dynamic delegate binding requirement. TWeakObjectPtr on CachedQuestManager is correct because GameInstanceSubsystems outlive the widget, but the extra safety costs nothing.
- **VALIDATE**: Header compiles without missing type errors; FVQuestTrackerEntry USTRUCT has GENERATED_BODY(); UCLASS(Abstract) present

---

### Task 6: VQuestTrackerWidget.cpp — Create
- **ACTION**: Create implementation file
- **IMPLEMENT**:
  ```cpp
  #include "VQuestTrackerWidget.h"
  
  #include "Quests/VQuestManager.h"
  #include "Quests/VQuestData.h"
  #include "Input/VPlayerController.h"
  #include "Input/VInputConfig.h"
  
  #include "Kismet/GameplayStatics.h"
  
  
  void UVQuestTrackerWidget::NativeConstruct()
  {
      Super::NativeConstruct();
  
      // Bind to VQuestManager delegates so the tracker stays in sync with quest state.
      UGameInstance* GI = GetGameInstance();
      UVQuestManager* QM = GI ? GI->GetSubsystem<UVQuestManager>() : nullptr;
      if (QM)
      {
          CachedQuestManager = QM;
          QM->OnQuestStarted.AddDynamic(this, &UVQuestTrackerWidget::HandleQuestStarted);
          QM->OnObjectiveCompleted.AddDynamic(this, &UVQuestTrackerWidget::HandleObjectiveCompleted);
          QM->OnQuestCompleted.AddDynamic(this, &UVQuestTrackerWidget::HandleQuestCompleted);
  
          // Populate the active quest list from any quests already running at widget creation.
          RefreshActiveQuestList();
      }
      else
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVQuestTrackerWidget::NativeConstruct — VQuestManager not found. "
                   "Quest tracker will not update."));
      }
  
      // Bind to VPlayerController context changes so we can show/hide without polling.
      AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(GetOwningPlayer());
      if (VPC)
      {
          CachedInputContext = VPC->GetCurrentInputContext();
          VPC->OnInputContextChanged.AddDynamic(this, &UVQuestTrackerWidget::HandleInputContextChanged);
      }
      else
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVQuestTrackerWidget::NativeConstruct — AVValdruunPlayerController not found. "
                   "Context-aware visibility will not function."));
      }
  }
  
  void UVQuestTrackerWidget::NativeDestruct()
  {
      // Always unbind dynamic delegates in NativeDestruct to prevent dangling pointers.
      // If the subsystem is already gone at destruct time, the weak ptr will be null — safe.
      UVQuestManager* QM = CachedQuestManager.Get();
      if (QM)
      {
          QM->OnQuestStarted.RemoveDynamic(this, &UVQuestTrackerWidget::HandleQuestStarted);
          QM->OnObjectiveCompleted.RemoveDynamic(this, &UVQuestTrackerWidget::HandleObjectiveCompleted);
          QM->OnQuestCompleted.RemoveDynamic(this, &UVQuestTrackerWidget::HandleQuestCompleted);
      }
  
      AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(GetOwningPlayer());
      if (VPC)
      {
          VPC->OnInputContextChanged.RemoveDynamic(this, &UVQuestTrackerWidget::HandleInputContextChanged);
      }
  
      Super::NativeDestruct();
  }
  
  
  // =============================================================================
  // PUBLIC API
  // =============================================================================
  
  void UVQuestTrackerWidget::TrackQuest(FName QuestID)
  {
      // Validate that the quest is actually active before tracking it.
      if (!ActiveQuestIDs.Contains(QuestID))
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVQuestTrackerWidget::TrackQuest — QuestID '%s' is not in the active quest list. "
                   "Call StartQuest on VQuestManager before tracking."),
              *QuestID.ToString());
          return;
      }
  
      TrackedQuestID = QuestID;
      TrackedQuestCycleIndex = ActiveQuestIDs.IndexOfByKey(QuestID);
      BroadcastCurrentEntry();
  
      // Refresh visibility — we now have a tracked quest.
      OnVisibilityChanged(ShouldBeVisible());
  }
  
  void UVQuestTrackerWidget::CycleTrackedQuest()
  {
      if (ActiveQuestIDs.Num() == 0)
      {
          return;
      }
  
      // Advance and wrap around.
      TrackedQuestCycleIndex = (TrackedQuestCycleIndex + 1) % ActiveQuestIDs.Num();
      TrackedQuestID = ActiveQuestIDs[TrackedQuestCycleIndex];
  
      BroadcastCurrentEntry();
      OnQuestCycled();
  }
  
  FVQuestTrackerEntry UVQuestTrackerWidget::GetTrackerEntry() const
  {
      if (TrackedQuestID.IsNone())
      {
          return FVQuestTrackerEntry{};
      }
      return BuildEntry(TrackedQuestID);
  }
  
  bool UVQuestTrackerWidget::ShouldBeVisible() const
  {
      // Never visible in Combat, Menu, or Cutscene — only during Exploration.
      if (CachedInputContext != EVInputContext::Exploration)
      {
          return false;
      }
  
      // No quest tracked means nothing to show.
      return !TrackedQuestID.IsNone();
  }
  
  
  // =============================================================================
  // DELEGATE HANDLERS
  // =============================================================================
  
  void UVQuestTrackerWidget::HandleQuestStarted(FName QuestID)
  {
      RefreshActiveQuestList();
  
      // Auto-track the first quest if nothing is currently tracked.
      if (TrackedQuestID.IsNone() && ActiveQuestIDs.Num() > 0)
      {
          TrackQuest(ActiveQuestIDs[0]);
      }
  }
  
  void UVQuestTrackerWidget::HandleObjectiveCompleted(FName QuestID, FName /*ObjectiveID*/)
  {
      // Only refresh display if the completed objective belongs to the tracked quest.
      if (QuestID == TrackedQuestID)
      {
          BroadcastCurrentEntry();
      }
  }
  
  void UVQuestTrackerWidget::HandleQuestCompleted(FName QuestID)
  {
      RefreshActiveQuestList();
  
      // If the completed quest WAS the tracked one, cycle to the next active quest.
      if (QuestID == TrackedQuestID)
      {
          if (ActiveQuestIDs.Num() > 0)
          {
              // Clamp cycle index in case it's now out of bounds.
              TrackedQuestCycleIndex = FMath::Clamp(TrackedQuestCycleIndex, 0, ActiveQuestIDs.Num() - 1);
              TrackedQuestID = ActiveQuestIDs[TrackedQuestCycleIndex];
              BroadcastCurrentEntry();
          }
          else
          {
              // No more active quests — clear the tracker.
              TrackedQuestID = NAME_None;
              TrackedQuestCycleIndex = 0;
              OnTrackedQuestChanged(FVQuestTrackerEntry{});
          }
      }
  
      OnVisibilityChanged(ShouldBeVisible());
  }
  
  void UVQuestTrackerWidget::HandleInputContextChanged(EVInputContext /*OldContext*/, EVInputContext NewContext)
  {
      CachedInputContext = NewContext;
      OnVisibilityChanged(ShouldBeVisible());
  }
  
  
  // =============================================================================
  // PRIVATE HELPERS
  // =============================================================================
  
  FVQuestTrackerEntry UVQuestTrackerWidget::BuildEntry(FName QuestID) const
  {
      FVQuestTrackerEntry Entry;
      Entry.QuestID = QuestID;
  
      UVQuestManager* QM = CachedQuestManager.Get();
      if (!QM)
      {
          return Entry;
      }
  
      // Find the FVQuestInstance for this quest.
      const TArray<FVQuestInstance>& ActiveQuests = QM->GetActiveQuests();
      const FVQuestInstance* Instance = ActiveQuests.FindByPredicate(
          [QuestID](const FVQuestInstance& Q) {
              return Q.QuestData && Q.QuestData->QuestID == QuestID;
          });
  
      if (!Instance || !Instance->QuestData)
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVQuestTrackerWidget::BuildEntry — QuestID '%s' not found in active quests."),
              *QuestID.ToString());
          return Entry;
      }
  
      Entry.QuestDisplayName = Instance->QuestData->DisplayName;
      Entry.TotalObjectives = Instance->QuestData->ObjectiveIDs.Num();
      Entry.CompletedObjectives = Instance->CompletedObjectiveIDs.Num();
  
      // Find the first incomplete objective — that is the "current" objective.
      for (int32 i = 0; i < Instance->QuestData->ObjectiveIDs.Num(); ++i)
      {
          const FName& ObjID = Instance->QuestData->ObjectiveIDs[i];
          if (!Instance->CompletedObjectiveIDs.Contains(ObjID))
          {
              Entry.CurrentObjectiveIndex = i;
              if (Instance->QuestData->ObjectiveDescriptions.IsValidIndex(i))
              {
                  Entry.CurrentObjectiveText = Instance->QuestData->ObjectiveDescriptions[i];
              }
              break;
          }
      }
  
      return Entry;
  }
  
  void UVQuestTrackerWidget::RefreshActiveQuestList()
  {
      ActiveQuestIDs.Empty();
  
      UVQuestManager* QM = CachedQuestManager.Get();
      if (!QM)
      {
          return;
      }
  
      for (const FVQuestInstance& Instance : QM->GetActiveQuests())
      {
          if (Instance.QuestData && !Instance.bIsCompleted)
          {
              ActiveQuestIDs.Add(Instance.QuestData->QuestID);
          }
      }
  
      // Clamp cycle index in case the list shrank.
      if (ActiveQuestIDs.Num() > 0)
      {
          TrackedQuestCycleIndex = FMath::Clamp(TrackedQuestCycleIndex, 0, ActiveQuestIDs.Num() - 1);
      }
      else
      {
          TrackedQuestCycleIndex = 0;
      }
  }
  
  void UVQuestTrackerWidget::BroadcastCurrentEntry()
  {
      if (TrackedQuestID.IsNone())
      {
          return;
      }
      OnTrackedQuestChanged(BuildEntry(TrackedQuestID));
  }
  ```
- **MIRROR**: NATIVECONSTRUCT_DELEGATE_BIND, GAMEINSTANCE_SUBSYSTEM_BIND
- **IMPORTS**: `Quests/VQuestManager.h`, `Quests/VQuestData.h`, `Input/VPlayerController.h`, `Input/VInputConfig.h`, `Kismet/GameplayStatics.h`
- **GOTCHA**: `GetOwningPlayer()` can return null during server-side construction in multiplayer contexts — not a concern here (single-player), but the null guard is still correct practice. `ObjectiveDescriptions.IsValidIndex(i)` must be checked because the designer might have fewer descriptions than objectives (defensively assume possible misconfiguration).
- **VALIDATE**: NativeConstruct and NativeDestruct are symmetric (every AddDynamic has RemoveDynamic); all four Handle* functions match their delegate signatures; BuildEntry correctly finds the first incomplete objective

---

### Task 7: VSubtitleWidget.h — Create
- **ACTION**: Create header file
- **IMPLEMENT**:
  ```cpp
  #pragma once
  
  #include "CoreMinimal.h"
  #include "Blueprint/UserWidget.h"
  #include "VTypes.h"
  #include "VSubtitleWidget.generated.h"
  
  
  /**
   * UVSubtitleWidget
   *
   * A bottom-screen text overlay for dialogue and cutscene subtitles.
   * Driven entirely by external callers — VSubtitleWidget does not bind to any
   * delegates on its own. The VHUD Blueprint routes subtitle text to this widget
   * from VDialogueManager node events and VCinematicManager cinematic calls.
   *
   * SETTINGS AWARENESS
   * ───────────────────
   * The widget reads bSubtitlesEnabled from VValdruunGameInstance settings.
   * ShowSubtitle() is a no-op when subtitles are disabled, so callers do not
   * need to guard their calls.
   *
   * TEXT SIZE SCALING
   * ──────────────────
   * GetSubtitleFontSize() returns a float multiplier based on EVTextSize from
   * game settings. Blueprint reads this in OnSubtitleShown to apply the correct
   * font size to the text widget.
   *
   * GDD reference: § 11.4 — Subtitles, § 16.3 — Accessibility settings
   */
  UCLASS(Abstract)
  class VGAME_API UVSubtitleWidget : public UUserWidget
  {
      GENERATED_BODY()
  
  public:
  
      virtual void NativeConstruct() override;
  
  
      // ─────────────────────────────────────────────────────────────────────
      // DRIVING API — called by Blueprint (VHUD, dialogue/cinematic wrappers)
      // ─────────────────────────────────────────────────────────────────────
  
      /**
       * Display SubtitleText. Respects the bSubtitlesEnabled setting — no-op if disabled.
       * If Duration > 0.0f, the subtitle auto-hides after Duration seconds.
       * If Duration == 0.0f, the subtitle remains until HideSubtitle() is called.
       * Source tells Blueprint which visual style to apply (Dialogue vs Cutscene).
       */
      UFUNCTION(BlueprintCallable, Category = "Subtitle")
      void ShowSubtitle(FText SubtitleText, EVSubtitleSource Source, float Duration = 0.0f);
  
      /**
       * Immediately clear the displayed subtitle.
       * Safe to call when nothing is showing — no-op with no log.
       */
      UFUNCTION(BlueprintCallable, Category = "Subtitle")
      void HideSubtitle();
  
      /**
       * Convenience: show a subtitle that mirrors the current dialogue node line.
       * Calls ShowSubtitle(DialogueLine, EVSubtitleSource::Dialogue, 0.0f).
       * Blueprint calls this from the VDialogueManager OnNodeShown-equivalent binding.
       */
      UFUNCTION(BlueprintCallable, Category = "Subtitle")
      void SyncWithDialogueLine(FText DialogueLine);
  
      /**
       * Returns true if the subtitle system is currently showing text.
       */
      UFUNCTION(BlueprintPure, Category = "Subtitle")
      bool IsSubtitleShowing() const { return bIsShowing; }
  
      /**
       * Returns the font size multiplier for the current accessibility TextSize setting.
       * Blueprint applies this when building the subtitle text widget's font.
       *
       * Multipliers match VValdruunGameInstance settings:
       *   Small  = 0.85f
       *   Normal = 1.0f
       *   Large  = 1.25f
       *   Huge   = 1.5f
       */
      UFUNCTION(BlueprintPure, Category = "Subtitle")
      float GetSubtitleFontSize() const;
  
      /**
       * Returns true if subtitles are enabled in the current game settings.
       * Primarily for Blueprint to conditionally show/hide the subtitle panel.
       */
      UFUNCTION(BlueprintPure, Category = "Subtitle")
      bool IsSubtitlesEnabled() const;
  
  
      // ─────────────────────────────────────────────────────────────────────
      // BLUEPRINT IMPLEMENTABLE EVENTS
      // ─────────────────────────────────────────────────────────────────────
  
      /**
       * Fires when a subtitle begins displaying.
       * Blueprint sets the text widget content and applies GetSubtitleFontSize().
       * Source allows Blueprint to differentiate styles (position, opacity, font weight).
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Subtitle")
      void OnSubtitleShown(const FText& Text, EVSubtitleSource Source);
  
      /**
       * Fires when the subtitle is cleared (manually or by auto-hide timer).
       * Blueprint plays the fade-out animation.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Subtitle")
      void OnSubtitleHidden();
  
  
  private:
  
      /** True while a subtitle is currently displayed. */
      bool bIsShowing = false;
  
      /** Timer handle for auto-hide when Duration > 0. */
      FTimerHandle AutoHideTimerHandle;
  
      /** Called by the auto-hide timer. */
      UFUNCTION()
      void HandleAutoHideTimer();
  };
  ```
- **MIRROR**: ABSTRACT_USERWIDGET_HEADER
- **IMPORTS**: `Blueprint/UserWidget.h`, `VTypes.h` (EVSubtitleSource)
- **GOTCHA**: `FTimerHandle AutoHideTimerHandle` must be a UPROPERTY or at minimum cleared in NativeDestruct — actually FTimerHandle is a plain struct, it's fine as a private member. BUT we must clear the timer in HideSubtitle so it doesn't fire after an explicit hide.
- **VALIDATE**: Abstract class; ShowSubtitle has Duration default value of 0.0f in header declaration; OnSubtitleShown/Hidden are BlueprintImplementableEvents

---

### Task 8: VSubtitleWidget.cpp — Create
- **ACTION**: Create implementation file
- **IMPLEMENT**:
  ```cpp
  #include "VSubtitleWidget.h"
  
  #include "VGameConstants.h"
  #include "Engine/GameInstance.h"
  
  // VValdruunGameInstance provides GetSettings() — include only in .cpp
  // Forward declaration is not sufficient here because we read settings fields.
  // If VValdruunGameInstance.h is not accessible, read from a settings subsystem instead.
  // Adjust include path if the GameInstance header lives in a different subdirectory.
  #include "VValdruunGameInstance.h"
  
  
  void UVSubtitleWidget::NativeConstruct()
  {
      Super::NativeConstruct();
      // No delegate bindings — VSubtitleWidget is driven by external callers.
      // bIsShowing defaults to false; auto-hide timer is inactive.
  }
  
  
  // =============================================================================
  // DRIVING API
  // =============================================================================
  
  void UVSubtitleWidget::ShowSubtitle(FText SubtitleText, EVSubtitleSource Source, float Duration)
  {
      // Respect the accessibility setting — callers do not need to guard.
      if (!IsSubtitlesEnabled())
      {
          return;
      }
  
      // Clear any pending auto-hide timer from a previous subtitle.
      if (GetWorld())
      {
          GetWorld()->GetTimerManager().ClearTimer(AutoHideTimerHandle);
      }
  
      bIsShowing = true;
      OnSubtitleShown(SubtitleText, Source);
  
      // Schedule auto-hide if the caller specified a duration.
      if (Duration > 0.0f && GetWorld())
      {
          GetWorld()->GetTimerManager().SetTimer(
              AutoHideTimerHandle,
              this,
              &UVSubtitleWidget::HandleAutoHideTimer,
              Duration,
              /*bLoop=*/false);
      }
  }
  
  void UVSubtitleWidget::HideSubtitle()
  {
      // Clear the auto-hide timer — we're hiding manually; timer should not fire again.
      if (GetWorld())
      {
          GetWorld()->GetTimerManager().ClearTimer(AutoHideTimerHandle);
      }
  
      if (!bIsShowing)
      {
          // Already hidden — no-op.
          return;
      }
  
      bIsShowing = false;
      OnSubtitleHidden();
  }
  
  void UVSubtitleWidget::SyncWithDialogueLine(FText DialogueLine)
  {
      // Duration 0 = manual clear (caller calls HideSubtitle when the node ends).
      ShowSubtitle(DialogueLine, EVSubtitleSource::Dialogue, 0.0f);
  }
  
  float UVSubtitleWidget::GetSubtitleFontSize() const
  {
      // Read the text size from game instance settings.
      // Falls back to 1.0f (Normal size) on any failure.
      UGameInstance* GI = GetGameInstance();
      if (!GI)
      {
          return 1.0f;
      }
  
      UVValdruunGameInstance* VGI = Cast<UVValdruunGameInstance>(GI);
      if (!VGI)
      {
          return 1.0f;
      }
  
      // Map EVTextSize to a font multiplier.
      // Values match the accessibility spec in CLAUDE.md § Core Design Rules.
      switch (VGI->GetCurrentSettings().TextSize)
      {
          case EVTextSize::Small:  return 0.85f;
          case EVTextSize::Normal: return 1.0f;
          case EVTextSize::Large:  return 1.25f;
          case EVTextSize::Huge:   return 1.5f;
          default:                 return 1.0f;
      }
  }
  
  bool UVSubtitleWidget::IsSubtitlesEnabled() const
  {
      UGameInstance* GI = GetGameInstance();
      UVValdruunGameInstance* VGI = GI ? Cast<UVValdruunGameInstance>(GI) : nullptr;
      if (!VGI)
      {
          // If we can't read settings, default to showing subtitles (accessibility-first).
          return true;
      }
      return VGI->GetCurrentSettings().bSubtitlesEnabled;
  }
  
  
  // =============================================================================
  // TIMER CALLBACK
  // =============================================================================
  
  void UVSubtitleWidget::HandleAutoHideTimer()
  {
      // Auto-hide timer fired — clear the subtitle.
      bIsShowing = false;
      OnSubtitleHidden();
  }
  ```
- **MIRROR**: NATIVECONSTRUCT_DELEGATE_BIND (NativeConstruct pattern, no bindings needed here)
- **IMPORTS**: `VGameConstants.h`, `Engine/GameInstance.h`, `VValdruunGameInstance.h`
- **GOTCHA**: `VValdruunGameInstance.h` path must be correct — if the file is in `Source/VGame/` directly, the include is just `"VValdruunGameInstance.h"`. Check the actual header location before writing. If `GetCurrentSettings()` or `bSubtitlesEnabled` field name doesn't match exactly, read the GameInstance header first and adjust. The FTimerHandle **must** be cleared in both HideSubtitle() and ShowSubtitle() — HideSubtitle because we're overriding the timer manually; ShowSubtitle because we must cancel any previous timer before starting a new one.
- **VALIDATE**: No `bIsShowing` read before a null-guard on World; timer is cleared in both HideSubtitle and at the start of ShowSubtitle; HandleAutoHideTimer has `UFUNCTION()` in the header

---

### Task 9: VPlatformHookLibrary.h — Create
- **ACTION**: Create header file
- **IMPLEMENT**:
  ```cpp
  #pragma once
  
  #include "CoreMinimal.h"
  #include "Kismet/BlueprintFunctionLibrary.h"
  #include "VTypes.h"
  #include "VPlatformHookLibrary.generated.h"
  
  
  /**
   * UVPlatformHookLibrary
   *
   * Static utility functions for platform-specific button labels.
   * Complements VButtonPromptLibrary (Phase 68) which provides icons —
   * this library provides the text label ("Press A", "Press Cross", "Press Enter")
   * for use in contextual hint text like "Press [A] to confirm" or HUD tooltips.
   *
   * SUPPORTED ACTIONS (11 standard actions):
   *   Confirm, Cancel, Menu, Sort, Skip, Interact, Attack, Guard, Skill, Burst, Quick
   *
   * Returns the ActionName FName as-is (wrapped in FText) if an unknown action is
   * requested, so missing entries are always visually identifiable.
   *
   * GDD reference: § 15 — Button Prompt System, § 16.3 — Platform Hooks
   */
  UCLASS()
  class VGAME_API UVPlatformHookLibrary : public UBlueprintFunctionLibrary
  {
      GENERATED_BODY()
  
  public:
  
      /**
       * Returns the localized button label for ActionName on DeviceType.
       *
       * ActionName examples (case-sensitive):
       *   "Confirm"  → "A" / "Cross" / "Enter"
       *   "Cancel"   → "B" / "Circle" / "Escape"
       *   "Menu"     → "Start" / "Options" / "Tab"
       *   "Sort"     → "Y" / "Triangle" / "R"
       *   "Skip"     → "A (Hold)" / "Cross (Hold)" / "Enter (Hold)"
       *   "Interact" → "A" / "Cross" / "F"
       *   "Attack"   → "X" / "Square" / "Z"
       *   "Guard"    → "LB" / "L1" / "Q"
       *   "Skill"    → "RB" / "R1" / "E"
       *   "Burst"    → "LT+RT" / "L2+R2" / "Shift+Space"
       *   "Quick"    → "X" / "Square" / "C"
       *
       * Returns ActionName as FText fallback for unknown actions (never returns empty).
       */
      UFUNCTION(BlueprintPure, Category = "Platform | Input",
                meta = (DisplayName = "Get Button Label"))
      static FText GetButtonLabel(FName ActionName, EVInputDeviceType DeviceType);
  
      /**
       * World-context version: finds AVValdruunPlayerController, reads
       * GetCurrentInputDevice(), then calls GetButtonLabel().
       * Blueprint callers with a World Context Object (e.g. widget BeginPlay) can
       * use this instead of manually passing the device type.
       *
       * Returns ActionName as FText fallback on any failure (null world, no controller).
       */
      UFUNCTION(BlueprintPure, Category = "Platform | Input",
                meta = (WorldContext = "WorldContextObject",
                        DisplayName = "Get Current Button Label"))
      static FText GetCurrentButtonLabel(FName ActionName, const UObject* WorldContextObject);
  
      /**
       * Returns true when DeviceType is any gamepad (Xbox or PlayStation).
       * Convenience wrapper for Blueprint branching.
       */
      UFUNCTION(BlueprintPure, Category = "Platform | Input")
      static bool IsUsingGamepad(EVInputDeviceType DeviceType);
  };
  ```
- **MIRROR**: ABSTRACT_USERWIDGET_HEADER (static BFL structure from VBlueprintQueryLibrary)
- **IMPORTS**: `Kismet/BlueprintFunctionLibrary.h`, `VTypes.h` (EVInputDeviceType)
- **GOTCHA**: `meta=(WorldContext="WorldContextObject")` is required for the world-context overload to work in Blueprint. The parameter name must match exactly. `BlueprintPure` is correct (no side effects). `DisplayName` is set to a human-readable string so the Blueprint node label looks clean.
- **VALIDATE**: Class inherits UBlueprintFunctionLibrary; both functions are `static`; no UPROPERTY fields (BFLs are stateless)

---

### Task 10: VPlatformHookLibrary.cpp — Create
- **ACTION**: Create implementation file
- **IMPLEMENT**:
  ```cpp
  #include "VPlatformHookLibrary.h"
  
  #include "Input/VPlayerController.h"
  #include "Kismet/GameplayStatics.h"
  
  
  FText UVPlatformHookLibrary::GetButtonLabel(FName ActionName, EVInputDeviceType DeviceType)
  {
      // Static lookup table: ActionName → [KB/Mouse label, Xbox label, PS label].
      // To add a new action: append a row; do not change existing row order.
      struct FButtonRow
      {
          FName Action;
          FString KB;
          FString Xbox;
          FString PS;
      };
  
      static const FButtonRow Table[] =
      {
          { "Confirm",   "Enter",       "A",       "Cross"      },
          { "Cancel",    "Escape",      "B",       "Circle"     },
          { "Menu",      "Tab",         "Start",   "Options"    },
          { "Sort",      "R",           "Y",       "Triangle"   },
          { "Skip",      "Enter (Hold)","A (Hold)","Cross (Hold)"},
          { "Interact",  "F",           "A",       "Cross"      },
          { "Attack",    "Z",           "X",       "Square"     },
          { "Guard",     "Q",           "LB",      "L1"         },
          { "Skill",     "E",           "RB",      "R1"         },
          { "Burst",     "Shift+Space", "LT+RT",   "L2+R2"      },
          { "Quick",     "C",           "X",       "Square"     },
      };
  
      for (const FButtonRow& Row : Table)
      {
          if (Row.Action == ActionName)
          {
              switch (DeviceType)
              {
                  case EVInputDeviceType::KeyboardMouse:      return FText::FromString(Row.KB);
                  case EVInputDeviceType::XboxGamepad:        return FText::FromString(Row.Xbox);
                  case EVInputDeviceType::PlayStationGamepad: return FText::FromString(Row.PS);
                  default:                                    return FText::FromString(Row.KB);
              }
          }
      }
  
      // Unknown action — return the action name itself so it's always identifiable.
      UE_LOG(LogTemp, Warning,
          TEXT("UVPlatformHookLibrary::GetButtonLabel — Unknown ActionName '%s'. "
               "Add a row to the lookup table in VPlatformHookLibrary.cpp."),
          *ActionName.ToString());
  
      return FText::FromName(ActionName);
  }
  
  FText UVPlatformHookLibrary::GetCurrentButtonLabel(FName ActionName, const UObject* WorldContextObject)
  {
      if (!WorldContextObject)
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVPlatformHookLibrary::GetCurrentButtonLabel — WorldContextObject is null. "
                   "Falling back to KeyboardMouse labels."));
          return GetButtonLabel(ActionName, EVInputDeviceType::KeyboardMouse);
      }
  
      UWorld* World = WorldContextObject->GetWorld();
      if (!World)
      {
          return GetButtonLabel(ActionName, EVInputDeviceType::KeyboardMouse);
      }
  
      APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
      AVValdruunPlayerController* VPC = Cast<AVValdruunPlayerController>(PC);
      if (!VPC)
      {
          return GetButtonLabel(ActionName, EVInputDeviceType::KeyboardMouse);
      }
  
      return GetButtonLabel(ActionName, VPC->GetCurrentInputDevice());
  }
  
  bool UVPlatformHookLibrary::IsUsingGamepad(EVInputDeviceType DeviceType)
  {
      return DeviceType == EVInputDeviceType::XboxGamepad ||
             DeviceType == EVInputDeviceType::PlayStationGamepad;
  }
  ```
- **MIRROR**: VBlueprintQueryLibrary static function pattern
- **IMPORTS**: `Input/VPlayerController.h`, `Kismet/GameplayStatics.h`
- **GOTCHA**: `static const FButtonRow Table[]` — `static const` on the local array means it is initialized once and lives in static storage. No heap allocation per call. The range-based for loop is safe on a C-array. Never use `constexpr` on the array because FString construction is not constexpr-compatible. `FText::FromString(Row.Xbox)` is fine for display-only text labels (no localization needed for button names).
- **VALIDATE**: 11 rows in table; all 3 device types handled in switch; fallback path returns FText::FromName; GetCurrentButtonLabel falls back to KB/Mouse on any null guard failure

---

## Testing Strategy

### Unit Tests

| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| VQuestTrackerWidget::ShouldBeVisible | Combat context + quest tracked | false | No |
| VQuestTrackerWidget::ShouldBeVisible | Exploration context + quest tracked | true | No |
| VQuestTrackerWidget::ShouldBeVisible | Exploration context + no quest | false | Yes |
| VQuestTrackerWidget::CycleTrackedQuest | 3 active quests, at index 2 | wraps to index 0 | Yes (wrap-around) |
| VQuestTrackerWidget::HandleQuestCompleted | Completes only tracked quest | TrackedQuestID = NAME_None | Yes |
| VSubtitleWidget::ShowSubtitle | bSubtitlesEnabled = false | no-op; bIsShowing = false | Yes |
| VSubtitleWidget::ShowSubtitle | Duration = 0.5f | timer set; auto-hide fires | No |
| VSubtitleWidget::HideSubtitle | Nothing showing | no-op (no crash) | Yes |
| VPlatformHookLibrary::GetButtonLabel | "Confirm", Xbox | "A" | No |
| VPlatformHookLibrary::GetButtonLabel | "Confirm", PS | "Cross" | No |
| VPlatformHookLibrary::GetButtonLabel | "UnknownAction", any device | FText from ActionName | Yes (unknown) |
| VPlayerController context change | SetInputContextCombat | OnInputContextChanged broadcast with Exploration → Combat | No |

### Edge Cases Checklist
- [x] VQuestTrackerWidget with no quests (RefreshActiveQuestList returns empty — no crash)
- [x] VQuestTrackerWidget when QuestData->ObjectiveDescriptions has fewer entries than ObjectiveIDs
- [x] VSubtitleWidget ShowSubtitle called while subtitle already showing (timer reset correctly)
- [x] VSubtitleWidget HideSubtitle when timer is active (timer cleared before returning)
- [x] VPlatformHookLibrary with null WorldContextObject in GetCurrentButtonLabel
- [x] VPlayerController SetInputContextMenu called before any base context (OldContext = None)
- [x] VQuestTrackerWidget NativeDestruct before VQuestManager shuts down (weak ptr guard)

---

## Validation Commands

### Static Analysis
```bash
# clangd diagnostics — pre-existing UE5 false positives (CoreMinimal.h, UCLASS, int32)
# are expected and do NOT indicate real errors. UBT resolves them at compile time.
# Focus only on logic errors: missing includes, undefined types, signature mismatches.
```
EXPECT: No new errors beyond pre-existing UE5 false positives

### Unit Tests
```bash
# UE5 — no standalone unit test runner. Validation via in-engine Blueprint integration.
# Static analysis of logic paths above is the validation method for this project.
```
EXPECT: All logic paths verified via code review above

### Build
```bash
# Triggered in-engine via UBT. No separate compile step available in project workflow.
```
EXPECT: Zero compilation errors when UBT processes the new files

### Manual Validation
- [ ] VQuestTrackerWidget visible in Exploration after starting a quest
- [ ] VQuestTrackerWidget hides when entering Combat (SetInputContextCombat fires)
- [ ] CycleTrackedQuest cycles through active quests and wraps
- [ ] VSubtitleWidget shows text when ShowSubtitle is called from Blueprint
- [ ] VSubtitleWidget does NOT show when subtitles are disabled in settings
- [ ] VSubtitleWidget auto-hides after Duration seconds when Duration > 0
- [ ] VPlatformHookLibrary::GetCurrentButtonLabel returns correct label for current device
- [ ] Platform label text changes when switching KB ↔ Gamepad

---

## Acceptance Criteria
- [ ] All 10 tasks completed
- [ ] OnInputContextChanged fires in all 5 VPlayerController context-switch methods
- [ ] VQuestTrackerWidget binds to VQuestManager and VPlayerController in NativeConstruct; unbinds in NativeDestruct
- [ ] VQuestTrackerWidget correctly auto-tracks first quest; cycles on CycleTrackedQuest; auto-advances on quest complete
- [ ] VSubtitleWidget ShowSubtitle is a no-op when subtitles disabled; auto-hides when Duration > 0
- [ ] GetSubtitleFontSize returns correct multipliers for all 4 EVTextSize values
- [ ] VPlatformHookLibrary covers all 11 standard actions × 3 device types
- [ ] GetCurrentButtonLabel falls back gracefully on null world/controller
- [ ] No VTypes.h enums removed or reordered (Phase 73 and earlier blocks untouched)
- [ ] No new Build.cs changes required

## Completion Checklist
- [ ] Code follows UFUNCTION() requirement for all dynamic delegate handlers
- [ ] Error handling: all null guards logged with meaningful messages
- [ ] Logging follows UE_LOG(LogTemp, Warning/Log, ...) pattern throughout codebase
- [ ] NativeConstruct/NativeDestruct are symmetric (every AddDynamic has a matching RemoveDynamic)
- [ ] No hardcoded numbers — all Z-orders and durations reference ValdruunConstants namespace
- [ ] VSubtitleWidget.cpp include for VValdruunGameInstance — verify exact header path before writing
- [ ] VQuestData::ObjectiveDescriptions field name — verify matches actual field name in VQuestData.h before using in BuildEntry()
- [ ] No unnecessary scope additions (no quest sorting, no objective distance, no platform SDK)
- [ ] Self-contained — no questions needed during implementation

## Risks

| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VValdruunGameInstance::GetCurrentSettings() method name differs | Medium | Low | Read VValdruunGameInstance.h before implementing VSubtitleWidget.cpp; adjust method name and field names to match |
| VQuestData::ObjectiveDescriptions field may not exist or have different name | Medium | Medium | Read VQuestData.h fully before writing BuildEntry(); adjust field references |
| VQuestManager::GetActiveQuests() may return const ref or copy — affects loop signature | Low | Low | Read VQuestManager.h GetActiveQuests() declaration before writing RefreshActiveQuestList() |
| SetInputContextMenu fires OldContext = Menu (recursive if called twice) | Low | Low | CachedInputContext guard in HandleInputContextChanged ensures no double-fire side effects |

## Notes

- **OnInputContextChanged and ExitMenuContext**: ExitMenuContext broadcasts `(Menu → CurrentContext)` not `(OldContext → CurrentContext)` because CurrentContext holds the base context that was active before Menu was stacked. The Menu enum value is the most meaningful "old" context to broadcast here.
- **VSubtitleWidget drives, Blueprint wires**: VSubtitleWidget deliberately has no self-binding logic. VHUD Blueprint is the router — it receives dialogue/cinematic events and calls ShowSubtitle(). This keeps VSubtitleWidget testable in isolation and avoids a direct C++ dependency between VSubtitleWidget and VDialogueManager.
- **VPlatformHookLibrary button label table**: The 11 actions cover GDD button actions. Keyboard bindings (Z=Attack, Q=Guard, etc.) are reasonable defaults. Brenden should review the KB column and adjust to match the actual input mappings once the Enhanced Input project settings are finalized.
- **Future extension**: If a platform SDK (PS5 SDK, Xbox GDK) is added in a future phase, VPlatformHookLibrary is the correct place to add platform service calls (trophy unlock, rich presence). The static BFL pattern means those calls can be added without changing callers.
