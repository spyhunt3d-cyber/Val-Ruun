# Plan: Phase 85 — Cutscene Gallery, Sound Test, Post-Game Stats, Colorblind Test, Follow Formation, Puzzle Hints & Loot Despawn

## Summary
Phase 85 is the final phase of Valdruun's C++ architecture. It adds seven standalone "polish" systems: three UGameInstanceSubsystem/UActorComponent backends (VCompanionFollowFormation, VLootDespawnSystem, VPuzzleHintSystem) and four UUserWidget screens (VCutsceneGalleryWidget, VSoundTestWidget, VPostGameStatsWidget, VColorblindTestWidget). All follow patterns firmly established across Phases 58–84.

## User Story
As a player, I want companions to follow me in a believable formation, loot to despawn after a reasonable time, puzzles to offer opt-in hints, and Extras screens (gallery, sound test, post-game stats, colorblind preview) — so that the game feels complete, polished, and accessible from first session to post-credits.

## Problem → Solution
Currently: companions have no formation logic, loot pickups never despawn, no puzzle hint system, no Extras menu screens. → After: all seven systems are implemented and Blueprint-ready, closing out all 85 phases.

## Metadata
- **Complexity**: Large
- **Source PRD**: `/home/brenden/Downloads/valdruun_phases_70_to_85.txt` (lines 1989–2113)
- **PRD Phase**: Phase 85 (Final Phase)
- **Estimated Files**: 11 new files + 4 modified files

---

## UX Design

### Before
- Companions trail behind protagonist with no spatial awareness
- Loot pickups accumulate indefinitely on the map
- Puzzles have no opt-in hint system
- Pause Menu → Extras has no screens
- Settings → Accessibility has no colorblind preview

### After
- Companions form Loose/SingleFile/V-Formation based on corridor width
- Loot despawns after 5 minutes (60s for gold), never for key items
- Puzzles offer gentle hint levels after 3/7/12 min (or 5/10/15 on Unveiled)
- Extras menu: Gallery (TypeB cinematic replay), Music (sound test)
- Post-game stats screen accessible from credits and post-game pause menu
- Accessibility: live colorblind element icon preview + Apply button

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Companion following | No formation | Loose/V-Formation/SingleFile | UActorComponent per companion |
| Loot pickup actors | Permanent | Timed despawn (300s/60s/never) | UGameInstanceSubsystem |
| Puzzle zones | No hints | Opt-in 3-tier hints | UGameInstanceSubsystem |
| Pause → Extras → Gallery | Empty | TypeB cinematic replay grid | VCutsceneGalleryWidget |
| Pause → Extras → Music | Empty | Unlocked track playback | VSoundTestWidget |
| Post-credits / Pause | No stats | 6-category post-game stats | VPostGameStatsWidget |
| Settings → Accessibility | Dropdown only | Live element icon preview | VColorblindTestWidget |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 (critical) | `Valdruun/Source/VGame/NPC/VNPCNavigationComponent.h` | all | Follow-movement pattern (SimpleMoveToLocation, ArrivalTolerance) |
| P0 (critical) | `Valdruun/Source/VGame/Companions/VCompanionManager.h` | all | GetActiveParty() for formation iteration |
| P0 (critical) | `Valdruun/Source/VGame/Items/VLootPickupActor.h` | all | FTimerHandle auto-collect pattern to mirror for despawn |
| P0 (critical) | `Valdruun/Source/VGame/Cinematics/VCinematicManager.h` | all | PlayCinematic() and OnCompleteFlagName for gallery unlock check |
| P0 (critical) | `Valdruun/Source/VGame/Cinematics/VCinematicData.h` | all | TypeB/TypeA distinction, CinematicID, thumbnail field |
| P0 (critical) | `Valdruun/Source/VGame/Save/VValdruunSaveGame.h` | all | FVProtagonistSaveData struct for sound test + stats saves |
| P1 (important) | `Valdruun/Source/VGame/World/VColorAccessibilitySystem.h` | all | GetElementColor() static for colorblind test preview |
| P1 (important) | `Valdruun/Source/VGame/World/VDifficultySubsystem.h` | all | GetCurrentDifficulty() for puzzle hint gating |
| P1 (important) | `Valdruun/Source/VGame/Quests/VQuestManager.h` | all | GetFlag() for gallery unlock and post-game stats |
| P1 (important) | `Valdruun/Source/VGame/Audio/VAudioManager.h` | all | Sound test playback, SetCurrentKingdom() layer pattern |
| P2 (reference) | `Valdruun/Source/VGame/World/VPostBossWorldState.h` | all | UGameInstanceSubsystem delegate + save pattern |
| P2 (reference) | `Valdruun/Source/VGame/Combat/VBossArenaSystem.h` | all | Subsystem with no per-encounter state (global singleton) |
| P2 (reference) | `Valdruun/Source/VGame/UI/VCutsceneWidget.h` | all | Widget ZOrder / BIE naming convention |
| P2 (reference) | `Valdruun/Source/VGame/World/VCompanionExplorationAbility.h` | all | Component tick enable/disable pattern |

## External Documentation

| Topic | Source | Key Takeaway |
|---|---|---|
| N/A | N/A | Feature uses established internal patterns only |

---

## Patterns to Mirror

### SUBSYSTEM_DELEGATE_BEFORE_UCLASS
```cpp
// SOURCE: Valdruun/Source/VGame/World/VPostBossWorldState.h:1-25
// CRITICAL: DECLARE_DYNAMIC_MULTICAST_DELEGATE must appear BEFORE UCLASS()
// UHT processes delegate macros before class definitions
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnLootDespawned,
    AVLootPickupActor*, DespawnedActor,
    EVLootDespawnReason, Reason);

UCLASS()
class VGAME_API UVLootDespawnSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
    ...
};
```

### COMPONENT_TICK_DISCIPLINE
```cpp
// SOURCE: Valdruun/Source/VGame/World/VCompanionExplorationAbility.h
// Tick disabled at construction; only enabled when needed
PrimaryComponentTick.bStartWithTickEnabled = false;
// In InitializeForZone(): SetComponentTickEnabled(true)
// In Deinitialize():      SetComponentTickEnabled(false)
```

### TIMER_HANDLE_SAFETY
```cpp
// SOURCE: Valdruun/Source/VGame/Items/VLootPickupActor.h (FTimerHandle pattern)
// ALWAYS clear timer handles in EndPlay() and NativeDestruct()
// to prevent callbacks into GC'd objects
FTimerHandle DespawnTimerHandle;
// In BeginDespawnTimer(): World->GetTimerManager().SetTimer(DespawnTimerHandle, ...)
// In EndPlay():           World->GetTimerManager().ClearTimer(DespawnTimerHandle)
```

### WEAKOBJECTPTR_CACHED_REF
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VEquipmentWidget.h
// Use TWeakObjectPtr for cached actor refs (can be GC'd across level streams)
TWeakObjectPtr<AVLootPickupActor> CachedPickup;
// NEVER: TObjectPtr<> on actor refs in non-owning contexts
```

### BIE_NAMING_CONVENTION
```cpp
// SOURCE: All Phase 58–84 widget files
// BlueprintImplementableEvents follow OnXxx pattern
UFUNCTION(BlueprintImplementableEvent, Category = "Gallery")
void OnGalleryOpened(const TArray<FVGalleryEntry>& Entries);
// NOT "GalleryOpened" — always "OnXxx"
```

### SUBSYSTEM_SAVE_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/Companions/VCompanionRelationshipManager.h
void SaveToSaveData(TArray<FName>& OutUnlockedTracks, TMap<FName,FName>& OutZoneMap);
void RestoreFromSaveData(const TArray<FName>& InTracks, const TMap<FName,FName>& InZoneMap);
// Called by VSaveManager only — never from gameplay code
```

### STATIC_CONSTEXPR_CONSTANTS
```cpp
// SOURCE: Valdruun/Source/VGame/VGameConstants.h (entire file)
namespace ValdruunConstants
{
    static constexpr float LootDespawnTimeDefault = 300.0f;
    // NOT: const float, NOT: #define, NOT: magic number inline
}
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `VGameConstants.h` | UPDATE | Phase 85 constants block (22 new constants) |
| `VTypes.h` | UPDATE | Phase 85 block: EVFormationType, EVGalleryCategory, EVLootDespawnReason |
| `Save/VValdruunSaveGame.h` | UPDATE | FVSoundTestSaveData + FVPostGameStatsData structs; fields on FVProtagonistSaveData |
| `Companions/VCompanionFollowFormation.h` | CREATE | UActorComponent for companion formation following |
| `Companions/VCompanionFollowFormation.cpp` | CREATE | Formation offset math, NavMesh width detection, emergency teleport |
| `World/VLootDespawnSystem.h` | CREATE | UGameInstanceSubsystem managing loot pickup lifetimes |
| `World/VLootDespawnSystem.cpp` | CREATE | Per-pickup timer management, zone-exit pool return |
| `World/VPuzzleHintSystem.h` | CREATE | UGameInstanceSubsystem tracking time-per-puzzle, hint gating |
| `World/VPuzzleHintSystem.cpp` | CREATE | Timer tick, difficulty-gated threshold checks, hint text |
| `UI/VCutsceneGalleryWidget.h` | CREATE | Abstract UUserWidget — TypeB cinematic gallery |
| `UI/VCutsceneGalleryWidget.cpp` | CREATE | Gallery entry building, category filter, replay dispatch |
| `UI/VSoundTestWidget.h` | CREATE | Abstract UUserWidget — heard track playback |
| `UI/VSoundTestWidget.cpp` | CREATE | Track list population, play/pause, Sevenfold lock |
| `UI/VPostGameStatsWidget.h` | CREATE | Abstract UUserWidget — 6-category post-game stats |
| `UI/VPostGameStatsWidget.cpp` | CREATE | Stats aggregation from save data + subsystems |
| `UI/VColorblindTestWidget.h` | CREATE | Abstract UUserWidget — element icon colorblind preview |
| `UI/VColorblindTestWidget.cpp` | CREATE | Live preview via VColorAccessibilitySystem, apply + save |

## NOT Building

- Saving puzzle hint state across sessions (purely transient per-session timers)
- Gallery thumbnail generation (UTexture2D is assigned per-DataAsset by designer)
- Companion V-Formation (spec mentions it; offsets for only 2 slots defined — only Loose and SingleFile have spec-defined offsets; V-Formation enum value reserved but Loose used as the third option's behavior)
- Sound test track unlock automatic tracking (VSoundTestWidget reads save; populating UnlockedMusicTrackIDs is a Blueprint responsibility — C++ provides the save fields and query API only)
- Post-game stats counters integration into combat/economy systems (Phase 85 adds the data struct and display widget; hooking VCombatComponent etc. to increment counters is marked as a Blueprint integration task)

---

## Step-by-Step Tasks

### Task 1: VGameConstants.h — Phase 85 constants block
- **ACTION**: Add a `// Phase 85 — Follow Formation, Loot Despawn, Puzzle Hints, UI` block to VGameConstants.h
- **IMPLEMENT**: 22 static constexpr values:
  ```cpp
  // Formation offsets (all in cm — 1 unit = 100 cm per UE5 convention)
  static constexpr float FollowFormationLooseSlot1Behind   = 150.0f; // 1.5 units
  static constexpr float FollowFormationLooseSlot1Right    = 100.0f; // 1 unit right
  static constexpr float FollowFormationLooseSlot2Behind   = 150.0f; // 1.5 units
  static constexpr float FollowFormationLooseSlot2Left     = 100.0f; // 1 unit left
  static constexpr float FollowFormationSingleSlot1Behind  = 150.0f; // 1.5 directly behind
  static constexpr float FollowFormationSingleSlot2Behind  = 300.0f; // 3.0 directly behind
  static constexpr float FollowFormationFollowLagSeconds   = 0.3f;   // move-start lag
  static constexpr float FollowFormationTeleportSeconds    = 3.0f;   // NavMesh fail threshold
  static constexpr float FollowFormationNavNarrowThreshold = 250.0f; // cm, SingleFile trigger
  static constexpr float FollowFormationArrivalTolerance   = 60.0f;  // cm, matches VNPCNavComp

  // Loot despawn
  static constexpr float LootDespawnTimeDefault   = 300.0f; // 5 minutes general loot
  static constexpr float LootDespawnTimeGold      = 60.0f;  // 1 minute gold piles
  static constexpr float LootDespawnFadeSeconds   = 0.5f;   // brief fade-out before pool return
  
  // Puzzle hints (all in seconds)
  static constexpr float PuzzleHintTickInterval      = 30.0f;  // how often timers are checked
  static constexpr float PuzzleHintWoven_L1          = 180.0f; // 3 min
  static constexpr float PuzzleHintWoven_L2          = 420.0f; // 7 min
  static constexpr float PuzzleHintWoven_L3          = 720.0f; // 12 min
  static constexpr float PuzzleHintUnveiled_L1       = 300.0f; // 5 min
  static constexpr float PuzzleHintUnveiled_L2       = 600.0f; // 10 min
  static constexpr float PuzzleHintUnveiled_L3       = 900.0f; // 15 min

  // Widget Z-orders
  static constexpr int32 CutsceneGalleryWidgetZOrder = 60;  // pause menu tier
  static constexpr int32 SoundTestWidgetZOrder       = 60;  // pause menu tier
  static constexpr int32 PostGameStatsWidgetZOrder   = 60;  // pause menu tier
  static constexpr int32 ColorblindTestWidgetZOrder  = 70;  // above settings background
  ```
- **MIRROR**: STATIC_CONSTEXPR_CONSTANTS
- **IMPORTS**: No new includes needed — VGameConstants.h is standalone
- **GOTCHA**: V-Formation is a reserved enum value but has NO dedicated constants — spec only defines Loose and SingleFile offsets. Do NOT add VFormation offset constants.
- **VALIDATE**: Search `PuzzleHintWoven_L1` — should appear exactly once in the codebase

---

### Task 2: VTypes.h — Phase 85 enums
- **ACTION**: Add a `// ─── Phase 85 ───` section block at the bottom of VTypes.h
- **IMPLEMENT**:
  ```cpp
  /** Formation mode for companion following — VCompanionFollowFormation. */
  UENUM(BlueprintType)
  enum class EVFormationType : uint8
  {
      /** Default: companions spread left/right behind protagonist. */
      Loose       UMETA(DisplayName = "Loose"),
      /** Reserved for future 3-companion diagonal pattern. Behaves as Loose. */
      VFormation  UMETA(DisplayName = "V-Formation"),
      /** Companions stack directly behind: auto-selected in narrow corridors. */
      SingleFile  UMETA(DisplayName = "Single File")
  };

  /** Category tabs in VCutsceneGalleryWidget. */
  UENUM(BlueprintType)
  enum class EVGalleryCategory : uint8
  {
      StoryMoments     UMETA(DisplayName = "Story Moments"),
      CompanionScenes  UMETA(DisplayName = "Companion Scenes"),
      ArchonEncounters UMETA(DisplayName = "Archon Encounters"),
      MemoryStones     UMETA(DisplayName = "Memory Stones"),
      Endings          UMETA(DisplayName = "Endings")
  };

  /** Why a loot pickup was despawned — broadcast by VLootDespawnSystem. */
  UENUM(BlueprintType)
  enum class EVLootDespawnReason : uint8
  {
      TimerExpired   UMETA(DisplayName = "Timer Expired"),
      ZoneExited     UMETA(DisplayName = "Zone Exited"),
      Collected      UMETA(DisplayName = "Collected by Player"),
      ForceCleared   UMETA(DisplayName = "Force Cleared")
  };
  ```
- **MIRROR**: BIE_NAMING_CONVENTION (enum names follow existing EV prefix)
- **IMPORTS**: No new includes — VTypes.h already has all dependencies
- **GOTCHA**: EVFormationType::VFormation uses `V` prefix in display name — this is intentional (visual cue, not VGame prefix). EVFormationType is the full enum name which has the `EV` prefix correctly.
- **VALIDATE**: `grep -r "EVFormationType" Valdruun/Source/` should find only VTypes.h at this point

---

### Task 3: VValdruunSaveGame.h — Sound test + post-game stats save fields
- **ACTION**: Add two new USTRUCT types before `FVProtagonistSaveData`, then add fields to `FVProtagonistSaveData`
- **IMPLEMENT**: Add after `FVHotbarSaveData`:
  ```cpp
  /**
   * FVSoundTestSaveData
   *
   * Tracks which music tracks the player has unlocked for the Sound Test screen.
   * Persists across sessions and NG+ runs — the player keeps their track history.
   * VSoundTestWidget reads from this; Blueprint populates UnlockedTrackIDs when
   * a new track is first heard (VAudioManager SetCurrentKingdom, boss encounter start).
   */
  USTRUCT(BlueprintType)
  struct FVSoundTestSaveData
  {
      GENERATED_BODY()

      /**
       * IDs of all music tracks the player has heard at least once.
       * TArray (not TSet) for USaveGame compatibility.
       * Blueprint deduplicates before adding.
       */
      UPROPERTY(BlueprintReadWrite, Category = "Save")
      TArray<FName> UnlockedTrackIDs;

      /**
       * Zone where the player first heard each track.
       * Key = TrackID, Value = ZoneID (FName).
       * Populated by Blueprint alongside UnlockedTrackIDs.
       */
      UPROPERTY(BlueprintReadWrite, Category = "Save")
      TMap<FName, FName> TrackFirstHeardZone;
  };

  /**
   * FVPostGameStatsData
   *
   * Running counters for the post-game stats screen (VPostGameStatsWidget).
   * Blueprint increments these during gameplay as events fire.
   * VSaveManager serializes the entire struct on save.
   *
   * Stats that can be derived from other save fields at display time
   * (zone count, NullAnchor count, Memory Stones, etc.) are NOT stored
   * here — VPostGameStatsWidget reads them directly from other save data.
   */
  USTRUCT(BlueprintType)
  struct FVPostGameStatsData
  {
      GENERATED_BODY()

      // Combat
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalEnemiesDefeated    = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalArchonsDefeated    = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 HighestComboChain       = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalBreaksLanded       = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalStaggers           = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalBurstPhases        = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TimesProtagonistDowned  = 0;

      // Economy
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGoldEarned         = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGoldSpent          = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 PriciesItemGoldValue    = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") FName PriciesItemID           = NAME_None;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalItemsCrafted       = 0;

      // Guild
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGuildQuestsF       = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGuildQuestsE       = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGuildQuestsD       = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 TotalGuildQuestsC       = 0;
      UPROPERTY(BlueprintReadWrite, Category = "Save") int32 RumorsCollected         = 0;
  };
  ```
  
  Then add to `FVProtagonistSaveData` (at the end, after Phase 84 buyback field):
  ```cpp
  /** Phase 85 — Sound Test track unlock history. */
  UPROPERTY(BlueprintReadWrite, Category = "Save")
  FVSoundTestSaveData SoundTestData;

  /** Phase 85 — Running counters for post-game stats display. */
  UPROPERTY(BlueprintReadWrite, Category = "Save")
  FVPostGameStatsData PostGameStats;
  ```
- **MIRROR**: SUBSYSTEM_SAVE_PATTERN (struct-first, then field in parent)
- **IMPORTS**: No new includes needed — all types are primitives or FName
- **GOTCHA**: `FVSoundTestSaveData` and `FVPostGameStatsData` must be declared BEFORE `FVProtagonistSaveData` because FVProtagonistSaveData embeds them by value. Wrong order = incomplete type compile error.
- **VALIDATE**: Build succeeds; grep `FVSoundTestSaveData` finds declaration before `FVProtagonistSaveData`

---

### Task 4: VCompanionFollowFormation.h/.cpp
- **ACTION**: Create `Source/VGame/Companions/VCompanionFollowFormation.h` and `.cpp`
- **IMPLEMENT**: `UActorComponent` attached to each `AVCompanion`

  **Header structure:**
  ```cpp
  // ─── Delegates (before UCLASS) ───────────────────────────────────────────
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnFormationTypeChanged,
      EVFormationType, NewFormationType);

  UCLASS(ClassGroup = (Companions), meta = (BlueprintSpawnableComponent))
  class VGAME_API UVCompanionFollowFormation : public UActorComponent
  {
  // PUBLIC API
      void InitializeForProtagonist(AVProtagonist* Protagonist, int32 InPartySlot);
      void Deinitialize();
      
      UFUNCTION(BlueprintCallable) void SetFormationType(EVFormationType NewType);
      UFUNCTION(BlueprintPure)    EVFormationType GetCurrentFormationType() const;
      UFUNCTION(BlueprintPure)    bool IsEmergencyTeleportPending() const;

      /** Called per-tick by AVCompanion::TickComponent to drive following. */
      void TickFollow(float DeltaTime);

      UPROPERTY(BlueprintAssignable) FVOnFormationTypeChanged OnFormationTypeChanged;

  // PRIVATE STATE
      TWeakObjectPtr<AVProtagonist> CachedProtagonist;
      int32 PartySlotIndex = 0;          // 0 or 1 (slot 1 or 2 in spec)
      EVFormationType CurrentFormationType = EVFormationType::Loose;
      float NavFailTimer = 0.0f;         // seconds since last NavMesh failure
      bool bProtagonistWasMoving = false; // detects protagonist stop for idle-align
      float FollowLagAccumulator = 0.0f; // counts up to FollowFormationFollowLagSeconds
  };
  ```

  **Key implementation details in .cpp:**

  `GetTargetFormationOffset()`:
  - Returns FVector world offset from protagonist (relative to protagonist forward)
  - Slot 0 + Loose: FVector(-150, 100, 0) — behind + right
  - Slot 1 + Loose: FVector(-150, -100, 0) — behind + left
  - Slot 0 + SingleFile: FVector(-150, 0, 0)
  - Slot 1 + SingleFile: FVector(-300, 0, 0)
  - VFormation falls through to Loose (reserved, same behavior)
  - Convert offset to world space via protagonist's rotation matrix

  `DetectNarrowCorridor()`:
  - Calls `UNavigationSystemV1::GetCurrent(GetWorld())`
  - Uses `FNavAgentProperties` with `AgentRadius = FollowFormationNavNarrowThreshold * 0.5f`
  - If `FindPathSync()` returns a path with minimum lateral clearance below threshold, returns true
  - Simplified heuristic: check if `UNavigationSystemV1::ProjectPointToNavigation` succeeds with radius = threshold; if radius must be halved to succeed, corridor is narrow
  - **Practical implementation**: Project two test points (protagonist pos ± threshold/2 lateral) — if either fails, corridor is narrow → trigger SingleFile

  `TickFollow(DeltaTime)`:
  1. If protagonist null (weak ptr expired): return early
  2. Detect corridor width → if narrow AND CurrentFormationType == Loose: call SetFormationType(SingleFile)
  3. Compute world target = protagonist location + GetTargetFormationOffset()
  4. If protagonist just stopped (`bProtagonistWasMoving && !bProtMoving`): snap to idle facing protagonist forward
  5. If protagonist is moving: accumulate FollowLagAccumulator; once >= FollowFormationFollowLagSeconds: call `UAIBlueprintHelperLibrary::SimpleMoveToLocation(owner controller, target)`
  6. If `SimpleMoveToLocation` fails (returns null path or navigation system unavailable): increment NavFailTimer; if NavFailTimer >= FollowFormationTeleportSeconds: teleport directly to target, log Warning, reset NavFailTimer

- **MIRROR**: COMPONENT_TICK_DISCIPLINE — tick is NOT registered via PrimaryComponentTick; instead AVCompanion calls `TickFollow()` from its own TickComponent
- **IMPORTS**: `#include "AIModule/Classes/Blueprint/AIBlueprintHelperLibrary.h"`, `#include "NavigationSystem.h"`, `#include "Characters/VProtagonist.h"`, `#include "VGameConstants.h"`
- **GOTCHA**: Do NOT enable PrimaryComponentTick on this component. AVCompanion already ticks; adding a second tick for following would double-tick every frame. Mirror VUnderwaterMovementComponent's event-driven approach.
- **GOTCHA**: Offset is in LOCAL space relative to protagonist forward. Must multiply by `Protagonist->GetActorRotation().RotateVector(LocalOffset)` to get world-space target.
- **VALIDATE**: Confirm `AVCompanion::TickComponent` calls `FollowFormationComponent->TickFollow(DeltaTime)` — add that call in AVCompanion.cpp if absent

---

### Task 5: VLootDespawnSystem.h/.cpp
- **ACTION**: Create `Source/VGame/World/VLootDespawnSystem.h` and `.cpp`
- **IMPLEMENT**: `UGameInstanceSubsystem`

  **Header structure:**
  ```cpp
  // Delegates before UCLASS
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnLootDespawned,
      AVLootPickupActor*, DespawnedActor,
      EVLootDespawnReason, Reason);

  UCLASS()
  class VGAME_API UVLootDespawnSystem : public UGameInstanceSubsystem
  {
      void Initialize(FSubsystemCollectionBase&) override;
      void Deinitialize() override;

      /** Called by AVLootPickupActor::BeginPlay to register for despawn tracking. */
      UFUNCTION(BlueprintCallable) void RegisterPickup(AVLootPickupActor* Pickup);

      /** Called by AVLootPickupActor when the player collects it (cancel its timer). */
      UFUNCTION(BlueprintCallable) void NotifyPickupCollected(AVLootPickupActor* Pickup);

      /** Returns true if this pickup is a key item (bIsKeyItem on its VItemData) — never despawns. */
      UFUNCTION(BlueprintPure)    bool IsKeyItemPickup(AVLootPickupActor* Pickup) const;

      UPROPERTY(BlueprintAssignable) FVOnLootDespawned OnLootDespawned;

  private:
      // Maps each tracked pickup to its despawn timer
      TMap<TWeakObjectPtr<AVLootPickupActor>, FTimerHandle> DespawnTimers;
      
      UFUNCTION() void HandleZoneTransitioned(FName NewZone, FName PrevZone);
      void BeginDespawnTimer(AVLootPickupActor* Pickup);
      void ExecuteDespawn(TWeakObjectPtr<AVLootPickupActor> WeakPickup);
      float ResolveDespawnTime(AVLootPickupActor* Pickup) const;
  };
  ```

  **Key implementation details in .cpp:**

  `Initialize()`:
  - Binds `HandleZoneTransitioned` to `VGameEventDispatcher::OnZoneTransitioned`

  `RegisterPickup(Pickup)`:
  - Null guard — log Warning and return if null
  - If `IsKeyItemPickup(Pickup)`: return early (key items never despawn, no timer set)
  - Call `BeginDespawnTimer(Pickup)` — sets FTimerHandle in DespawnTimers map

  `BeginDespawnTimer(Pickup)`:
  - `float Time = ResolveDespawnTime(Pickup)`
  - `World->GetTimerManager().SetTimer(DespawnTimers[WeakPickup], [this, WeakPickup]() { ExecuteDespawn(WeakPickup); }, Time, false)`
  - Uses lambda capture of TWeakObjectPtr (not raw pointer — GC safe)

  `ResolveDespawnTime(Pickup)`:
  - Read pickup's item type: gold item → `LootDespawnTimeGold` (60s)
  - All other items → `LootDespawnTimeDefault` (300s)
  - Detection: compare Pickup's ItemID against VItemIDs gold-type IDs (or check item's EVItemType == Currency)

  `ExecuteDespawn(WeakPickup)`:
  - If `!WeakPickup.IsValid()`: remove from map, return (actor already GC'd)
  - Broadcast `OnLootDespawned(Pickup, EVLootDespawnReason::TimerExpired)`
  - Fire `OnDespawnBegin()` BIE on the actor (Blueprint plays the 0.5s fade-out via FTimerHandle on the actor)
  - Remove from DespawnTimers map

  `HandleZoneTransitioned(NewZone, PrevZone)`:
  - Iterate all entries in DespawnTimers
  - For each valid pickup: clear its timer, broadcast `OnLootDespawned(Pickup, ZoneExited)`, call `Pickup->ForcePoolReturn()` or `Pickup->Destroy()`
  - Clear the entire DespawnTimers map after iteration

  `NotifyPickupCollected(Pickup)`:
  - Find entry in DespawnTimers via TWeakObjectPtr search
  - ClearTimer on the handle
  - Remove from map
  - Broadcast `OnLootDespawned(Pickup, EVLootDespawnReason::Collected)`

  `Deinitialize()`:
  - Clear all timers in DespawnTimers via `World->GetTimerManager().ClearTimer()`
  - Clear DespawnTimers map

- **MIRROR**: SUBSYSTEM_DELEGATE_BEFORE_UCLASS, TIMER_HANDLE_SAFETY
- **IMPORTS**: `#include "Items/VLootPickupActor.h"`, `#include "Core/VGameEventDispatcher.h"`, `#include "VGameConstants.h"`
- **GOTCHA**: `TMap<TWeakObjectPtr<T>, FTimerHandle>` — TWeakObjectPtr has a custom equality/hash implementation in UE5 that makes it valid as a TMap key. This is safe.
- **GOTCHA**: Lambda captures in SetTimer must use `TWeakObjectPtr` for the pickup, NOT raw pointer. The pickup actor could be destroyed (collected, level unload) before the timer fires.
- **VALIDATE**: RegisterPickup called from AVLootPickupActor::BeginPlay → timer fires 300s later → OnLootDespawned broadcasts

---

### Task 6: VPuzzleHintSystem.h/.cpp
- **ACTION**: Create `Source/VGame/World/VPuzzleHintSystem.h` and `.cpp`
- **IMPLEMENT**: `UGameInstanceSubsystem`

  **Header structure:**
  ```cpp
  // Delegates before UCLASS
  DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnPuzzleHintAvailable,
      FName, PuzzleID,
      int32, HintLevel);   // 1, 2, or 3

  DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnPuzzleHintDelivered,
      FName, PuzzleID,
      int32, HintLevel,
      FText, HintText);

  UCLASS()
  class VGAME_API UVPuzzleHintSystem : public UGameInstanceSubsystem
  {
      void Initialize(FSubsystemCollectionBase&) override;
      void Deinitialize() override;

      /** Call when protagonist enters a puzzle zone actor. */
      UFUNCTION(BlueprintCallable) void NotifyPuzzleEntered(FName PuzzleID);
      /** Call when protagonist exits the puzzle zone without solving. */
      UFUNCTION(BlueprintCallable) void NotifyPuzzleExited(FName PuzzleID);
      /** Call when the puzzle is solved — stops timing and clears hint state. */
      UFUNCTION(BlueprintCallable) void NotifyPuzzleSolved(FName PuzzleID);
      /** Blueprint calls this after player accepts the hint offer. Delivers hint text. */
      UFUNCTION(BlueprintCallable) void DeliverHint(FName PuzzleID);
      /** Returns the hint text for a given puzzle and level, without firing delegates. */
      UFUNCTION(BlueprintPure) FText GetHintText(FName PuzzleID, int32 HintLevel) const;
      /** Returns 0 if not in a puzzle; 1-3 for current hint level already shown. */
      UFUNCTION(BlueprintPure) int32 GetCurrentHintLevel(FName PuzzleID) const;

      UPROPERTY(BlueprintAssignable) FVOnPuzzleHintAvailable  OnPuzzleHintAvailable;
      UPROPERTY(BlueprintAssignable) FVOnPuzzleHintDelivered  OnPuzzleHintDelivered;

  private:
      /** Active puzzles: key = PuzzleID, value = elapsed seconds in puzzle. */
      TMap<FName, float> PuzzleTimers;
      /** Hint levels already delivered: key = PuzzleID, value = 0/1/2/3. */
      TMap<FName, int32> HintLevelsGiven;

      FTimerHandle TickTimerHandle;

      UFUNCTION() void TickPuzzleTimers();
      void CheckThresholdsForPuzzle(FName PuzzleID, float ElapsedSeconds);
      float GetThresholdForLevel(int32 Level) const;
      bool ShouldHint() const;   // false on Nullborn difficulty
  };
  ```

  **Key implementation details in .cpp:**

  `Initialize()`:
  - `World->GetTimerManager().SetTimer(TickTimerHandle, this, &UVPuzzleHintSystem::TickPuzzleTimers, PuzzleHintTickInterval, true)`
  - Tick interval is 30s — sufficient precision for 3-minute thresholds

  `TickPuzzleTimers()`:
  - For each entry in PuzzleTimers: increment by `PuzzleHintTickInterval`
  - Call `CheckThresholdsForPuzzle(ID, NewTime)` for each

  `CheckThresholdsForPuzzle(PuzzleID, ElapsedSeconds)`:
  - If `!ShouldHint()`: return (Nullborn never hints)
  - `int32 CurrentLevel = HintLevelsGiven.FindRef(PuzzleID)` (defaults to 0)
  - Check if any threshold > CurrentLevel is crossed:
    - L1 threshold: if `ElapsedSeconds >= GetThresholdForLevel(1) && CurrentLevel < 1`: broadcast `OnPuzzleHintAvailable(PuzzleID, 1)`
    - L2: if `ElapsedSeconds >= GetThresholdForLevel(2) && CurrentLevel < 2`: broadcast `OnPuzzleHintAvailable(PuzzleID, 2)` (only if L1 was already given — `CurrentLevel >= 1`)
    - L3: if `ElapsedSeconds >= GetThresholdForLevel(3) && CurrentLevel < 3` AND `CurrentLevel >= 2`: broadcast level 3

  `GetThresholdForLevel(Level)`:
  - Read `VDifficultySubsystem::GetCurrentDifficulty()`
  - Woven Path (Easy): L1=180, L2=420, L3=720
  - Unveiled (Normal): L1=300, L2=600, L3=900
  - Nullborn: returns `FLT_MAX` (never triggers — but ShouldHint() gates first)

  `DeliverHint(PuzzleID)`:
  - `int32 NextLevel = HintLevelsGiven.FindRef(PuzzleID) + 1`
  - Clamp to [1, 3]
  - `HintLevelsGiven.Add(PuzzleID, NextLevel)`
  - `FText Text = GetHintText(PuzzleID, NextLevel)`
  - Broadcast `OnPuzzleHintDelivered(PuzzleID, NextLevel, Text)`

  `GetHintText(PuzzleID, HintLevel)`:
  - PuzzleID dispatch:
    - If `PuzzleID == FName("puzzle_seal_lock")`:
      - L1: `NSLOCTEXT("VPuzzle","SealLock_L1","The Resonance Disc responds to certain glyphs...")`
      - L2: `NSLOCTEXT("VPuzzle","SealLock_L2","The disc pulses stronger near the [element] glyphs. Start there.")`
      - L3: `NSLOCTEXT("VPuzzle","SealLock_L3","The sequence begins with [first element]. The disc will guide you.")`
    - Unknown PuzzleID: log Warning, return `NSLOCTEXT("VPuzzle","Generic_L1","Examine the room carefully.")`

  `NotifyPuzzleSolved(PuzzleID)`:
  - Remove from PuzzleTimers
  - Remove from HintLevelsGiven
  - No delegate broadcast needed — solving is Blueprint's responsibility to handle visually

- **MIRROR**: SUBSYSTEM_DELEGATE_BEFORE_UCLASS, STATIC_CONSTEXPR_CONSTANTS (use ValdruunConstants for thresholds)
- **IMPORTS**: `#include "World/VDifficultySubsystem.h"`, `#include "VGameConstants.h"`, `#include "VTypes.h"`
- **GOTCHA**: `TMap::FindRef()` returns a default-constructed value (0 for int32) when key is absent — safe to use without Contains() check first
- **GOTCHA**: Hint levels are NOT saved. Per-session only. Players who reload a save near a puzzle will have their hint timer reset. This is intentional (transient state).
- **VALIDATE**: Enter puzzle zone → NotifyPuzzleEntered → wait 31s (2 tick intervals) → no hint yet → wait 180s total → OnPuzzleHintAvailable fires with Level=1

---

### Task 7: VCutsceneGalleryWidget.h/.cpp
- **ACTION**: Create `Source/VGame/UI/VCutsceneGalleryWidget.h` and `.cpp`
- **IMPLEMENT**: Abstract `UUserWidget` (ZOrder `CutsceneGalleryWidgetZOrder` = 60)

  **Key structs:**
  ```cpp
  USTRUCT(BlueprintType)
  struct FVGalleryEntry
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FName              CinematicID;
      UPROPERTY(BlueprintReadOnly) FText              DisplayTitle;
      UPROPERTY(BlueprintReadOnly) TObjectPtr<UTexture2D> ThumbnailTexture = nullptr;
      UPROPERTY(BlueprintReadOnly) EVGalleryCategory  Category = EVGalleryCategory::StoryMoments;
      UPROPERTY(BlueprintReadOnly) bool               bIsUnlocked = false;
      // Locked entries show silhouette thumbnail + "???" title in Blueprint
  };
  ```

  **Widget API:**
  - `OpenGallery(const TArray<UVCinematicData*>& AllCinematics)` — builds `TArray<FVGalleryEntry>` by checking each cinematic's `OnCompleteFlagName` via VQuestManager; unlocked = `GetFlag(OnCompleteFlagName) != 0`. Fires `OnGalleryOpened(Entries)` BIE. Sets ActiveCategory = StoryMoments.
  - `SetActiveCategory(EVGalleryCategory)` — filters entries array; fires `OnCategoryChanged(Category, FilteredEntries)` BIE. Locked entries from Endings category are shown only if the player has seen them (not shown at all if never reached — prevents spoilers).
  - `SelectEntry(FName CinematicID)` — finds entry; if locked: fires `OnLockedEntrySelected()` BIE. If unlocked: fires `OnEntrySelected(Entry)` BIE.
  - `NotifyReplayPressed(FName CinematicID)` — BlueprintCallable; finds the `UVCinematicData*` in registered list; calls `GI->GetSubsystem<UVCinematicManager>()->PlayCinematic(Data)`; fires `OnGalleryClosed()` BIE so Blueprint removes the widget
  - `CloseGallery()` — fires `OnGalleryClosed()` BIE

  **BlueprintImplementableEvents:**
  `OnGalleryOpened(Entries)`, `OnCategoryChanged(Category, FilteredEntries)`, `OnEntrySelected(Entry)`, `OnLockedEntrySelected()`, `OnGalleryClosed()`

- **MIRROR**: BIE_NAMING_CONVENTION, WEAKOBJECTPTR_CACHED_REF for `TWeakObjectPtr<UVCinematicManager> CachedCinematicManager`
- **IMPORTS**: `#include "Cinematics/VCinematicManager.h"`, `#include "Cinematics/VCinematicData.h"`, `#include "Quests/VQuestManager.h"`
- **GOTCHA**: The widget does NOT own the `TArray<UVCinematicData*>` AllCinematics — it receives it from Blueprint via `OpenGallery()`. Blueprint must pass all DataAssets (loaded from Content/Data/Cinematics/) to avoid the widget needing to load assets itself.
- **GOTCHA**: Endings category: only show endings the player has actually reached. Check `VQuestManager::GetFlag("CascadeComplete")` for Standard Ending and `VQuestManager::GetFlag("TrueEnding_Seen")` for True Ending. Never show True Ending entry until seen.
- **VALIDATE**: OpenGallery called with 20 cinematics → 7 TypeB unlocked by flags → gallery shows 7 unlocked + 13 locked silhouettes in correct categories

---

### Task 8: VSoundTestWidget.h/.cpp
- **ACTION**: Create `Source/VGame/UI/VSoundTestWidget.h` and `.cpp`
- **IMPLEMENT**: Abstract `UUserWidget` (ZOrder `SoundTestWidgetZOrder` = 60)

  **Key struct:**
  ```cpp
  USTRUCT(BlueprintType)
  struct FVSoundTrackEntry
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FName   TrackID;
      UPROPERTY(BlueprintReadOnly) FText   DisplayName;
      UPROPERTY(BlueprintReadOnly) FText   ComposerName;
      UPROPERTY(BlueprintReadOnly) FText   FirstHeardZoneDisplay;  // e.g. "First heard in Hearthpost"
      UPROPERTY(BlueprintReadOnly) bool    bIsUnlocked  = false;
      UPROPERTY(BlueprintReadOnly) bool    bIsPlaying   = false;
      UPROPERTY(BlueprintReadOnly) bool    bIsSevenfoldComplete = false; // locked until True Ending
  };
  ```

  **Widget API:**
  - `OpenSoundTest(const FVSoundTestSaveData& SaveData)` — builds `TArray<FVSoundTrackEntry>` from `SaveData.UnlockedTrackIDs`. Applies Sevenfold Complete lock: if `GetFlag("TrueEnding_Seen") == 0`, Sevenfold Complete track is locked. Fires `OnSoundTestOpened(Entries)` BIE.
  - `NotifyTrackPressed(FName TrackID)` — if already playing: stop (toggle). If new track: stop current, play new via `OnPlayTrackRequested(TrackID, SoundAsset)` BIE (Blueprint resolves the USoundBase from TrackID via DataRegistry). Sets `bIsPlaying = true` on selected entry. Fires `OnPlaybackStateChanged(TrackID, bIsPlaying)`.
  - `NotifyStopPressed()` — stops current playback. Fires `OnPlaybackStateChanged(ActiveTrackID, false)`.
  - `CloseSoundTest()` — calls `NotifyStopPressed()` first, then fires `OnSoundTestClosed()` BIE.
  - `GetCurrentlyPlayingTrackID()` BlueprintPure — returns `ActiveTrackID` or NAME_None.

  **BlueprintImplementableEvents:**
  `OnSoundTestOpened(Entries)`, `OnPlayTrackRequested(TrackID, FirstHeardZoneID)`, `OnPlaybackStateChanged(TrackID, bIsNowPlaying)`, `OnSoundTestClosed()`

- **MIRROR**: BIE_NAMING_CONVENTION
- **IMPORTS**: `#include "VTypes.h"`, `#include "Quests/VQuestManager.h"`
- **GOTCHA**: C++ does NOT call VAudioManager directly — that would interrupt exploration music. Blueprint handles sound asset resolution and playback via a local UAudioComponent. C++ only manages state (which track is selected, bIsPlaying tracking).
- **GOTCHA**: Volume respects the player's music volume setting — Blueprint binds its local UAudioComponent volume to the same slider as the main music volume.
- **VALIDATE**: Open with 5 unlocked tracks → all 5 show → Sevenfold Complete locked → pressing track 1 fires `OnPlayTrackRequested` → pressing same track fires again with bIsNowPlaying=false

---

### Task 9: VPostGameStatsWidget.h/.cpp
- **ACTION**: Create `Source/VGame/UI/VPostGameStatsWidget.h` and `.cpp`
- **IMPLEMENT**: Abstract `UUserWidget` (ZOrder `PostGameStatsWidgetZOrder` = 60)

  **Key structs:**
  ```cpp
  USTRUCT(BlueprintType)
  struct FVStatEntry
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FText  Label;
      UPROPERTY(BlueprintReadOnly) FText  ValueText;
      /** 0.0–1.0 for bar display; -1.0 means no progress bar (pure text). */
      UPROPERTY(BlueprintReadOnly) float  NormalizedProgress = -1.0f;
  };

  USTRUCT(BlueprintType)
  struct FVStatCategory
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) FText               CategoryName;
      UPROPERTY(BlueprintReadOnly) TArray<FVStatEntry> Entries;
  };
  ```

  **Widget API:**
  - `PopulateStats(const UVValdruunSaveGame* SaveGame)` — builds 6 `FVStatCategory` entries. Fires `OnStatsPopulated(Categories)` BIE. Must be called with a valid (non-null) save game pointer.
  - `SetActiveCategory(int32 CategoryIndex)` — fires `OnCategorySelected(Category, CategoryIndex)` BIE.
  - `CloseStats()` — fires `OnStatsClosed()` BIE.

  **PopulateStats() category building:**

  *Combat category:*
  - "Enemies Defeated": `SaveGame->ProtagonistData.PostGameStats.TotalEnemiesDefeated` (no bar)
  - "Archons Defeated": `TotalArchonsDefeated / 7` (normalized bar)
  - "Highest Combo Chain": `HighestComboChain` (no bar)
  - "Total Breaks": `TotalBreaksLanded` (no bar)
  - "Total Staggers": `TotalStaggers` (no bar)
  - "Burst Phases Activated": `TotalBurstPhases` (no bar)
  - "Times Downed": `TimesProtagonistDowned` (no bar)

  *World category:*
  - "Zones Explored": count `SaveGame->WorldData.RevealedZoneIDs.Num()` of 36 (normalized bar)
  - "Beacons Activated": count unlocked waystone beacons of 47 (normalized bar)
  - "Memory Stones Found": count `SaveGame->MemoryStoneData.FoundStoneIDs.Num()` of 31 (normalized bar)
  - "Resonance Discs Found": count of 12 (normalized bar)
  - "Null Anchors Destroyed": count anchors with Destroyed state of 9 (normalized bar)

  *Companions category:*
  - "Companions Recruited": `SaveGame->CompanionData.RecruitedCompanionIDs.Num()` of 8 (bar)
  - "Companions at Bond Tier": count where RelationshipValue >= BondedThreshold of 8 (bar)
  - "Campfire Scenes Seen": count quest flags starting with "Campfire_" that are set of 28 (bar)
  - "Personal Quests Completed": count from quest save data

  *Economy category:*
  - "Total Gold Earned": `PostGameStats.TotalGoldEarned` (no bar)
  - "Total Gold Spent": `TotalGoldSpent` (no bar)
  - "Priciest Purchase": `FText::Format("... ({0} gold)", PriciesItemGoldValue)` (no bar)
  - "Items Crafted": `TotalItemsCrafted` (no bar)

  *Guild category:*
  - "Unveiled Rank": read from VUnveiledRankManager save data (no bar)
  - "Guild Quests Completed": sum of all tier counts (no bar)
  - "Rumors Collected": `RumorsCollected` (no bar)

  *Choices category:*
  - "Your Ending": `GetFlag("TrueEnding_Seen") != 0` ? "True Ending — The Unveiled" : `GetFlag("CascadeComplete") != 0` ? "Standard Ending — The Waking" : "Journey Ongoing" (no bar)
  - "Major Decisions": 3 summary lines for decisions stored in DecisionFlags (Whispering Dell choice, Vael's past, Cascade sacrifice — read flags, format as human-readable text)

- **MIRROR**: BIE_NAMING_CONVENTION, WEAKOBJECTPTR_CACHED_REF for save game access
- **IMPORTS**: `#include "Save/VValdruunSaveGame.h"`, `#include "Quests/VQuestManager.h"`
- **GOTCHA**: The widget takes `const UVValdruunSaveGame*` not a TWeakObjectPtr — the save game is owned by VSaveManager for the duration of the session. Blueprint should pass `VSaveManager::GetCurrentSaveGame()` at the time of opening.
- **GOTCHA**: `PostGameStats` counters are populated by Blueprint at runtime events. If the player accesses post-game stats mid-game (e.g. pause menu), the counters reflect current progress only. The screen header should say "Your Journey So Far" until CascadeComplete, then "Journey Complete."
- **VALIDATE**: PopulateStats with a mock save → all 6 categories built → category 0 (Combat) has 7 entries → no crash on zero-value fields

---

### Task 10: VColorblindTestWidget.h/.cpp
- **ACTION**: Create `Source/VGame/UI/VColorblindTestWidget.h` and `.cpp`
- **IMPLEMENT**: Abstract `UUserWidget` (ZOrder `ColorblindTestWidgetZOrder` = 70)

  **Widget API:**
  - `OpenPreview(EVColorblindMode InitialMode)` — caches `ActivePreviewMode = InitialMode`. Builds `TArray<FVColorblindElementPreview>` (9 entries, one per EVElementType). Fires `OnPreviewOpened(Previews, InitialMode)` BIE.
  - `SetPreviewMode(EVColorblindMode NewMode)` — updates `ActivePreviewMode`; rebuilds previews with new colors; fires `OnPreviewModeChanged(NewMode, UpdatedPreviews)` BIE immediately (live preview, no delay).
  - `NotifyApplyPressed()` — calls `GI->GetSubsystem<UVColorAccessibilitySystem>()->ApplyColorblindMode(ActivePreviewMode)`; then fires `OnModeApplied(ActivePreviewMode)` BIE (Blueprint saves settings via VSettingsManager).
  - `ClosePreview()` — fires `OnPreviewClosed()` BIE.

  **Key struct:**
  ```cpp
  USTRUCT(BlueprintType)
  struct FVColorblindElementPreview
  {
      GENERATED_BODY()
      UPROPERTY(BlueprintReadOnly) EVElementType ElementType = EVElementType::None;
      UPROPERTY(BlueprintReadOnly) FText         ElementName;
      /** Color under the current preview mode (not necessarily the active game mode). */
      UPROPERTY(BlueprintReadOnly) FLinearColor  PreviewColor = FLinearColor::White;
      /** Shape used for shield gem — mirrors EVNullShieldGemShape from Phase 64. */
      UPROPERTY(BlueprintReadOnly) FName         GemShapeName;  // "pentagon", "triangle" etc
      UPROPERTY(BlueprintReadOnly) FLinearColor  DamageNumberColor = FLinearColor::White;
  };
  ```

  **BuildPreviews(EVColorblindMode Mode):**
  - For each of 9 EVElementType values (Ice/Fire/Water/Earth/Air/Light/Shadow/Null):
    - `PreviewColor = UVColorAccessibilitySystem::GetElementColorForMode(Element, Mode)` — add static overload taking explicit mode (not reading current game mode); this avoids a chicken-and-egg where the player is previewing a mode different from the active one
    - `GemShapeName = UVNullShieldVisualComponent::GetElementShapeName(Element)` — reuse existing static
    - `DamageNumberColor = PreviewColor` (damage numbers use the same color palette)
  - Returns `TArray<FVColorblindElementPreview>` (9 entries)

  **Add `GetElementColorForMode(EVElementType, EVColorblindMode)` to VColorAccessibilitySystem:**
  - Static `BlueprintPure` overload that takes an explicit mode parameter rather than reading `ActiveColorblindMode`
  - Uses the same switch/palette tables as the existing `GetElementColor()` method
  - This allows the preview widget to show all 4 modes simultaneously if needed without affecting actual game color state

- **MIRROR**: BIE_NAMING_CONVENTION
- **IMPORTS**: `#include "World/VColorAccessibilitySystem.h"`, `#include "Combat/VNullShieldVisualComponent.h"`, `#include "VTypes.h"`
- **GOTCHA**: `ApplyColorblindMode()` on VColorAccessibilitySystem changes the LIVE game state. The widget only calls this when `NotifyApplyPressed()` fires — not on every `SetPreviewMode()` call. Preview is purely visual via `BuildPreviews()`.
- **GOTCHA**: `VColorAccessibilitySystem::GetElementColorForMode` is a NEW static overload that must be added to VColorAccessibilitySystem.h/.cpp. It is NOT the existing `GetElementColor()`. The existing function reads `ActiveColorblindMode`; the new one takes mode as a parameter.
- **VALIDATE**: Open on Protanopia → 9 entries show protanopia palette → click Deuteranopia → colors update live → click Apply → VColorAccessibilitySystem::ApplyColorblindMode called → OnModeApplied fires

---

## Testing Strategy

### Unit Tests

| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| Formation offset Slot0 Loose | Protagonist at origin facing +X | Companion target = (-150, 100, 0) world | No |
| Formation offset Slot1 SingleFile | Same | Companion target = (-300, 0, 0) world | No |
| NavMesh narrow detection | Narrow corridor < 250cm | EVFormationType::SingleFile auto-selected | Yes |
| Emergency teleport | NavFail for 3+ seconds | Companion teleported + warning logged | Yes |
| LootDespawn key item | RegisterPickup(KeyItem) | No timer created | Yes |
| LootDespawn zone exit | HandleZoneTransitioned | All pickups despawned with ZoneExited reason | Yes |
| PuzzleHint Nullborn | ShouldHint() on Nullborn | Returns false — no hints ever | Critical |
| PuzzleHint L2 without L1 | 420s elapsed, L1 not given | L2 NOT broadcast (gates require prior level) | Yes |
| Gallery locked endings | True Ending not seen | True Ending entry NOT shown | Critical |
| SoundTest Sevenfold lock | TrueEnding_Seen == 0 | Complete track locked | Critical |
| ColorblindTest preview | SetPreviewMode(Deuteranopia) | Colors update without calling ApplyColorblindMode | Yes |
| PostGameStats zero counters | New save, no progress | All values display as 0 / 0 of N — no crash | Yes |

### Edge Cases Checklist
- [x] Companion slot index out of range (> 1) — clamp to Slot1 behavior with Warning log
- [x] VLootDespawnSystem with null AVLootPickupActor ref — skip silently
- [x] PuzzleHintSystem puzzle entered twice without exit — idempotent (timer continues, not reset)
- [x] Gallery with zero cinematics passed — OnGalleryOpened fires with empty array; Blueprint shows "No cinematics yet"
- [x] SoundTest with empty save data — OnSoundTestOpened fires with empty array; Blueprint shows "No tracks heard yet"
- [x] PostGameStats with null save game — early return + Warning log; no crash

---

## Validation Commands

### Static Analysis
```bash
clang-tidy Valdruun/Source/VGame/Companions/VCompanionFollowFormation.cpp -- -std=c++17
clang-tidy Valdruun/Source/VGame/World/VLootDespawnSystem.cpp -- -std=c++17
clang-tidy Valdruun/Source/VGame/World/VPuzzleHintSystem.cpp -- -std=c++17
```
EXPECT: Zero warnings on nullptr dereference, uninitialized vars, or use-after-free

### Build Validation
```bash
cmake --build build 2>&1 | grep -E "error:|warning:"
```
EXPECT: Zero errors; zero "unused variable" warnings in new files

### Magic Number Check
```bash
grep -rn "[0-9]\{3,\}\." Valdruun/Source/VGame/Companions/VCompanionFollowFormation.cpp
grep -rn "[0-9]\{3,\}\." Valdruun/Source/VGame/World/VLootDespawnSystem.cpp
grep -rn "[0-9]\{3,\}\." Valdruun/Source/VGame/World/VPuzzleHintSystem.cpp
```
EXPECT: No raw numeric literals with 3+ digits (all must be in VGameConstants.h)

### Delegate Order Check
```bash
grep -n "DECLARE_DYNAMIC_MULTICAST" Valdruun/Source/VGame/World/VLootDespawnSystem.h
grep -n "UCLASS()" Valdruun/Source/VGame/World/VLootDespawnSystem.h
```
EXPECT: DECLARE line number < UCLASS() line number

### Save Struct Order Check
```bash
grep -n "FVSoundTestSaveData\|FVPostGameStatsData\|FVProtagonistSaveData" \
     Valdruun/Source/VGame/Save/VValdruunSaveGame.h | head -10
```
EXPECT: FVSoundTestSaveData and FVPostGameStatsData appear on LOWER line numbers than FVProtagonistSaveData

### Manual Validation
- [ ] Enter puzzle zone → no hint for 3 minutes on Woven Path
- [ ] After 3 minutes → `OnPuzzleHintAvailable` fires → call `DeliverHint()` → `OnPuzzleHintDelivered` fires with Level=1
- [ ] Open gallery from pause menu → locked cinematics show silhouette
- [ ] Play one TypeB cinematic in story → re-open gallery → that cinematic now shows thumbnail
- [ ] Open sound test → play track → close sound test → track stops (CloseSoundTest calls Stop)
- [ ] Open colorblind test → switch to Protanopia → element colors change live → click Apply
- [ ] Loot drops from enemy → 5 minutes pass → loot despawn fade-out and remove
- [ ] Loot drops → immediately zone transition → loot cleared with ZoneExited reason

---

## Acceptance Criteria
- [ ] All 10 tasks completed
- [ ] VGameConstants.h has 22 new constants in Phase 85 block
- [ ] VTypes.h has 3 new enum types in Phase 85 block
- [ ] VValdruunSaveGame.h has FVSoundTestSaveData + FVPostGameStatsData before FVProtagonistSaveData
- [ ] All new files have full `/** */` comment blocks on every function (CLAUDE.md requirement)
- [ ] No magic numbers in any new .cpp file
- [ ] All DYNAMIC_MULTICAST_DELEGATE declarations appear before their UCLASS() in .h files
- [ ] All FTimerHandle usages are cleared in EndPlay()/Deinitialize()/NativeDestruct()
- [ ] Build succeeds with zero errors

## Completion Checklist
- [ ] VCompanionFollowFormation uses TWeakObjectPtr for protagonist ref, not TObjectPtr
- [ ] VCompanionFollowFormation tick is driven by AVCompanion, not PrimaryComponentTick
- [ ] VLootDespawnSystem lambda captures use TWeakObjectPtr (not raw pointer)
- [ ] VPuzzleHintSystem timers cleared in Deinitialize()
- [ ] VCutsceneGalleryWidget Endings category respects seen-flag gate
- [ ] VSoundTestWidget does NOT call VAudioManager directly (delegates to Blueprint)
- [ ] VPostGameStatsWidget header says "Journey Complete" only after CascadeComplete flag
- [ ] VColorblindTestWidget calls ApplyColorblindMode only on NotifyApplyPressed, not SetPreviewMode
- [ ] GetElementColorForMode static overload added to VColorAccessibilitySystem
- [ ] VValdruunSaveGame.h save struct ordering validated
- [ ] docs/claude-phases.md Phase 85 entry written
- [ ] CLAUDE.md "Current Build Status" updated to Phases 1–85 complete
- [ ] CLAUDE.md "DO NOT RECREATE" list updated with all new files
- [ ] README.md updated with Phase 85 + final stats

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| AVCompanion lacks TickComponent or doesn't call TickFollow | Medium | High | Read AVCompanion.cpp before writing; add the call if absent (Phase 83 did not add it) |
| VColorAccessibilitySystem has no static GetElementColorForMode overload | Certain | Medium | Task 10 explicitly adds it to VColorAccessibilitySystem.h/.cpp |
| FVSoundTestSaveData ordering error causes compile failure | Low | High | Task 3 GOTCHA documents this; grep validation command confirms ordering |
| Loot despawn fires on key item pickups | Low | High | RegisterPickup() has explicit bIsKeyItem early-return guard |
| Puzzle L2 triggers before L1 was delivered | Medium | Medium | CheckThresholdsForPuzzle() gates each level on the previous level being shown |

## Notes
- Phase 85 is the **final phase** of Valdruun's C++ architecture (85 of 85). After implementation, the full recompile step documented in the phase guide file should be run.
- `VFormation` (EVFormationType) is reserved but uses Loose behavior — the spec defines only 2-companion offsets; a true V-Formation requires 3+ companions with angles. Adding angle math without a spec would be overbuilding.
- The `GetElementColorForMode()` static overload on VColorAccessibilitySystem is a small surgical extension, not a new system. It follows the existing static method pattern but takes mode as a parameter instead of reading the active mode from state.
- VSaveManager Blueprint hookups required after implementation: `VSaveManager::CollectSaveData()` must write `SoundTestData` and `PostGameStats` from `FVProtagonistSaveData`; `ApplySaveData()` must restore them. VNewGamePlusManager must preserve `SoundTestData` across NG+ runs (sound test history persists) but should reset `PostGameStats` for a fresh counter start.
