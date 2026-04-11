# Plan: Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks

## Summary

Three independent UI/systems: a persistent Quest Tracker overlay that shows the tracked
quest's active objective during exploration; a Subtitle Widget that displays speaker-tagged
captions during cinematics, voice lines, and dialogue; and a Platform Manager that wraps
UE5's Online Subsystem for rich presence, cloud saves, and platform achievement routing.

## User Story
As a player, I want to see my active quest objective at a glance without opening the journal,
read subtitles during all voiced content, and have the game properly integrate with platform
services (rich presence, cloud saves).

## Problem → Solution
- Quest HUD: No persistent in-world objective tracker exists → add VQuestTrackerWidget overlay
- Subtitle Sync: No subtitle layer exists for cinematics/voice lines → add VSubtitleWidget
- Platform Hooks: No platform service integration → add VPlatformManager subsystem

## Metadata
- **Complexity**: Large
- **Source PRD**: N/A (README + user clarification)
- **PRD Phase**: Phase 69
- **Estimated Files**: 9 (3 new .h/.cpp pairs + VTypes.h + VGameConstants.h + VQuestManager.h/.cpp)

---

## UX Design

### Before
No quest objective visible during exploration. No subtitle overlay during cinematics.
No platform service integration.

### After
Top-right quest tracker strip (auto-hides in combat/cutscene/menu). Bottom-center subtitle
bar (accessible text size, speaker tag, auto-dismiss). Platform presence + cloud save wired.

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Exploration HUD | No quest tracker | Tracked quest name + objective | Cycle with shortcut |
| Combat | N/A | Quest tracker hidden | Auto via OnCombatStarted |
| Cinematic | No subtitles | Subtitle bar with speaker tag | Binds OnCinematicBeatCompleted |
| Dialogue | Text in dialogue box only | Subtitle bar also visible | Binds OnNodeDisplayed |
| Platform | No service hooks | Rich presence + cloud save | VPlatformManager subsystem |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/Quests/VQuestManager.h` | all | FVQuestInstance, delegate names, subsystem pattern |
| P0 | `Valdruun/Source/VGame/Core/VGameEventDispatcher.h` | all | Delegates to bind for context detection |
| P0 | `Valdruun/Source/VGame/Cinematics/VCinematicManager.h` | all | OnCinematicStarted/Ended/BeatCompleted |
| P0 | `Valdruun/Source/VGame/Input/VPlayerController.h` | all | EVInputContext, IsMenuContextActive() |
| P1 | `Valdruun/Source/VGame/Dialogue/VDialogueWidget.h` | all | NativeConstruct/Destruct delegate pattern |
| P1 | `Valdruun/Source/VGame/UI/VHUD.h` | all | ZOrder reference, combat context pattern |
| P1 | `Valdruun/Source/VGame/UI/VButtonPromptWidget.h` | all | Phase 68 delegate lifecycle example |
| P2 | `Valdruun/Source/VGame/VGameConstants.h` | Phase 65-68 blocks | ZOrder naming convention |
| P2 | `Valdruun/Source/VGame/VTypes.h` | Phase 68 block | Enum addition convention |

---

## Patterns to Mirror

### NAMING_CONVENTION
```cpp
// SOURCE: Dialogue/VDialogueWidget.h:53-54
UCLASS(Abstract)
class VGAME_API UVDialogueWidget : public UUserWidget
// All new widgets: Abstract UUserWidget, V prefix, VGAME_API
```

### NATIVE_CONSTRUCT_LIFECYCLE
```cpp
// SOURCE: UI/VButtonPromptWidget.h (Phase 68)
virtual void NativeConstruct() override;   // bind delegates here
virtual void NativeDestruct()  override;   // unbind delegates here (prevent dangling)
// UFUNCTION() required on all AddDynamic targets
```

### DELEGATE_BINDING
```cpp
// SOURCE: Dialogue/VDialogueWidget.h:69-74
virtual void NativeConstruct() override;
UFUNCTION()
void HandleOnNodeDisplayed(FName NodeID);       // bound via AddDynamic in NativeConstruct
UFUNCTION()
void HandleOnDialogueEnded(FName DialogueID);   // unbound via RemoveDynamic in NativeDestruct
```

### GAMEINSTANCE_SUBSYSTEM
```cpp
// SOURCE: Cinematics/VCinematicManager.h:122-138
UCLASS()
class VGAME_API UVCinematicManager : public UGameInstanceSubsystem
{
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
```

### CONSTANTS_BLOCK
```cpp
// SOURCE: VGameConstants.h (Phase 68 block — end of file)
// ─── Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks ────────────
namespace ValdruunConstants
{
    // All new constants go here, under the Phase 69 comment header
}
```

### VTYPES_ENUM
```cpp
// SOURCE: VTypes.h (Phase 68 block)
UENUM(BlueprintType)
enum class EVPlatformType : uint8
{
    PC          UMETA(DisplayName = "PC"),
    Xbox        UMETA(DisplayName = "Xbox"),
    PlayStation UMETA(DisplayName = "PlayStation"),
    Unknown     UMETA(DisplayName = "Unknown")
};
```

### QUEST_MANAGER_ADDITION
```cpp
// SOURCE: Quests/VQuestManager.h:206-207 — GetAllActiveQuests() pattern
UFUNCTION(BlueprintPure, Category = "Quests")
TArray<FVQuestInstance> GetAllActiveQuests() const;
// New methods follow the same UFUNCTION + Category convention
```

### ZORDER_PATTERN
```cpp
// SOURCE: VGameConstants.h Phase 57-68 blocks
constexpr int32 QuestTrackerWidgetZOrder = 40;   // below status bars, above world
constexpr int32 SubtitleWidgetZOrder     = 45;   // just above tracker
```

### BLUEPRINT_IMPLEMENTABLE_EVENT
```cpp
// SOURCE: Dialogue/VDialogueWidget.h:162-163
UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
void OnNodeDisplayed(const FText& DialogueText, const FText& SpeakerName, bool bHasChoices);
// Every visual update is a BlueprintImplementableEvent — never draw from C++
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Valdruun/Source/VGame/VTypes.h` | UPDATE | Add `EVPlatformType` enum (Phase 69 block) |
| `Valdruun/Source/VGame/VGameConstants.h` | UPDATE | Add Phase 69 constants block |
| `Valdruun/Source/VGame/Quests/VQuestManager.h` | UPDATE | Add TrackedQuestID, SetTrackedQuest, GetTrackedQuestInstance, OnTrackedQuestChanged |
| `Valdruun/Source/VGame/Quests/VQuestManager.cpp` | UPDATE | Implement 3 new tracked-quest methods |
| `Valdruun/Source/VGame/UI/VQuestTrackerWidget.h` | CREATE | Abstract UUserWidget — persistent exploration overlay |
| `Valdruun/Source/VGame/UI/VQuestTrackerWidget.cpp` | CREATE | NativeConstruct/Destruct + delegate handlers |
| `Valdruun/Source/VGame/UI/VSubtitleWidget.h` | CREATE | Abstract UUserWidget — lower-third subtitle bar |
| `Valdruun/Source/VGame/UI/VSubtitleWidget.cpp` | CREATE | Show/clear + cinematic and dialogue binding |
| `Valdruun/Source/VGame/Core/VPlatformManager.h` | CREATE | UGameInstanceSubsystem — platform service wrapper |
| `Valdruun/Source/VGame/Core/VPlatformManager.cpp` | CREATE | IOnlineSubsystem init, rich presence, cloud save |

## NOT Building
- Quest journal / full quest list screen (separate widget, pending phase)
- Subtitle editor or subtitle DataAsset — subtitles come from VDialogueNode and VCinematicData fields, not a separate asset
- Platform achievement unlock logic — only hooking the routing layer; actual unlock calls come from VAchievementManager Phase 21
- Subtitle rendering for typewriter / text animation — entirely Blueprint
- Multiplayer or any networked state (Valdruun is single-player)
- Party/friend presence (platform friend queries)

---

## Step-by-Step Tasks

### Task 1: VTypes.h — EVPlatformType enum
- **ACTION**: Append a `// ─── Phase 69` section after the Phase 68 block
- **IMPLEMENT**:
  ```cpp
  // ─── Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks ───────────
  UENUM(BlueprintType)
  enum class EVPlatformType : uint8
  {
      PC          UMETA(DisplayName = "PC"),
      Xbox        UMETA(DisplayName = "Xbox"),
      PlayStation UMETA(DisplayName = "PlayStation"),
      Unknown     UMETA(DisplayName = "Unknown")
  };
  ```
- **MIRROR**: Phase 68 enum block in VTypes.h
- **IMPORTS**: None (VTypes.h is self-contained)
- **GOTCHA**: The Phase 68 block ends with `};` to close the last enum. The new block goes AFTER that closing brace, not inside it.
- **VALIDATE**: Grep VTypes.h for `EVPlatformType` — should appear once; no duplicate `};` errors

### Task 2: VGameConstants.h — Phase 69 constants block
- **ACTION**: Append after the Phase 68 constants block inside the `ValdruunConstants` namespace
- **IMPLEMENT**:
  ```cpp
  // ─── Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks ───────────
  constexpr int32  QuestTrackerWidgetZOrder       = 40;   // exploration overlay
  constexpr int32  SubtitleWidgetZOrder           = 45;   // above tracker
  constexpr float  SubtitleAutoDismissSeconds     = 5.0f; // fallback when no explicit duration
  constexpr float  SubtitleFadeInSeconds          = 0.2f; // quick in
  constexpr float  SubtitleFadeOutSeconds         = 0.4f; // soft out
  constexpr int32  QuestTrackerMaxObjectiveChars  = 80;   // truncate long objectives with "..."
  constexpr FStringView PlatformCloudSavePrefix   = TEXT("ValdruunSave_"); // prepended to slot name
  ```
- **MIRROR**: Phase 68 VGameConstants.h constants block
- **IMPORTS**: None
- **GOTCHA**: `FStringView` is a UE5 type — use `TEXT("ValdruunSave_")` literal directly in code instead of a constexpr FStringView; use `constexpr char PlatformCloudSavePrefix[] = "ValdruunSave_";` (no TEXT macro for constexpr char[])
- **VALIDATE**: Check VGameConstants.h — no duplicate constant names

### Task 3: VQuestManager.h — TrackedQuest additions
- **ACTION**: Add 3 new public API functions + 1 delegate + 1 private field after the existing DELEGATES section
- **IMPLEMENT** (in the QUEST QUERIES section, after GetAllActiveQuests):
  ```cpp
  /**
   * Set the quest that VQuestTrackerWidget displays in the HUD overlay.
   * Pass NAME_None to clear the tracked quest (widget shows nothing).
   * No-op if QuestID is already tracked. Broadcasts OnTrackedQuestChanged.
   * If QuestID is not currently active, clears the tracked quest and logs a warning.
   *
   * @param QuestID  The quest to track. NAME_None to clear.
   */
  UFUNCTION(BlueprintCallable, Category = "Quests")
  void SetTrackedQuest(FName QuestID);

  /** Returns the ID of the currently tracked quest, or NAME_None if none. */
  UFUNCTION(BlueprintPure, Category = "Quests")
  FName GetTrackedQuestID() const;

  /**
   * Returns the runtime instance of the tracked quest, or an invalid instance if
   * no quest is tracked or the tracked quest is no longer active.
   * VQuestTrackerWidget calls this to read the current objective text.
   * Caller must check FVQuestInstance::IsValid() before using the result.
   */
  UFUNCTION(BlueprintPure, Category = "Quests")
  FVQuestInstance GetTrackedQuestInstance() const;
  ```
- **IMPLEMENT** (new delegate after OnQuestCompleted in DELEGATES section):
  ```cpp
  /**
   * Broadcast when the tracked quest changes (including when cleared to NAME_None).
   * VQuestTrackerWidget binds to this to refresh its displayed objective.
   */
  UPROPERTY(BlueprintAssignable, Category = "Quests")
  FOnTrackedQuestChanged OnTrackedQuestChanged;
  ```
- **IMPLEMENT** (new delegate declaration after FOnDecisionFlagChanged at top of file):
  ```cpp
  /** Fired when SetTrackedQuest changes the active tracked quest. */
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTrackedQuestChanged, FName, NewTrackedQuestID);
  ```
- **IMPLEMENT** (private field after CompletedQuests):
  ```cpp
  /** The quest currently pinned to the HUD tracker. NAME_None if none. */
  UPROPERTY()
  FName TrackedQuestID = NAME_None;
  ```
- **MIRROR**: VQuestManager.h existing delegate + BlueprintCallable patterns
- **IMPORTS**: None (FVQuestInstance already included)
- **VALIDATE**: Header compiles — check FVQuestInstance and FOnTrackedQuestChanged are visible at all use sites

### Task 4: VQuestManager.cpp — TrackedQuest implementations
- **ACTION**: Add 3 method bodies in VQuestManager.cpp, in a new `// TRACKED QUEST` section
- **IMPLEMENT**:
  ```cpp
  // =============================================================================
  // TRACKED QUEST
  // =============================================================================

  void UVQuestManager::SetTrackedQuest(FName QuestID)
  {
      if (TrackedQuestID == QuestID)
      {
          return; // no change — don't broadcast redundantly
      }

      if (!QuestID.IsNone() && !IsQuestActive(QuestID))
      {
          UE_LOG(LogTemp, Warning,
              TEXT("UVQuestManager::SetTrackedQuest — QuestID '%s' is not active. "
                   "Clearing tracked quest."),
              *QuestID.ToString());
          QuestID = NAME_None;
      }

      TrackedQuestID = QuestID;
      OnTrackedQuestChanged.Broadcast(TrackedQuestID);

      UE_LOG(LogTemp, Log,
          TEXT("UVQuestManager: Tracked quest changed to '%s'."),
          *TrackedQuestID.ToString());
  }

  FName UVQuestManager::GetTrackedQuestID() const
  {
      return TrackedQuestID;
  }

  FVQuestInstance UVQuestManager::GetTrackedQuestInstance() const
  {
      if (TrackedQuestID.IsNone())
      {
          return FVQuestInstance{}; // invalid instance — caller checks IsValid()
      }

      return GetActiveQuestInstance(TrackedQuestID);
  }
  ```
- **GOTCHA**: When a tracked quest completes, TrackedQuestID must be cleared. Add a call to `SetTrackedQuest(NAME_None)` inside `FinalizeQuestCompletion()` when the completing quest matches TrackedQuestID. Read VQuestManager.cpp to find FinalizeQuestCompletion and add that one line.
- **MIRROR**: Existing VQuestManager.cpp method body style (log pattern, guard-then-execute)
- **VALIDATE**: `SetTrackedQuest(NAME_None)` guard in FinalizeQuestCompletion — grep for it after writing

### Task 5: VQuestTrackerWidget.h — Header
- **ACTION**: Create new file at `Valdruun/Source/VGame/UI/VQuestTrackerWidget.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once

  #include "CoreMinimal.h"
  #include "Blueprint/UserWidget.h"
  #include "Quests/VQuestManager.h"  // FVQuestInstance
  #include "VQuestTrackerWidget.generated.h"

  // Forward declarations
  class UVQuestManager;
  class UVGameEventDispatcher;
  class UVCinematicManager;

  /**
   * UVQuestTrackerWidget
   *
   * Persistent exploration-only HUD overlay showing the currently tracked
   * quest name and its active (first incomplete) objective text.
   *
   * Auto-hides when: combat is active, a cinematic is playing, or a menu
   * is open. Reappears automatically when exploration resumes.
   *
   * Blueprint implements all visual rendering. C++ owns visibility gating,
   * objective text derivation, and quest cycling logic.
   *
   * GDD reference: Phase 69 — Quest HUD
   */
  UCLASS(Abstract)
  class VGAME_API UVQuestTrackerWidget : public UUserWidget
  {
      GENERATED_BODY()

  public:

      virtual void NativeConstruct() override;
      virtual void NativeDestruct()  override;

      // ──────────────────────────────────────────────────────────────────
      // BLUEPRINT-CALLABLE — wired to input bindings by VHUD Blueprint
      // ──────────────────────────────────────────────────────────────────

      /**
       * Cycle to the next active quest in VQuestManager::GetAllActiveQuests().
       * Wraps around. No-op if no quests are active.
       * Called by Blueprint when the player presses the cycle-quest shortcut.
       */
      UFUNCTION(BlueprintCallable, Category = "QuestTracker")
      void CycleTrackedQuest();

      /**
       * Called by VHUD Blueprint when a menu screen opens or closes.
       * Adjusts bMenuOpen visibility flag and calls RefreshVisibility().
       *
       * @param bOpen  True when a menu just opened, false when it closed.
       */
      UFUNCTION(BlueprintCallable, Category = "QuestTracker")
      void NotifyMenuStateChanged(bool bOpen);


      // ──────────────────────────────────────────────────────────────────
      // DISPLAY QUERIES — Blueprint reads these every relevant tick
      // ──────────────────────────────────────────────────────────────────

      /**
       * Returns the display title of the tracked quest.
       * Returns FText::GetEmpty() if no quest is tracked.
       */
      UFUNCTION(BlueprintPure, Category = "QuestTracker")
      FText GetTrackedQuestTitle() const;

      /**
       * Returns the text of the first incomplete objective of the tracked quest.
       * Truncated to QuestTrackerMaxObjectiveChars (80) with "…" if longer.
       * Returns FText::GetEmpty() if no quest is tracked.
       */
      UFUNCTION(BlueprintPure, Category = "QuestTracker")
      FText GetCurrentObjectiveText() const;

      /**
       * Returns true if the tracker should be visible right now.
       * False when: bCombatActive || bCutsceneActive || bMenuOpen || no active quests.
       * Blueprint binds this to the root widget's visibility (Visible vs Collapsed).
       */
      UFUNCTION(BlueprintPure, Category = "QuestTracker")
      bool ShouldBeVisible() const;

      /**
       * Returns the number of currently active quests.
       * Blueprint uses this to show/hide the cycle arrow indicator.
       */
      UFUNCTION(BlueprintPure, Category = "QuestTracker")
      int32 GetActiveQuestCount() const;


      // ──────────────────────────────────────────────────────────────────
      // BLUEPRINT EVENTS
      // ──────────────────────────────────────────────────────────────────

      /**
       * Fired when the tracked quest or its active objective changes.
       * Blueprint refreshes the quest title and objective text widgets.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "QuestTracker")
      void OnTrackerContentChanged();

      /**
       * Fired when the visibility state changes (shown ↔ hidden).
       * Blueprint animates in or out accordingly.
       *
       * @param bNowVisible  True if the tracker just became visible.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "QuestTracker")
      void OnVisibilityChanged(bool bNowVisible);


  private:

      // Cached subsystem refs (set in NativeConstruct, cleared in NativeDestruct)
      UPROPERTY()
      TWeakObjectPtr<UVQuestManager> CachedQuestManager;

      UPROPERTY()
      TWeakObjectPtr<UVGameEventDispatcher> CachedDispatcher;

      UPROPERTY()
      TWeakObjectPtr<UVCinematicManager> CachedCinematicManager;

      // Visibility gating flags — all three must be false for the tracker to show
      bool bCombatActive   = false;
      bool bCutsceneActive = false;
      bool bMenuOpen       = false;

      // Previous visibility state — used to fire OnVisibilityChanged only on change
      bool bWasVisible = false;

      /** Calls ShouldBeVisible(), compares to bWasVisible, fires OnVisibilityChanged on change. */
      void RefreshVisibility();

      // Delegate handlers (all require UFUNCTION() for AddDynamic)
      UFUNCTION() void HandleTrackedQuestChanged(FName NewQuestID);
      UFUNCTION() void HandleObjectiveCompleted(FName QuestID, FName ObjectiveID);
      UFUNCTION() void HandleQuestCompleted(FName QuestID);
      UFUNCTION() void HandleCombatStarted(FName FirstEnemy, bool bIsBoss);
      UFUNCTION() void HandleCombatEnded(bool bVictory, int32 Gold, int32 XP);
      UFUNCTION() void HandleCinematicStarted(FName CinematicID);
      UFUNCTION() void HandleCinematicEnded(FName CinematicID, bool bWasSkipped);
  };
  ```
- **MIRROR**: VDialogueWidget.h private UFUNCTION handler pattern
- **IMPORTS**: VQuestManager.h (FVQuestInstance), Blueprint/UserWidget.h
- **VALIDATE**: All delegate handlers have `UFUNCTION()` — required for AddDynamic

### Task 6: VQuestTrackerWidget.cpp — Implementation
- **ACTION**: Create new file at `Valdruun/Source/VGame/UI/VQuestTrackerWidget.cpp`
- **IMPLEMENT**:
  ```cpp
  #include "VQuestTrackerWidget.h"
  #include "Quests/VQuestManager.h"
  #include "Core/VGameEventDispatcher.h"
  #include "Cinematics/VCinematicManager.h"
  #include "VGameConstants.h"
  #include "Engine/GameInstance.h"

  void UVQuestTrackerWidget::NativeConstruct()
  {
      Super::NativeConstruct();

      UGameInstance* GI = GetGameInstance();
      if (!GI) { return; }

      CachedQuestManager       = GI->GetSubsystem<UVQuestManager>();
      CachedDispatcher         = GI->GetSubsystem<UVGameEventDispatcher>();
      CachedCinematicManager   = GI->GetSubsystem<UVCinematicManager>();

      if (CachedQuestManager.IsValid())
      {
          CachedQuestManager->OnTrackedQuestChanged .AddDynamic(this, &UVQuestTrackerWidget::HandleTrackedQuestChanged);
          CachedQuestManager->OnObjectiveCompleted  .AddDynamic(this, &UVQuestTrackerWidget::HandleObjectiveCompleted);
          CachedQuestManager->OnQuestCompleted      .AddDynamic(this, &UVQuestTrackerWidget::HandleQuestCompleted);
      }

      if (CachedDispatcher.IsValid())
      {
          CachedDispatcher->OnCombatStarted.AddDynamic(this, &UVQuestTrackerWidget::HandleCombatStarted);
          CachedDispatcher->OnCombatEnded  .AddDynamic(this, &UVQuestTrackerWidget::HandleCombatEnded);
      }

      if (CachedCinematicManager.IsValid())
      {
          CachedCinematicManager->OnCinematicStarted.AddDynamic(this, &UVQuestTrackerWidget::HandleCinematicStarted);
          CachedCinematicManager->OnCinematicEnded  .AddDynamic(this, &UVQuestTrackerWidget::HandleCinematicEnded);
      }

      // Auto-track the first active quest if none is tracked yet.
      if (CachedQuestManager.IsValid() && CachedQuestManager->GetTrackedQuestID().IsNone())
      {
          TArray<FVQuestInstance> Active = CachedQuestManager->GetAllActiveQuests();
          if (Active.Num() > 0 && Active[0].IsValid())
          {
              CachedQuestManager->SetTrackedQuest(Active[0].QuestData->QuestID);
          }
      }

      RefreshVisibility();
  }

  void UVQuestTrackerWidget::NativeDestruct()
  {
      if (CachedQuestManager.IsValid())
      {
          CachedQuestManager->OnTrackedQuestChanged .RemoveDynamic(this, &UVQuestTrackerWidget::HandleTrackedQuestChanged);
          CachedQuestManager->OnObjectiveCompleted  .RemoveDynamic(this, &UVQuestTrackerWidget::HandleObjectiveCompleted);
          CachedQuestManager->OnQuestCompleted      .RemoveDynamic(this, &UVQuestTrackerWidget::HandleQuestCompleted);
      }

      if (CachedDispatcher.IsValid())
      {
          CachedDispatcher->OnCombatStarted.RemoveDynamic(this, &UVQuestTrackerWidget::HandleCombatStarted);
          CachedDispatcher->OnCombatEnded  .RemoveDynamic(this, &UVQuestTrackerWidget::HandleCombatEnded);
      }

      if (CachedCinematicManager.IsValid())
      {
          CachedCinematicManager->OnCinematicStarted.RemoveDynamic(this, &UVQuestTrackerWidget::HandleCinematicStarted);
          CachedCinematicManager->OnCinematicEnded  .RemoveDynamic(this, &UVQuestTrackerWidget::HandleCinematicEnded);
      }

      Super::NativeDestruct();
  }

  // ─── Public API ──────────────────────────────────────────────────────────────

  void UVQuestTrackerWidget::CycleTrackedQuest()
  {
      if (!CachedQuestManager.IsValid()) { return; }

      TArray<FVQuestInstance> Active = CachedQuestManager->GetAllActiveQuests();
      if (Active.Num() == 0) { return; }

      // Find current index, advance by 1 (wrap).
      FName Current = CachedQuestManager->GetTrackedQuestID();
      int32 CurrentIdx = Active.IndexOfByPredicate([&Current](const FVQuestInstance& Q)
      {
          return Q.IsValid() && Q.QuestData->QuestID == Current;
      });

      const int32 NextIdx = (CurrentIdx == INDEX_NONE)
          ? 0
          : (CurrentIdx + 1) % Active.Num();

      if (Active[NextIdx].IsValid())
      {
          CachedQuestManager->SetTrackedQuest(Active[NextIdx].QuestData->QuestID);
      }
  }

  void UVQuestTrackerWidget::NotifyMenuStateChanged(bool bOpen)
  {
      bMenuOpen = bOpen;
      RefreshVisibility();
  }

  FText UVQuestTrackerWidget::GetTrackedQuestTitle() const
  {
      if (!CachedQuestManager.IsValid()) { return FText::GetEmpty(); }

      FVQuestInstance Inst = CachedQuestManager->GetTrackedQuestInstance();
      if (!Inst.IsValid()) { return FText::GetEmpty(); }

      return Inst.QuestData->QuestTitle;
  }

  FText UVQuestTrackerWidget::GetCurrentObjectiveText() const
  {
      if (!CachedQuestManager.IsValid()) { return FText::GetEmpty(); }

      FVQuestInstance Inst = CachedQuestManager->GetTrackedQuestInstance();
      if (!Inst.IsValid()) { return FText::GetEmpty(); }

      // Find the first objective not yet completed.
      for (const FName& ObjID : Inst.QuestData->ObjectiveIDs)
      {
          if (!Inst.CompletedObjectiveIDs.Contains(ObjID))
          {
              // Look up the human-readable text from the quest data.
              const FText* ObjText = Inst.QuestData->ObjectiveDisplayText.Find(ObjID);
              if (!ObjText) { continue; }

              FString Str = ObjText->ToString();
              if (Str.Len() > ValdruunConstants::QuestTrackerMaxObjectiveChars)
              {
                  Str = Str.Left(ValdruunConstants::QuestTrackerMaxObjectiveChars) + TEXT("\u2026");
              }
              return FText::FromString(Str);
          }
      }

      return FText::GetEmpty();
  }

  bool UVQuestTrackerWidget::ShouldBeVisible() const
  {
      if (bCombatActive || bCutsceneActive || bMenuOpen) { return false; }
      if (!CachedQuestManager.IsValid()) { return false; }
      return !CachedQuestManager->GetTrackedQuestID().IsNone();
  }

  int32 UVQuestTrackerWidget::GetActiveQuestCount() const
  {
      if (!CachedQuestManager.IsValid()) { return 0; }
      return CachedQuestManager->GetAllActiveQuests().Num();
  }

  // ─── Private helpers ─────────────────────────────────────────────────────────

  void UVQuestTrackerWidget::RefreshVisibility()
  {
      const bool bNowVisible = ShouldBeVisible();
      if (bNowVisible != bWasVisible)
      {
          bWasVisible = bNowVisible;
          OnVisibilityChanged(bNowVisible);
      }
  }

  // ─── Delegate handlers ───────────────────────────────────────────────────────

  void UVQuestTrackerWidget::HandleTrackedQuestChanged(FName NewQuestID)
  {
      OnTrackerContentChanged();
      RefreshVisibility();
  }

  void UVQuestTrackerWidget::HandleObjectiveCompleted(FName QuestID, FName ObjectiveID)
  {
      // Only refresh content if the completed objective was in the tracked quest.
      if (CachedQuestManager.IsValid() && QuestID == CachedQuestManager->GetTrackedQuestID())
      {
          OnTrackerContentChanged();
      }
  }

  void UVQuestTrackerWidget::HandleQuestCompleted(FName QuestID)
  {
      // VQuestManager::FinalizeQuestCompletion already calls SetTrackedQuest(NAME_None)
      // if this was the tracked quest — HandleTrackedQuestChanged will fire separately.
      // Just refresh visibility as a safety net.
      RefreshVisibility();
  }

  void UVQuestTrackerWidget::HandleCombatStarted(FName FirstEnemy, bool bIsBoss)
  {
      bCombatActive = true;
      RefreshVisibility();
  }

  void UVQuestTrackerWidget::HandleCombatEnded(bool bVictory, int32 Gold, int32 XP)
  {
      bCombatActive = false;
      RefreshVisibility();
  }

  void UVQuestTrackerWidget::HandleCinematicStarted(FName CinematicID)
  {
      bCutsceneActive = true;
      RefreshVisibility();
  }

  void UVQuestTrackerWidget::HandleCinematicEnded(FName CinematicID, bool bWasSkipped)
  {
      bCutsceneActive = false;
      RefreshVisibility();
  }
  ```
- **GOTCHA**: `QuestData->ObjectiveDisplayText` — check VQuestData.h to confirm the field name. If VQuestData stores objectives differently, adjust GetCurrentObjectiveText() to match. Most likely it is `TMap<FName, FText>` or the first objective in a list. The plan assumes `ObjectiveDisplayText TMap<FName, FText>` on UVQuestData. If unavailable, read VQuestData.h and adjust.
- **GOTCHA**: `QuestData->QuestTitle` — confirm field name in VQuestData.h before writing. Adjust if different.
- **VALIDATE**: No raw include of VQuestData.h needed — it's included transitively via VQuestManager.h

### Task 7: VSubtitleWidget.h — Header
- **ACTION**: Create `Valdruun/Source/VGame/UI/VSubtitleWidget.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once

  #include "CoreMinimal.h"
  #include "Blueprint/UserWidget.h"
  #include "VSubtitleWidget.generated.h"

  class UVDialogueManager;
  class UVCinematicManager;

  /**
   * UVSubtitleWidget
   *
   * Persistent lower-third subtitle bar for Valdruun.
   *
   * Shows speaker-tagged caption text during:
   *   • Cinematics — driven by VCinematicManager::OnCinematicBeatCompleted;
   *     Blueprint calls ShowSubtitle() per beat with the caption from the panel.
   *   • Dialogue — auto-populated by binding to VDialogueManager::OnNodeDisplayed.
   *   • In-world voice lines — caller invokes ShowSubtitle() directly.
   *
   * Text size is read from game settings (VValdruunGameInstance) and respects the
   * ReducedVFX accessibility mode (disables fade animations when active).
   *
   * GDD reference: Phase 69 — Subtitle Sync
   */
  UCLASS(Abstract)
  class VGAME_API UVSubtitleWidget : public UUserWidget
  {
      GENERATED_BODY()

  public:

      virtual void NativeConstruct() override;
      virtual void NativeDestruct()  override;
      virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


      // ──────────────────────────────────────────────────────────────────
      // PUBLIC API — callable from Blueprint and C++
      // ──────────────────────────────────────────────────────────────────

      /**
       * Show a subtitle line with an optional speaker tag and duration.
       * If a subtitle is already showing, it is replaced immediately.
       *
       * @param SubtitleText  The text to display.
       * @param SpeakerTag    Optional speaker name (FText::GetEmpty() = no tag shown).
       * @param Duration      How long to show the subtitle before auto-dismissing.
       *                      Pass 0.0 to use SubtitleAutoDismissSeconds from constants.
       *                      Pass a negative value to show indefinitely (cleared by ClearSubtitle).
       */
      UFUNCTION(BlueprintCallable, Category = "Subtitles")
      void ShowSubtitle(const FText& SubtitleText, const FText& SpeakerTag, float Duration = 0.0f);

      /**
       * Immediately clear the current subtitle. No-op if nothing is showing.
       * Called when dialogue ends, cinematic ends, or voice line finishes.
       */
      UFUNCTION(BlueprintCallable, Category = "Subtitles")
      void ClearSubtitle();

      /**
       * Returns true if a subtitle is currently displayed (including fade-out).
       * Blueprint uses this to show/hide the subtitle panel background.
       */
      UFUNCTION(BlueprintPure, Category = "Subtitles")
      bool IsSubtitleActive() const;

      /**
       * Returns the current subtitle text (empty if none active).
       * Blueprint binds this to the text block.
       */
      UFUNCTION(BlueprintPure, Category = "Subtitles")
      FText GetCurrentSubtitleText() const;

      /**
       * Returns the current speaker tag (empty if none or anonymous).
       * Blueprint binds this to the speaker name label.
       */
      UFUNCTION(BlueprintPure, Category = "Subtitles")
      FText GetCurrentSpeakerTag() const;

      /**
       * Returns normalized opacity [0.0–1.0] for the subtitle panel.
       * Accounts for fade-in (SubtitleFadeInSeconds) and fade-out (SubtitleFadeOutSeconds).
       * Returns 1.0 during the hold period.
       * Returns 0.0 when bReducedVFX is true (skip fade, hard cut in/out).
       * Blueprint binds this to the widget's render opacity each tick.
       */
      UFUNCTION(BlueprintPure, Category = "Subtitles")
      float GetSubtitleOpacity() const;

      /**
       * Returns the text size multiplier from VValdruunGameInstance settings.
       * Blueprint multiplies its font size by this value for accessibility scaling.
       * Returns 1.0 if settings are unavailable.
       */
      UFUNCTION(BlueprintPure, Category = "Subtitles")
      float GetTextSizeMultiplier() const;


      // ──────────────────────────────────────────────────────────────────
      // BLUEPRINT EVENTS
      // ──────────────────────────────────────────────────────────────────

      /**
       * Fired when a new subtitle begins showing.
       * Blueprint animates the panel in, sets text, speaker tag.
       *
       * @param SubtitleText  The line to display.
       * @param SpeakerTag    The speaker name (empty = anonymous).
       * @param bReducedVFX   True = skip fade, hard-cut in.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Subtitles")
      void OnSubtitleShown(const FText& SubtitleText, const FText& SpeakerTag, bool bReducedVFX);

      /**
       * Fired when the subtitle is cleared or times out.
       * Blueprint animates the panel out.
       *
       * @param bReducedVFX  True = skip fade, hard-cut out.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Subtitles")
      void OnSubtitleCleared(bool bReducedVFX);


  private:

      // Cached state
      FText  CurrentSubtitleText;
      FText  CurrentSpeakerTag;
      float  RemainingDuration  = 0.0f;  // negative = indefinite; 0 = not active
      bool   bIsShowing         = false;
      bool   bReducedVFX        = false; // read from settings on NativeConstruct
      float  FadeElapsed        = 0.0f;  // for opacity curve — resets on ShowSubtitle
      bool   bFadingOut         = false;

      // Subsystem refs
      UPROPERTY()
      TWeakObjectPtr<UVDialogueManager> CachedDialogueManager;

      UPROPERTY()
      TWeakObjectPtr<UVCinematicManager> CachedCinematicManager;

      // Delegate handlers
      UFUNCTION() void HandleDialogueNodeDisplayed(FName NodeID);
      UFUNCTION() void HandleDialogueEnded(FName DialogueID);
      UFUNCTION() void HandleCinematicEnded(FName CinematicID, bool bWasSkipped);
  };
  ```
- **MIRROR**: VDialogueWidget.h private field/handler pattern
- **IMPORTS**: Blueprint/UserWidget.h; forward-declare VDialogueManager, VCinematicManager
- **VALIDATE**: All UFUNCTION() on handlers; no circular includes

### Task 8: VSubtitleWidget.cpp — Implementation
- **ACTION**: Create `Valdruun/Source/VGame/UI/VSubtitleWidget.cpp`
- **IMPLEMENT** key method bodies:
  - `NativeConstruct()` — get GI, cache VDialogueManager + VCinematicManager; bind handlers; read `bReducedVFX` from game instance settings (`GetTextSizeMultiplier()` also reads from settings)
  - `NativeDestruct()` — unbind all AddDynamic handlers
  - `NativeTick()` — only runs when `bIsShowing`; decrements `RemainingDuration` when > 0; updates `FadeElapsed`; calls `ClearSubtitle()` when duration expires; calls `GetSubtitleOpacity()` (Blueprint reads it, tick just tracks state)
  - `ShowSubtitle()` — sets fields, sets `bIsShowing=true`, resets `FadeElapsed=0`, `bFadingOut=false`, fires `OnSubtitleShown(Text, Tag, bReducedVFX)`
  - `ClearSubtitle()` — if not showing, no-op; sets `bFadingOut=true`, fires `OnSubtitleCleared(bReducedVFX)`; on hard-cut (`bReducedVFX`): immediately sets `bIsShowing=false`
  - `GetSubtitleOpacity()`:
    - If `bReducedVFX`: return `bIsShowing ? 1.0f : 0.0f`
    - Fade-in: `FadeElapsed / SubtitleFadeInSeconds` clamped [0,1]
    - Hold: 1.0f
    - Fade-out: `1.0f - ((FadeElapsed - holdStart) / SubtitleFadeOutSeconds)` clamped [0,1]
  - `HandleDialogueNodeDisplayed()` — look up node from VDialogueManager, call `ShowSubtitle(node.DialogueText, speakerName, -1.0f)` (indefinite — cleared by HandleDialogueEnded)
  - `HandleDialogueEnded()` — call `ClearSubtitle()`
  - `HandleCinematicEnded()` — call `ClearSubtitle()`
- **GOTCHA**: `NativeTick` must call `Super::NativeTick()`. Also, since VDialogueWidget ALSO shows the full dialogue box, the subtitle widget will be a parallel display for accessibility. Both can run simultaneously.
- **GOTCHA**: `GetTextSizeMultiplier()` — read from `UVValdruunGameInstance`. Check if `GetTextSizeMultiplier()` already exists on VValdruunGameInstance or FVSettingsSaveData. If not, return 1.0f with a warning until settings hookup is done.
- **VALIDATE**: No tick overhead when `bIsShowing == false` (guard at top of NativeTick)

### Task 9: VPlatformManager.h — Header
- **ACTION**: Create `Valdruun/Source/VGame/Core/VPlatformManager.h`
- **IMPLEMENT**:
  ```cpp
  #pragma once

  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "VTypes.h"          // EVPlatformType
  #include "VPlatformManager.generated.h"

  // UE5 Online Subsystem — forward-declare the interface types only.
  // Full headers included in .cpp to avoid bloating compile times.
  // IOnlineSubsystem is only safely obtained at runtime — never cache the pointer.

  /** Fired when a cloud save write completes (success or failure). */
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCloudSaveComplete,
      int32, SlotIndex,
      bool,  bSuccess);

  /** Fired when a cloud save read completes. Data is empty on failure. */
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCloudLoadComplete,
      int32,              SlotIndex,
      bool,               bSuccess,
      const TArray<uint8>&, Data);

  /**
   * UVPlatformManager
   *
   * UGameInstanceSubsystem wrapping UE5's IOnlineSubsystem for platform services:
   *   • Rich presence — displays current zone and quest to platform friends list
   *   • Cloud saves  — reads/writes save data via IOnlineUserCloud
   *   • Achievement routing — routes achievement unlocks to platform APIs
   *     (PS5 trophies, Xbox achievements, Steam achievements)
   *
   * All operations are async. Results arrive via delegate broadcasts.
   * VSaveManager calls SaveToCloud() / LoadFromCloud() when cloud sync is enabled.
   *
   * PLATFORM DETECTION
   * ───────────────────
   * GetPlatformType() returns the detected EVPlatformType at runtime.
   * Detection uses IOnlineSubsystem::GetSubsystemName():
   *   "PS5" or "PS4"  → PlayStation
   *   "LIVE"           → Xbox
   *   "Steam" or "NULL"→ PC
   *   other            → Unknown
   *
   * GDD reference: Phase 69 — Platform Hooks
   */
  UCLASS()
  class VGAME_API UVPlatformManager : public UGameInstanceSubsystem
  {
      GENERATED_BODY()

  public:

      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;


      // ──────────────────────────────────────────────────────────────────
      // PLATFORM DETECTION
      // ──────────────────────────────────────────────────────────────────

      /**
       * Returns the current platform type detected from IOnlineSubsystem.
       * Call this once on startup — the result is cached in CachedPlatformType.
       */
      UFUNCTION(BlueprintPure, Category = "Platform")
      EVPlatformType GetPlatformType() const;

      /**
       * Returns true if any online subsystem (not NULL subsystem) is available.
       * VSaveManager checks this before attempting cloud save operations.
       */
      UFUNCTION(BlueprintPure, Category = "Platform")
      bool IsPlatformServiceAvailable() const;


      // ──────────────────────────────────────────────────────────────────
      // RICH PRESENCE
      // ──────────────────────────────────────────────────────────────────

      /**
       * Update the player's platform rich presence string.
       * Formats as: "[ZoneName] — [QuestTitle]" or "[ZoneName]" if no active quest.
       * No-op on PC (NULL subsystem) or if presence is not available.
       *
       * @param ZoneDisplayName  Localised name of the current zone.
       * @param QuestTitle       Optional current quest title (empty = omit from string).
       */
      UFUNCTION(BlueprintCallable, Category = "Platform|Presence")
      void UpdateRichPresence(const FText& ZoneDisplayName, const FText& QuestTitle);


      // ──────────────────────────────────────────────────────────────────
      // CLOUD SAVES
      // ──────────────────────────────────────────────────────────────────

      /**
       * Write raw save bytes to platform cloud storage.
       * The cloud file is named "ValdruunSave_N" (PlatformCloudSavePrefix + SlotIndex).
       * Async — result fires OnCloudSaveComplete.
       * No-op if IsPlatformServiceAvailable() is false; fires OnCloudSaveComplete(false).
       *
       * @param SlotIndex  Save slot (0–2 for manual slots; 3 for auto-save).
       * @param Data       The raw bytes from VSaveManager::SerializeToBytes().
       */
      UFUNCTION(BlueprintCallable, Category = "Platform|CloudSave")
      void SaveToCloud(int32 SlotIndex, const TArray<uint8>& Data);

      /**
       * Read raw save bytes from platform cloud storage.
       * Async — result fires OnCloudLoadComplete with Data filled.
       * No-op if unavailable; fires OnCloudLoadComplete(SlotIndex, false, {}).
       *
       * @param SlotIndex  Save slot to read.
       */
      UFUNCTION(BlueprintCallable, Category = "Platform|CloudSave")
      void LoadFromCloud(int32 SlotIndex);


      // ──────────────────────────────────────────────────────────────────
      // ACHIEVEMENTS
      // ──────────────────────────────────────────────────────────────────

      /**
       * Notify the platform achievement system that an achievement was unlocked.
       * Routes to PS5 trophies, Xbox achievements, or Steam achievements
       * depending on GetPlatformType(). No-op on Unknown/unavailable platforms.
       *
       * VAchievementManager (Phase 21) calls this when an achievement unlocks.
       * The AchievementID should match the platform's achievement/trophy API key.
       *
       * @param AchievementID  The platform-facing achievement identifier.
       */
      UFUNCTION(BlueprintCallable, Category = "Platform|Achievements")
      void UnlockPlatformAchievement(FName AchievementID);


      // ──────────────────────────────────────────────────────────────────
      // DELEGATES
      // ──────────────────────────────────────────────────────────────────

      /** Fires when a cloud save write completes. */
      UPROPERTY(BlueprintAssignable, Category = "Platform|CloudSave")
      FOnCloudSaveComplete OnCloudSaveComplete;

      /** Fires when a cloud save read completes. */
      UPROPERTY(BlueprintAssignable, Category = "Platform|CloudSave")
      FOnCloudLoadComplete OnCloudLoadComplete;


  private:

      /** Cached platform type — set once in Initialize(). */
      EVPlatformType CachedPlatformType = EVPlatformType::Unknown;

      /** Whether the detected subsystem is a real platform (not NULL subsystem). */
      bool bPlatformServiceAvailable = false;

      /** Detects the platform from IOnlineSubsystem::GetSubsystemName(). */
      void DetectPlatformType();

      /** Formats a presence string from zone + quest. Max 128 chars (PS5 limit). */
      FString FormatPresenceString(const FText& ZoneDisplayName, const FText& QuestTitle) const;

      /** Called by the async UserCloud write callback. */
      void OnWriteFileComplete(bool bWasSuccessful, const FUniqueNetId& UserId,
                               const FString& FileName);

      /** Called by the async UserCloud read callback. */
      void OnReadFileComplete(bool bWasSuccessful, const FUniqueNetId& UserId,
                              const FString& FileName);

      /** Converts SlotIndex to the cloud filename used by SaveToCloud/LoadFromCloud. */
      FString SlotIndexToCloudFilename(int32 SlotIndex) const;

      /** Pending slot index for in-flight async operations. */
      int32 PendingCloudSlotIndex = -1;
  };
  ```
- **MIRROR**: VCinematicManager.h subsystem lifecycle pattern
- **GOTCHA**: IOnlineSubsystem headers should only be included in the .cpp, not the header — use forward declarations only in the header to keep compile times fast
- **VALIDATE**: EVPlatformType visible (included via VTypes.h)

### Task 10: VPlatformManager.cpp — Implementation
- **ACTION**: Create `Valdruun/Source/VGame/Core/VPlatformManager.cpp`
- **IMPLEMENT key bodies**:
  - `Initialize()`: call `DetectPlatformType()`; log detected platform
  - `Deinitialize()`: clear cached state
  - `DetectPlatformType()`: `IOnlineSubsystem* OSS = IOnlineSubsystem::Get()`. If null → PC, `bPlatformServiceAvailable=false`. Read `OSS->GetSubsystemName()`: "PS5"/"PS4" → PlayStation; "LIVE" → Xbox; "Steam" → PC with service; "NULL" → PC no service. Set `CachedPlatformType` and `bPlatformServiceAvailable`.
  - `UpdateRichPresence()`: if `!bPlatformServiceAvailable` return; get `IOnlinePresence*` via `OSS->GetPresenceInterface()`; build `FOnlineUserPresenceStatus` with `Properties["Status"] = FormatPresenceString(...)`; call `PresenceInterface->SetPresence(PlayerId, StatusUpdate, Delegate)`.
  - `SaveToCloud()`: if `!bPlatformServiceAvailable` — broadcast `OnCloudSaveComplete(SlotIndex, false)`, return; get `IOnlineUserCloud*` via `OSS->GetUserCloudInterface()`; store `PendingCloudSlotIndex = SlotIndex`; call `UserCloud->WriteUserFile(PlayerId, SlotIndexToCloudFilename(SlotIndex), Data)` with completion bound to `OnWriteFileComplete`.
  - `LoadFromCloud()`: similar pattern with `ReadUserFile` → `OnReadFileComplete`.
  - `UnlockPlatformAchievement()`: get `IOnlineAchievements*`; call `WriteAchievements(PlayerId, Achievements)` with the achievement ID and progress = 100.0.
  - **IMPORTANT**: All Online Subsystem calls require `#include "OnlineSubsystemUtils.h"` and `#include "Interfaces/OnlinePresenceInterface.h"` etc. — include these in the .cpp only.
  - **IMPORTANT**: Getting the player's `FUniqueNetId` requires `GetFirstGamePlayer(GetWorld())` → `GetPreferredUniqueNetId()`. Null-check always — on PC development builds this may return an invalid ID.
- **GOTCHA**: `IOnlineSubsystem::Get()` may return null in PIE (Play In Editor) if the Online Subsystem plugin is not enabled. Always null-check before calling any interface. All operations degrade gracefully to no-op.
- **GOTCHA**: UE5's `OnlineSubsystem` module must be added to `VGame.Build.cs` in `PublicDependencyModuleNames`. Read VGame.Build.cs before writing — add `"OnlineSubsystem"` and `"OnlineSubsystemUtils"` if not present.
- **VALIDATE**: `VGame.Build.cs` includes `"OnlineSubsystem"` after this task

---

## Testing Strategy

### Static Analysis (UBT build — performed by Brenden in UE5 editor)

| Check | Expected |
|---|---|
| VTypes.h EVPlatformType | Compiles, no duplicate brace errors |
| VGameConstants.h new block | Compiles, no duplicate constant names |
| VQuestManager additions | FOnTrackedQuestChanged declared before use; TrackedQuestID private field |
| VQuestTrackerWidget | All UFUNCTION() present on delegate handlers; CachedQuestManager weak ptr |
| VSubtitleWidget | NativeTick guard present; all handlers UFUNCTION() |
| VPlatformManager | No OSS headers in .h; null-checks on all interface pointers in .cpp |

### Edge Cases Checklist
- [ ] No active quests: ShouldBeVisible() returns false, tracker hidden
- [ ] All quests complete mid-session: HandleQuestCompleted clears tracker
- [ ] CycleTrackedQuest with 1 quest: cycles to same quest (no-op on display)
- [ ] ShowSubtitle called while subtitle already showing: replaces immediately
- [ ] ClearSubtitle when nothing showing: no-op (guarded by bIsShowing)
- [ ] bReducedVFX = true: GetSubtitleOpacity() returns 1.0 / 0.0 (hard cut, no lerp)
- [ ] IOnlineSubsystem::Get() returns null (PIE, no plugin): all VPlatformManager ops no-op gracefully
- [ ] SaveToCloud with invalid slot index: SlotIndexToCloudFilename logs warning, returns "ValdruunSave_Invalid"
- [ ] VSubtitleWidget shows during dialogue AND VDialogueWidget is open: both visible simultaneously (intentional — accessibility)

---

## Validation Commands

### Static Analysis
```
// UBT compile — Brenden compiles in UE5 editor
// Expected: zero new compiler errors or warnings
```

### IDE Diagnostics
```
// Expected: only pre-existing "file not found" false positives from missing include paths in LSP
// New code should show no red diagnostics related to missing types
```

### Manual Validation
- [ ] Set a quest active in VQuestManager → tracker widget shows it
- [ ] SetInputContextCombat() via VPlayerController → tracker hides
- [ ] SetInputContextExploration() → tracker reappears
- [ ] PlayCinematic() → tracker + subtitle widget responds to OnCinematicStarted
- [ ] CycleTrackedQuest with 3 active quests → cycles through all three
- [ ] SubtitleWidget ShowSubtitle() → text appears, auto-dismisses after Duration
- [ ] IsPlatformServiceAvailable() returns false in editor (NULL subsystem)
- [ ] VPlatformManager::UnlockPlatformAchievement() does not crash on NULL subsystem

---

## Acceptance Criteria
- [ ] All 10 tasks completed
- [ ] EVPlatformType in VTypes.h
- [ ] Phase 69 constants in VGameConstants.h
- [ ] SetTrackedQuest/GetTrackedQuestID/GetTrackedQuestInstance on VQuestManager
- [ ] FinalizeQuestCompletion clears tracked quest when completing the tracked one
- [ ] VQuestTrackerWidget hides on combat/cutscene/menu; shows on exploration
- [ ] VSubtitleWidget ShowSubtitle/ClearSubtitle + cinematic and dialogue binding
- [ ] VPlatformManager initializes, detects platform type, no crashes on NULL subsystem
- [ ] OnlineSubsystem module added to VGame.Build.cs
- [ ] No type errors (static analysis)

## Completion Checklist
- [ ] All new UFUNCTION() handlers present (mandatory for AddDynamic)
- [ ] All delegates unbound in NativeDestruct (prevent dangling pointer crashes)
- [ ] Error handling: all subsystem/interface pointers null-checked before use
- [ ] UE_LOG present for all error states (never silent fail)
- [ ] No magic numbers — all thresholds in VGameConstants.h
- [ ] EVPlatformType in VTypes.h Phase 69 block (not inline in VPlatformManager.h)
- [ ] VGame.Build.cs updated with OnlineSubsystem dependencies

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VQuestData field names differ from plan | Medium | Low | Task 6 GOTCHA — read VQuestData.h before writing GetCurrentObjectiveText() |
| IOnlineSubsystem not available in PIE | High | Low | All VPlatformManager ops null-check and degrade gracefully |
| VValdruunGameInstance GetTextSizeMultiplier missing | Medium | Low | Return 1.0f with a warning; wire properly when settings hookup is done |
| FinalizeQuestCompletion modification | Low | Medium | Read VQuestManager.cpp to locate the exact spot before editing |
| Phase 69 VGame.Build.cs missing OSS modules | Medium | High | Verify Build.cs before writing VPlatformManager.cpp |

## Notes
- VSubtitleWidget binds to VDialogueManager::OnNodeDisplayed to show subtitles alongside the
  dialogue box. Both VDialogueWidget and VSubtitleWidget can be visible simultaneously — this is
  intentional for accessibility (subtitle bar uses large, scalable text; dialogue box is styled).
- The Quest Tracker auto-selects the first active quest on NativeConstruct if no quest is tracked.
  Blueprint should give the player a way to dismiss the tracker entirely via CycleTrackedQuest
  cycling past the last quest (implement as a future polish pass).
- Rich presence string max length: 128 chars (PS5 Activity Card constraint). FormatPresenceString
  truncates at 125 chars + "…" if needed.
- VPlatformManager is a new subsystem — it must be registered in VValdruunGameInstance or via
  the standard UGameInstanceSubsystem auto-discovery (no extra registration needed for subsystems).
