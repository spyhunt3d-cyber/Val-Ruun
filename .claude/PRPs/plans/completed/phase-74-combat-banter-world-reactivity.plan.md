# Plan: Phase 74 — Combat Banter & World Reactivity

## Summary
Implement a companion banter system that fires short contextual voice lines in response to gameplay events. Two modes: **combat banter** (enemy killed, stagger, burst, ally downed, victory) and **world reactivity** (zone entered, anchor destroyed, nullrift warning, chapter announced, level up). A new `UVBanterManager` subsystem binds to the existing `VGameEventDispatcher` delegates and selects eligible lines by active-party membership, approval tier, cooldowns, and context filters. A lightweight HUD speech-bubble widget displays the line; no player input required.

## User Story
As a player, I want active companions to spontaneously comment during combat and while exploring, so that the party feels alive and reactive to the world rather than silent bystanders.

## Problem → Solution
Currently companions are silent outside dedicated dialogue encounters. → Add a data-driven banter subsystem that reacts to the 20 VGameEventDispatcher events and displays companion voice-line bubbles with zero impact on gameplay flow.

## Metadata
- **Complexity**: Medium
- **Source PRD**: N/A
- **PRD Phase**: N/A — standalone phase
- **Estimated Files**: 7 (2 modified, 5 new)

---

## UX Design

### Before
```
┌──────────────────────────────┐
│  Companions are silent.      │
│  Enemy dies → nothing.       │
│  Burst Phase → nothing.      │
│  New kingdom → nothing.      │
└──────────────────────────────┘
```

### After
```
┌──────────────────────────────┐
│  Enemy dies:                 │
│  [Keth portrait]             │
│  "That one won't get up."    │
│                              │
│  New kingdom:                │
│  [Seriva portrait]           │
│  "I've never seen such       │
│   frost in the air before."  │
└──────────────────────────────┘
```

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Enemy kill | Silent | Companion speech bubble (3.5s) | Gated by global cooldown |
| Burst Phase | Silent | Speech bubble from active companion | Combat cooldown (8s) |
| Zone transition | Silent | Speech bubble about new area | Context-filtered by zone |
| Anchor destroyed | Silent | Companion reacts | Story-weight event |

---

## Mandatory Reading

Files that MUST be read before implementing:

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `VTypes.h` | ~530-540 | VCompanionIDs namespace — use these, not raw strings |
| P0 | `Core/VGameEventDispatcher.h` | all | All 20 delegates Phase 74 binds to |
| P0 | `Companions/VCompanionManager.h` | all | `IsCompanionActive()`, `GetActiveParty()` |
| P0 | `Companions/VApprovalSystem.h` | all | `GetApprovalTier()`, `IsAtLeastTier()` |
| P1 | `Companions/VCompanionData.h` | all | `EVApprovalTier` enum values |
| P1 | `UI/VTutorialWidget.h` | all | Closest widget pattern to VBanterWidget (auto-dismiss, queue guard) |
| P1 | `UI/VCombatAdvisoryWidget.h` | all | Auto-dismiss timer pattern |
| P2 | `Audio/VAudioManager.h` | 1-120 | `NotifyEnemyKilled/Staggered` reserved no-ops Phase 74 activates |
| P2 | `Companions/VTacticalAdvisorSystem.h` | 1-60 | FVCompanionRecommendation struct pattern — similar to FVBanterLine |

## External Documentation
N/A — feature uses established internal patterns.

---

## Patterns to Mirror

### NAMING_CONVENTION
```cpp
// SOURCE: Companions/VTacticalAdvisorSystem.h:35-50
USTRUCT(BlueprintType)
struct FVCompanionRecommendation
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FName CompanionID;

    UPROPERTY(BlueprintReadOnly, Category = "Advisory")
    FText RecommendationReason;
};
// → FVBanterLine follows same struct naming: FV prefix, BlueprintType, BlueprintReadOnly props
```

### SUBSYSTEM_INITIALIZE_DELEGATE_BIND
```cpp
// SOURCE: Core/VGameEventDispatcher.cpp (Phase 59 pattern)
// VTutorialManager does the same — binds to VGameEventDispatcher in Initialize()
void UVTutorialManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
    {
        Dispatcher->OnCombatStarted.AddDynamic(this, &UVTutorialManager::HandleCombatStarted);
        // ... more bindings
    }
}
// → VBanterManager::Initialize() follows this exact pattern for 7 delegates
```

### WIDGET_AUTO_DISMISS
```cpp
// SOURCE: UI/VTutorialWidget.cpp (Phase 62 pattern)
// NativeTick runs ONLY while bIsShowing (idle overhead zero):
//   PrimaryComponentTick.bCanEverTick = false; // disable by default
//   Enable Tick on ShowBanter(), disable on Dismiss() / auto-dismiss
// bIsShowing guard prevents OnBanterShown firing multiple times
```

### DATA_ASSET_REGISTRATION
```cpp
// SOURCE: Companions/VTacticalAdvisorSystem.h — AllZoneThreatData pattern
// SOURCE: UI/VTutorialManager.h — AllTutorialData + RegisterTutorial()
UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
TArray<TObjectPtr<UVBanterData>> AllBanterData;
// → set in BP_VBanterManager class defaults, registered at Initialize()
```

### DOUBLE_FIRE_GUARD
```cpp
// SOURCE: UI/VHotbarAssignWidget.cpp:22 — bChoiceMade
// SOURCE: UI/VGameOverWidget.cpp:40 — bChoiceMade
bool bBanterActive = false;
// → set true when a line begins displaying, false after auto-dismiss or DismissBanter()
// → TriggerBanter() returns immediately if bBanterActive == true (queues instead)
```

### APPROVAL_GATE
```cpp
// SOURCE: Companions/VApprovalSystem.h:121
bool IsAtLeastTier(FName CompanionID, EVApprovalTier Tier) const;
// → GetEligibleLines() calls IsAtLeastTier(CompanionID, Entry->MinApprovalTier)
// → Default MinApprovalTier = EVApprovalTier::Guarded (always passes in early game)
```

### UFUNCTION_DYNAMIC_DELEGATE
```cpp
// SOURCE: UI/VQuestTrackerWidget.h:95 — HandleTrackedQuestChanged
// All DYNAMIC delegate callbacks MUST have UFUNCTION() — without it AddDynamic
// compiles silently but the callback never fires at runtime.
UFUNCTION()
void HandleCharacterDied(FName CharacterID, bool bIsPartyMember);
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `VTypes.h` | UPDATE | Add `EVBanterTrigger` enum (Phase 74 block) |
| `VGameConstants.h` | UPDATE | Add banter timing + widget ZOrder constants |
| `Companions/VBanterData.h` | CREATE | UPrimaryDataAsset — one banter line entry |
| `Companions/VBanterManager.h` | CREATE | UGameInstanceSubsystem header |
| `Companions/VBanterManager.cpp` | CREATE | Subsystem implementation |
| `UI/VBanterWidget.h` | CREATE | Abstract UUserWidget header |
| `UI/VBanterWidget.cpp` | CREATE | Speech bubble widget |

## NOT Building
- No VAudioManager modifications — voice lines fired via BIE, Blueprint routes to VAudioManager
- No VDialogueManager modifications — banter is NOT a dialogue session; no player input, no node tree
- No VHUD C++ modifications — Blueprint binds `VBanterManager::OnBanterLineReady` directly
- No save data — banter state is transient (cooldowns reset per session by design)
- No actual authored banter lines — Brenden fills data assets in the UE5 editor; C++ defines the schema and registration system only

---

## Step-by-Step Tasks

### Task 1: VTypes.h — EVBanterTrigger enum
- **ACTION**: Add a Phase 74 block to VTypes.h
- **IMPLEMENT**:
```cpp
// =========================================================
// PHASE 74 — Banter & World Reactivity
// =========================================================

/**
 * EVBanterTrigger
 *
 * Events that can trigger a companion banter line.
 * VBanterData assets specify which trigger they respond to.
 * VBanterManager binds to VGameEventDispatcher delegates and
 * maps the gameplay event to the appropriate EVBanterTrigger value.
 *
 * Combat triggers fire during VGameEventDispatcher::OnCharacterDied /
 * OnBurstPhaseStarted / OnCombatEnded. World triggers fire during
 * OnZoneTransitioned / OnAnchorDestroyed / OnNullriftLevelChanged /
 * OnChapterAnnounced / OnLevelUp.
 */
UENUM(BlueprintType)
enum class EVBanterTrigger : uint8
{
    None           UMETA(DisplayName = "None"),

    // ── Combat ──────────────────────────────────────────────────────────
    EnemyKilled    UMETA(DisplayName = "Enemy Killed"),
    EnemyStaggered UMETA(DisplayName = "Enemy Staggered"),
    BurstActivated UMETA(DisplayName = "Burst Phase Activated"),
    AllyDowned     UMETA(DisplayName = "Ally Downed"),
    CombatVictory  UMETA(DisplayName = "Combat Victory"),

    // ── World / Exploration ──────────────────────────────────────────────
    ZoneEntered    UMETA(DisplayName = "Zone Entered"),
    AnchorDestroyed UMETA(DisplayName = "Null Anchor Destroyed"),
    NullriftWarning UMETA(DisplayName = "Nullrift Warning (50%+)"),
    ChapterAnnounced UMETA(DisplayName = "Chapter Announced"),
    LevelUp        UMETA(DisplayName = "Level Up"),
};
```
- **MIRROR**: VTypes.h UENUM pattern (same block format as EVThreatLevel Phase 72, EVEnemySkillType Phase 73)
- **IMPORTS**: Already in VTypes.h — no new includes needed
- **GOTCHA**: Place in a clearly labeled Phase 74 block, after the Phase 73 block. Do NOT insert into the middle of existing enums.
- **VALIDATE**: Count 11 values (None + 5 combat + 5 world). Verify UENUM(BlueprintType) macro.

---

### Task 2: VGameConstants.h — banter constants
- **ACTION**: Add a Phase 74 block to VGameConstants.h
- **IMPLEMENT**:
```cpp
// =========================================================
// PHASE 74 — Combat Banter & World Reactivity
// =========================================================

/** Minimum seconds between ANY two banter lines (exploration). Prevents line spam. */
constexpr float BanterGlobalCooldownSeconds = 12.0f;

/** Minimum seconds between banter lines during combat. Shorter because events are fast. */
constexpr float BanterCombatCooldownSeconds = 8.0f;

/** Minimum seconds before the same companion can speak again (any trigger). */
constexpr float BanterPerCompanionCooldownSeconds = 30.0f;

/** Minimum seconds before the same banter line can fire again (per-line variety). */
constexpr float BanterLineCooldownSeconds = 120.0f;

/** How long the speech bubble widget stays on screen before auto-dismissing. */
constexpr float BanterDisplaySeconds = 3.5f;

/** Maximum queued banter lines before new ones are discarded. */
constexpr int32 BanterQueueMaxDepth = 2;

/** Z-order for VBanterWidget — above hotbar (30), below HUD (45). */
constexpr int32 BanterWidgetZOrder = 38;
```
- **MIRROR**: VGameConstants.h constant block format (constexpr, grouped by system, commented)
- **IMPORTS**: No new includes
- **GOTCHA**: BanterWidgetZOrder = 38 slots between HotbarWidgetZOrder (30) and QuestTrackerWidgetZOrder (35) — wait, 38 > 35. So banter sits above quest tracker. That's correct: a transient speech bubble should render above the persistent tracker. Confirm: HotbarWidget=30, QuestTracker=35, Banter=38, HUD layer above.
- **VALIDATE**: All values match comment descriptions. No naming conflicts with existing constants.

---

### Task 3: Companions/VBanterData.h — data asset (header-only)
- **ACTION**: Create `Valdruun/Source/VGame/Companions/VBanterData.h`
- **IMPLEMENT**:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"        // EVBanterTrigger, EVApprovalTier
#include "VBanterData.generated.h"


/**
 * UVBanterData
 *
 * A UPrimaryDataAsset defining one companion banter line.
 * Create one DataAsset per authored line: DA_Banter_Keth_EnemyKilled_01, etc.
 *
 * ARCHITECTURE
 * ─────────────
 * UVBanterManager holds a TMap<EVBanterTrigger, TArray<UVBanterData*>> registry.
 * On each trigger event it filters by:
 *   1. SpeakerID must be in the active party (VCompanionManager::IsCompanionActive)
 *   2. MinApprovalTier met (VApprovalSystem::IsAtLeastTier)
 *   3. ContextFilter matches the event context (e.g., zone ID) or is NAME_None
 *   4. RequiredQuestFlag met or NAME_None
 *   5. Per-line BanterLineCooldownSeconds not elapsed
 *
 * GDD reference: § 12 — Companion personality; § 11 — Dialogue / voice
 */
UCLASS(BlueprintType)
class VGAME_API UVBanterData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // ── Identity ──────────────────────────────────────────────────────────

    /**
     * Which companion speaks this line.
     * Must match a constant from VCompanionIDs namespace (e.g. VCompanionIDs::Keth).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Identity")
    FName SpeakerID;

    /**
     * The gameplay event that can trigger this line.
     * VBanterManager uses this to build its per-trigger registry.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Identity")
    EVBanterTrigger TriggerEvent = EVBanterTrigger::None;


    // ── Content ───────────────────────────────────────────────────────────

    /**
     * The text shown in the HUD speech bubble.
     * Keep to 1–2 short sentences — banter should feel punchy, not expository.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Content")
    FText BanterText;

    /**
     * Voice line asset ID played via VAudioManager when this line fires.
     * Blueprint resolves to an actual USoundBase via a voice line registry.
     * NAME_None = text-only (no audio, still shows bubble).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Content")
    FName VoiceLineID;


    // ── Gates ─────────────────────────────────────────────────────────────

    /**
     * Minimum approval tier required for this line to fire.
     * Default: Guarded (0) — line is available from the start.
     * Use Open/Trusted/Bond for lines that reveal personal knowledge or trust.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Gates")
    EVApprovalTier MinApprovalTier = EVApprovalTier::Guarded;

    /**
     * Optional context filter — this line only fires when the event context
     * matches this FName. For ZoneEntered events, this is a Zone or Kingdom ID.
     * NAME_None = fires in any context (no filter).
     *
     * Example: ContextFilter = "Rimvael" → only fires when entering Rimvael zones.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Gates")
    FName ContextFilter;

    /**
     * Optional quest flag gate. Line fires only if
     * VQuestManager::GetFlag(RequiredQuestFlag) > 0.
     * NAME_None = no quest flag gate.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Gates")
    FName RequiredQuestFlag;

    /**
     * How long (seconds) before this specific line can fire again.
     * Prevents the same line playing twice in quick succession.
     * Default: BanterLineCooldownSeconds (120s from VGameConstants.h).
     * 0 = no per-line cooldown (uncommon — usually left at default).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Banter|Gates",
              meta = (ClampMin = "0.0"))
    float LineCooldownSeconds = 0.0f;    // 0 = use ValdruunConstants::BanterLineCooldownSeconds
};
```
- **MIRROR**: VBanterData follows UVEnemySkillData pattern (Phase 73): header-only UPrimaryDataAsset, grouped UPROPERTY sections, default values inline
- **IMPORTS**: `CoreMinimal.h`, `Engine/DataAsset.h`, `VTypes.h`
- **GOTCHA**: `LineCooldownSeconds = 0.0f` means "use the global default from VGameConstants". VBanterManager checks: `float cooldown = (Entry->LineCooldownSeconds > 0.f) ? Entry->LineCooldownSeconds : ValdruunConstants::BanterLineCooldownSeconds;`
- **VALIDATE**: No .cpp needed — pure data container. Verify UCLASS(BlueprintType), GENERATED_BODY(), all UPROPERTY macros present.

---

### Task 4: Companions/VBanterManager.h — subsystem header
- **ACTION**: Create `Valdruun/Source/VGame/Companions/VBanterManager.h`
- **IMPLEMENT**:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VBanterData.h"          // UVBanterData, EVBanterTrigger
#include "VTypes.h"               // EVApprovalTier
#include "VBanterManager.generated.h"


// ─────────────────────────────────────────────────────────────────────────────
// Supporting struct
// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVBanterLine
 *
 * Resolved banter data ready for display.
 * Broadcast via OnBanterLineReady so any listener (VBanterWidget,
 * Blueprint VHUD) can display the line without holding a DataAsset ref.
 */
USTRUCT(BlueprintType)
struct FVBanterLine
{
    GENERATED_BODY()

    /** Companion speaking this line. Use to look up portrait. */
    UPROPERTY(BlueprintReadOnly, Category = "Banter")
    FName SpeakerID;

    /** Text shown in the HUD speech bubble. */
    UPROPERTY(BlueprintReadOnly, Category = "Banter")
    FText BanterText;

    /** Voice line ID for Blueprint to route to VAudioManager. NAME_None = no audio. */
    UPROPERTY(BlueprintReadOnly, Category = "Banter")
    FName VoiceLineID;
};


// ─────────────────────────────────────────────────────────────────────────────
// Delegates
// ─────────────────────────────────────────────────────────────────────────────

/** Fired when a banter line has been selected and is ready to display. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBanterLineReady, FVBanterLine, Line);

/** Fired when the active banter line should be cleared from the HUD. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBanterLineDismissed);


// ─────────────────────────────────────────────────────────────────────────────
// UVBanterManager
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVBanterManager
 *
 * A UGameInstanceSubsystem that drives companion banter during combat
 * and world exploration. Binds to VGameEventDispatcher delegates and
 * selects eligible lines from registered UVBanterData assets.
 *
 * SELECTION PIPELINE (per trigger)
 * ──────────────────────────────────
 * 1. GetEligibleLines(Trigger, ContextID):
 *      — SpeakerID must be in active party (VCompanionManager::IsCompanionActive)
 *      — MinApprovalTier met (VApprovalSystem::IsAtLeastTier)
 *      — ContextFilter matches event context or is NAME_None
 *      — RequiredQuestFlag met or NAME_None
 *      — Per-line cooldown not elapsed
 * 2. Per-companion cooldown: speaker not spoken within BanterPerCompanionCooldownSeconds
 * 3. Global cooldown: no line fired within BanterGlobalCooldownSeconds (or BanterCombatCooldownSeconds in combat)
 * 4. Among eligible, pick the companion with the oldest last-spoke time (most stale)
 * 5. Among that companion's eligible lines, pick a random one
 * 6. Fire OnBanterLineReady or enqueue (if bBanterActive and queue not full)
 *
 * COMBAT vs EXPLORATION COOLDOWNS
 * ─────────────────────────────────
 * IsInCombat() (reads VGameFlowManager) controls which cooldown applies:
 *   combat  → BanterCombatCooldownSeconds (8s)
 *   explore → BanterGlobalCooldownSeconds (12s)
 * Per-companion and per-line cooldowns are the same regardless of mode.
 *
 * GDD reference: § 12 — Companion personality; § 11 — Voice / audio
 */
UCLASS()
class VGAME_API UVBanterManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ── Lifecycle ─────────────────────────────────────────────────────────

    /**
     * Registers all AllBanterData entries and binds to VGameEventDispatcher.
     * Blueprint subclass must set AllBanterData in class defaults before this fires.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Removes all delegate bindings. Clears active banter state.
     */
    virtual void Deinitialize() override;


    // ── Data Registration ─────────────────────────────────────────────────

    /**
     * All banter line DataAssets for the game.
     * Set this array in BP_VBanterManager class defaults.
     * Each entry is indexed by TriggerEvent at Initialize().
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Setup")
    TArray<TObjectPtr<UVBanterData>> AllBanterData;

    /**
     * Register a single banter entry.
     * Called automatically for all AllBanterData entries at Initialize().
     * No-op if Entry is null or TriggerEvent == None.
     *
     * @param Entry  The banter line to register.
     */
    UFUNCTION(BlueprintCallable, Category = "Banter")
    void RegisterBanterData(UVBanterData* Entry);


    // ── API ───────────────────────────────────────────────────────────────

    /**
     * Manually trigger a banter event (for Blueprint-driven moments not
     * covered by VGameEventDispatcher, e.g., specific cutscene beats).
     * Respects all cooldown and gate rules.
     *
     * @param Trigger    Which banter trigger to fire.
     * @param ContextID  Optional context (zone ID, kingdom ID, etc.). NAME_None = no filter.
     */
    UFUNCTION(BlueprintCallable, Category = "Banter")
    void TriggerBanter(EVBanterTrigger Trigger, FName ContextID = NAME_None);

    /**
     * Dismiss the currently active banter line (called when the widget's
     * auto-dismiss fires or the player presses skip).
     * Dequeues the next pending line if any.
     */
    UFUNCTION(BlueprintCallable, Category = "Banter")
    void DismissBanter();

    /** True while a banter line is being displayed. */
    UFUNCTION(BlueprintPure, Category = "Banter")
    bool IsBanterActive() const { return bBanterActive; }


    // ── Delegates ─────────────────────────────────────────────────────────

    /**
     * Broadcast when a banter line is ready to display.
     * VBanterWidget binds this in NativeConstruct.
     * VHUD Blueprint can also bind this to create/show the widget.
     */
    UPROPERTY(BlueprintAssignable, Category = "Banter")
    FOnBanterLineReady OnBanterLineReady;

    /**
     * Broadcast when the active banter line should be dismissed.
     * VBanterWidget binds this to hide/animate out.
     */
    UPROPERTY(BlueprintAssignable, Category = "Banter")
    FOnBanterLineDismissed OnBanterLineDismissed;


private:

    // ── VGameEventDispatcher Handlers ─────────────────────────────────────
    // All require UFUNCTION() for UE5 dynamic delegate reflection.

    UFUNCTION() void HandleCharacterDied(FName CharacterID, bool bIsPartyMember);
    UFUNCTION() void HandleEnemyStaggered_Burst(FName CharacterID);    // OnBurstPhaseStarted
    UFUNCTION() void HandleCombatEnded(bool bVictory, int32 Gold, int32 XP);
    UFUNCTION() void HandleZoneTransitioned(FName NewZoneID, FName PrevZoneID);
    UFUNCTION() void HandleAnchorDestroyed(FName AnchorID);
    UFUNCTION() void HandleNullriftLevelChanged(FName ZoneID, float NewLevel);
    UFUNCTION() void HandleChapterAnnounced(int32 ChapterIndex);
    UFUNCTION() void HandleLevelUp(FName CharacterID, int32 NewLevel);


    // ── Selection Pipeline ────────────────────────────────────────────────

    /**
     * Returns all registered lines for Trigger that pass all gates:
     * party membership, approval, context filter, quest flag, per-line cooldown.
     */
    TArray<UVBanterData*> GetEligibleLines(EVBanterTrigger Trigger, FName ContextID) const;

    /**
     * Among eligible lines, selects the best speaker (oldest last-banter time)
     * then picks a random line from that speaker's eligible set.
     * Returns nullptr if no eligible line exists.
     */
    UVBanterData* SelectBanterLine(const TArray<UVBanterData*>& EligibleLines) const;

    /**
     * Check whether the global cooldown has elapsed for the current context
     * (combat vs. exploration).
     */
    bool IsGlobalCooldownElapsed() const;

    /**
     * Check whether the per-companion cooldown has elapsed for CompanionID.
     */
    bool IsCompanionCooldownElapsed(FName CompanionID) const;

    /**
     * Check whether the per-line cooldown has elapsed for this entry.
     * Uses Entry->LineCooldownSeconds if > 0, else ValdruunConstants::BanterLineCooldownSeconds.
     */
    bool IsLineCooldownElapsed(const UVBanterData* Entry) const;

    /**
     * Record that CompanionID spoke BanterID right now.
     * Updates GlobalLastBanterTime, CompanionLastBanterTime, and LineLastPlayedTime.
     */
    void RecordBanterFired(FName CompanionID, FName BanterID);

    /**
     * Fire or enqueue a resolved banter line.
     * If bBanterActive == false: fires immediately (broadcasts OnBanterLineReady).
     * If bBanterActive == true and queue < BanterQueueMaxDepth: enqueues.
     * Otherwise: discards (queue full).
     */
    void FireOrEnqueue(UVBanterData* Entry);

    /**
     * Broadcast OnBanterLineReady and set bBanterActive = true.
     * Called by FireOrEnqueue() and DismissBanter() (for queued lines).
     */
    void BroadcastLine(UVBanterData* Entry);

    /** Get current world time in seconds. Safe from a GameInstanceSubsystem. */
    double GetCurrentTime() const;

    /** Returns true if the game is currently in combat (reads VGameFlowManager). */
    bool IsInCombat() const;


    // ── State ─────────────────────────────────────────────────────────────

    /** Registry: trigger → all registered lines for that trigger. */
    TMap<EVBanterTrigger, TArray<TObjectPtr<UVBanterData>>> BanterRegistry;

    /** World time (seconds) when the last banter line fired. */
    double GlobalLastBanterTime = 0.0;

    /** Per-companion: world time when they last spoke. */
    TMap<FName, double> CompanionLastBanterTime;

    /** Per-line: world time when each entry last fired (keyed by DataAsset GetPrimaryAssetId). */
    TMap<FName, double> LineLastPlayedTime;

    /** Queue for lines that arrived while another line was displaying. */
    TArray<TObjectPtr<UVBanterData>> BanterQueue;

    /** True while a banter line is being displayed. */
    bool bBanterActive = false;
};
```
- **MIRROR**: VTacticalAdvisorSystem.h pattern (FVCompanionRecommendation USTRUCT before the class, private delegate handlers with UFUNCTION(), private helpers)
- **IMPORTS**: `CoreMinimal.h`, `Subsystems/GameInstanceSubsystem.h`, `VBanterData.h`, `VTypes.h`
- **GOTCHA**: `GetCurrentTime()` must use `GetGameInstance()->GetWorld()->GetTimeSeconds()` — `UGameInstanceSubsystem` does NOT expose `GetWorld()` directly. Fallback to `FPlatformTime::Seconds()` if world is null.
- **VALIDATE**: All 8 UFUNCTION() handlers declared. FVBanterLine struct has USTRUCT/GENERATED_BODY(). OnBanterLineReady uses `FVBanterLine` by value (not pointer — structs in dynamic delegates must be value types).

---

### Task 5: Companions/VBanterManager.cpp — subsystem implementation
- **ACTION**: Create `Valdruun/Source/VGame/Companions/VBanterManager.cpp`
- **IMPLEMENT**:

```cpp
// VBanterManager.cpp

#include "VBanterManager.h"
#include "Core/VGameEventDispatcher.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VApprovalSystem.h"
#include "Quests/VQuestManager.h"
#include "VGameFlowManager.h"
#include "Kismet/GameplayStatics.h"

// ── Lifecycle ──────────────────────────────────────────────────────────────

void UVBanterManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Register all preset banter lines from the data array (set in BP class defaults).
    for (UVBanterData* Entry : AllBanterData)
    {
        RegisterBanterData(Entry);
    }

    // Bind to VGameEventDispatcher for automatic banter triggers.
    UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
    if (!Dispatcher)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBanterManager::Initialize — VGameEventDispatcher not found. Banter will not auto-trigger."));
        return;
    }

    Dispatcher->OnCharacterDied.AddDynamic(this,   &UVBanterManager::HandleCharacterDied);
    Dispatcher->OnBurstPhaseStarted.AddDynamic(this, &UVBanterManager::HandleEnemyStaggered_Burst);
    Dispatcher->OnCombatEnded.AddDynamic(this,     &UVBanterManager::HandleCombatEnded);
    Dispatcher->OnZoneTransitioned.AddDynamic(this, &UVBanterManager::HandleZoneTransitioned);
    Dispatcher->OnAnchorDestroyed.AddDynamic(this,  &UVBanterManager::HandleAnchorDestroyed);
    Dispatcher->OnNullriftLevelChanged.AddDynamic(this, &UVBanterManager::HandleNullriftLevelChanged);
    Dispatcher->OnChapterAnnounced.AddDynamic(this, &UVBanterManager::HandleChapterAnnounced);
    Dispatcher->OnLevelUp.AddDynamic(this,          &UVBanterManager::HandleLevelUp);
}

void UVBanterManager::Deinitialize()
{
    bBanterActive = false;
    BanterQueue.Empty();

    // Unbind all delegates to avoid dangling callbacks.
    UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>();
    if (Dispatcher)
    {
        Dispatcher->OnCharacterDied.RemoveDynamic(this,     &UVBanterManager::HandleCharacterDied);
        Dispatcher->OnBurstPhaseStarted.RemoveDynamic(this, &UVBanterManager::HandleEnemyStaggered_Burst);
        Dispatcher->OnCombatEnded.RemoveDynamic(this,       &UVBanterManager::HandleCombatEnded);
        Dispatcher->OnZoneTransitioned.RemoveDynamic(this,  &UVBanterManager::HandleZoneTransitioned);
        Dispatcher->OnAnchorDestroyed.RemoveDynamic(this,   &UVBanterManager::HandleAnchorDestroyed);
        Dispatcher->OnNullriftLevelChanged.RemoveDynamic(this, &UVBanterManager::HandleNullriftLevelChanged);
        Dispatcher->OnChapterAnnounced.RemoveDynamic(this,  &UVBanterManager::HandleChapterAnnounced);
        Dispatcher->OnLevelUp.RemoveDynamic(this,           &UVBanterManager::HandleLevelUp);
    }

    Super::Deinitialize();
}


// ── Data Registration ──────────────────────────────────────────────────────

void UVBanterManager::RegisterBanterData(UVBanterData* Entry)
{
    if (!Entry || Entry->TriggerEvent == EVBanterTrigger::None || Entry->SpeakerID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBanterManager::RegisterBanterData — null entry, None trigger, or empty SpeakerID. Skipped."));
        return;
    }

    BanterRegistry.FindOrAdd(Entry->TriggerEvent).AddUnique(Entry);
}


// ── API ────────────────────────────────────────────────────────────────────

void UVBanterManager::TriggerBanter(EVBanterTrigger Trigger, FName ContextID)
{
    if (Trigger == EVBanterTrigger::None)
    {
        return;
    }

    // Global cooldown gate.
    if (!IsGlobalCooldownElapsed())
    {
        return;
    }

    TArray<UVBanterData*> Eligible = GetEligibleLines(Trigger, ContextID);
    if (Eligible.IsEmpty())
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VBanterManager::TriggerBanter — no eligible lines for trigger %d, context '%s'."),
            static_cast<int32>(Trigger), *ContextID.ToString());
        return;
    }

    UVBanterData* Selected = SelectBanterLine(Eligible);
    if (!Selected)
    {
        return;
    }

    RecordBanterFired(Selected->SpeakerID, Selected->GetPrimaryAssetId().PrimaryAssetName);
    FireOrEnqueue(Selected);
}

void UVBanterManager::DismissBanter()
{
    bBanterActive = false;
    OnBanterLineDismissed.Broadcast();

    // Dequeue next pending line if any.
    if (!BanterQueue.IsEmpty())
    {
        UVBanterData* Next = BanterQueue[0];
        BanterQueue.RemoveAt(0);
        if (Next)
        {
            BroadcastLine(Next);
        }
    }
}


// ── VGameEventDispatcher Handlers ──────────────────────────────────────────

void UVBanterManager::HandleCharacterDied(FName CharacterID, bool bIsPartyMember)
{
    const EVBanterTrigger Trigger = bIsPartyMember
        ? EVBanterTrigger::AllyDowned
        : EVBanterTrigger::EnemyKilled;

    TriggerBanter(Trigger, NAME_None);
}

void UVBanterManager::HandleEnemyStaggered_Burst(FName CharacterID)
{
    // OnBurstPhaseStarted fires with the character who entered Burst Phase.
    TriggerBanter(EVBanterTrigger::BurstActivated, NAME_None);
}

void UVBanterManager::HandleCombatEnded(bool bVictory, int32 Gold, int32 XP)
{
    if (bVictory)
    {
        TriggerBanter(EVBanterTrigger::CombatVictory, NAME_None);
    }
    // Defeat is handled by VGameOverWidget — no banter on wipe.
}

void UVBanterManager::HandleZoneTransitioned(FName NewZoneID, FName PrevZoneID)
{
    // Pass the new zone as context so zone-specific and kingdom-specific
    // lines can filter correctly.
    TriggerBanter(EVBanterTrigger::ZoneEntered, NewZoneID);
}

void UVBanterManager::HandleAnchorDestroyed(FName AnchorID)
{
    TriggerBanter(EVBanterTrigger::AnchorDestroyed, AnchorID);
}

void UVBanterManager::HandleNullriftLevelChanged(FName ZoneID, float NewLevel)
{
    // Only fire at the 50% corruption threshold — not on every tick.
    // A debounce: once above 0.5 the event fires repeatedly as zone level
    // fluctuates. Only trigger banter when crossing the threshold for the
    // first time per session. Track fired zones in a local TSet.
    static TSet<FName> WarnedZones;
    if (NewLevel >= 0.5f && !WarnedZones.Contains(ZoneID))
    {
        WarnedZones.Add(ZoneID);
        TriggerBanter(EVBanterTrigger::NullriftWarning, ZoneID);
    }
    else if (NewLevel < 0.5f)
    {
        WarnedZones.Remove(ZoneID);  // Allow re-warning if corruption is cleared and rises again.
    }
}

void UVBanterManager::HandleChapterAnnounced(int32 ChapterIndex)
{
    // Convert chapter index to context name (e.g., "Chapter_3") for
    // chapter-specific banter lines.
    const FName ChapterContext = FName(*FString::Printf(TEXT("Chapter_%d"), ChapterIndex));
    TriggerBanter(EVBanterTrigger::ChapterAnnounced, ChapterContext);
}

void UVBanterManager::HandleLevelUp(FName CharacterID, int32 NewLevel)
{
    // Only fire for the protagonist's level up — companions get XP silently.
    // VGameEventDispatcher::OnLevelUp broadcasts protagonist CharacterName.
    // Check: the protagonist's pawn is the player controller's pawn.
    APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(GetGameInstance()->GetWorld());
    if (!PC) return;

    APawn* Pawn = PC->GetPawn();
    if (!Pawn) return;

    // Use actor name comparison — protagonist is always the player pawn.
    TriggerBanter(EVBanterTrigger::LevelUp, NAME_None);
}


// ── Selection Pipeline ─────────────────────────────────────────────────────

TArray<UVBanterData*> UVBanterManager::GetEligibleLines(
    EVBanterTrigger Trigger, FName ContextID) const
{
    const TArray<TObjectPtr<UVBanterData>>* Lines = BanterRegistry.Find(Trigger);
    if (!Lines || Lines->IsEmpty())
    {
        return {};
    }

    UVCompanionManager* CompManager = GetGameInstance()->GetSubsystem<UVCompanionManager>();
    UVApprovalSystem* ApprovalSys   = GetGameInstance()->GetSubsystem<UVApprovalSystem>();
    UVQuestManager*   QuestManager  = GetGameInstance()->GetSubsystem<UVQuestManager>();

    if (!CompManager || !ApprovalSys)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VBanterManager::GetEligibleLines — CompanionManager or ApprovalSystem not found."));
        return {};
    }

    TArray<UVBanterData*> Eligible;

    for (const TObjectPtr<UVBanterData>& EntryPtr : *Lines)
    {
        UVBanterData* Entry = EntryPtr.Get();
        if (!Entry) continue;

        // 1. Speaker must be in the active party.
        if (!CompManager->IsCompanionActive(Entry->SpeakerID)) continue;

        // 2. Approval tier gate.
        if (!ApprovalSys->IsAtLeastTier(Entry->SpeakerID, Entry->MinApprovalTier)) continue;

        // 3. Context filter (zone ID, kingdom ID, chapter context, etc.).
        if (!Entry->ContextFilter.IsNone() && Entry->ContextFilter != ContextID) continue;

        // 4. Quest flag gate.
        if (!Entry->RequiredQuestFlag.IsNone() && QuestManager)
        {
            if (QuestManager->GetFlag(Entry->RequiredQuestFlag) <= 0) continue;
        }

        // 5. Per-line cooldown.
        if (!IsLineCooldownElapsed(Entry)) continue;

        // 6. Per-companion cooldown.
        if (!IsCompanionCooldownElapsed(Entry->SpeakerID)) continue;

        Eligible.Add(Entry);
    }

    return Eligible;
}

UVBanterData* UVBanterManager::SelectBanterLine(
    const TArray<UVBanterData*>& EligibleLines) const
{
    if (EligibleLines.IsEmpty()) return nullptr;

    // Group lines by speaker. Pick the speaker with the most stale last-banter time
    // (longest since they last spoke). This ensures variety across companions.
    TMap<FName, TArray<UVBanterData*>> BySpeaker;
    for (UVBanterData* Entry : EligibleLines)
    {
        BySpeaker.FindOrAdd(Entry->SpeakerID).Add(Entry);
    }

    FName BestSpeaker;
    double OldestTime = TNumericLimits<double>::Max();

    for (const auto& Pair : BySpeaker)
    {
        const double* LastTime = CompanionLastBanterTime.Find(Pair.Key);
        const double SpeakerTime = LastTime ? *LastTime : 0.0;
        if (SpeakerTime < OldestTime)
        {
            OldestTime   = SpeakerTime;
            BestSpeaker  = Pair.Key;
        }
    }

    // From the selected speaker's eligible lines, pick at random.
    const TArray<UVBanterData*>& SpeakerLines = BySpeaker[BestSpeaker];
    const int32 Index = FMath::RandRange(0, SpeakerLines.Num() - 1);
    return SpeakerLines[Index];
}


// ── Cooldown Helpers ───────────────────────────────────────────────────────

bool UVBanterManager::IsGlobalCooldownElapsed() const
{
    const double Now = GetCurrentTime();
    const float Cooldown = IsInCombat()
        ? ValdruunConstants::BanterCombatCooldownSeconds
        : ValdruunConstants::BanterGlobalCooldownSeconds;
    return (Now - GlobalLastBanterTime) >= static_cast<double>(Cooldown);
}

bool UVBanterManager::IsCompanionCooldownElapsed(FName CompanionID) const
{
    const double* LastTime = CompanionLastBanterTime.Find(CompanionID);
    if (!LastTime) return true;  // Never spoken — always eligible.
    return (GetCurrentTime() - *LastTime) >= ValdruunConstants::BanterPerCompanionCooldownSeconds;
}

bool UVBanterManager::IsLineCooldownElapsed(const UVBanterData* Entry) const
{
    if (!Entry) return false;
    const FName LineID = Entry->GetPrimaryAssetId().PrimaryAssetName;
    const double* LastTime = LineLastPlayedTime.Find(LineID);
    if (!LastTime) return true;  // Never played — always eligible.
    const float Cooldown = (Entry->LineCooldownSeconds > 0.f)
        ? Entry->LineCooldownSeconds
        : ValdruunConstants::BanterLineCooldownSeconds;
    return (GetCurrentTime() - *LastTime) >= static_cast<double>(Cooldown);
}

void UVBanterManager::RecordBanterFired(FName CompanionID, FName BanterID)
{
    const double Now = GetCurrentTime();
    GlobalLastBanterTime = Now;
    CompanionLastBanterTime.Add(CompanionID, Now);
    if (!BanterID.IsNone())
    {
        LineLastPlayedTime.Add(BanterID, Now);
    }
}


// ── Fire / Enqueue ─────────────────────────────────────────────────────────

void UVBanterManager::FireOrEnqueue(UVBanterData* Entry)
{
    if (!Entry) return;

    if (!bBanterActive)
    {
        BroadcastLine(Entry);
        return;
    }

    // Queue if space available; discard otherwise.
    if (BanterQueue.Num() < ValdruunConstants::BanterQueueMaxDepth)
    {
        BanterQueue.Add(Entry);
    }
    else
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VBanterManager::FireOrEnqueue — queue full (%d), discarding line for '%s'."),
            BanterQueue.Num(), *Entry->SpeakerID.ToString());
    }
}

void UVBanterManager::BroadcastLine(UVBanterData* Entry)
{
    if (!Entry) return;

    bBanterActive = true;

    FVBanterLine Line;
    Line.SpeakerID   = Entry->SpeakerID;
    Line.BanterText  = Entry->BanterText;
    Line.VoiceLineID = Entry->VoiceLineID;

    OnBanterLineReady.Broadcast(Line);
}


// ── Utility ────────────────────────────────────────────────────────────────

double UVBanterManager::GetCurrentTime() const
{
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UWorld* World = GI->GetWorld())
        {
            return static_cast<double>(World->GetTimeSeconds());
        }
    }
    return FPlatformTime::Seconds();
}

bool UVBanterManager::IsInCombat() const
{
    // VGameFlowManager stores the current flow state.
    // Avoids introducing a direct combat system dependency.
    UVGameFlowManager* FlowManager = Cast<UVGameFlowManager>(
        UGameplayStatics::GetGameMode(GetGameInstance()->GetWorld()));
    if (FlowManager)
    {
        return FlowManager->GetCurrentFlowState() == EVGameFlowState::Combat;
    }
    return false;
}
```
- **MIRROR**: VTutorialManager.cpp (Phase 62) — Initialize binds delegates, Deinitialize removes them, registry TMap pattern, selection with gate checks
- **IMPORTS**: `VBanterManager.h`, `Core/VGameEventDispatcher.h`, `Companions/VCompanionManager.h`, `Companions/VApprovalSystem.h`, `Quests/VQuestManager.h`, `VGameFlowManager.h`, `Kismet/GameplayStatics.h`
- **GOTCHA**: `static TSet<FName> WarnedZones` in `HandleNullriftLevelChanged` uses a function-local static. This is fine for a subsystem (singleton lifetime), but must be reset in `Deinitialize()` or when a new game begins. Add `WarnedZones.Empty()` to Deinitialize if needed. Actually because it's a local static this is tricky — consider making it a member instead. **Use a UPROPERTY TSet<FName> NullriftWarnedZones member instead of a local static for save-game correctness.**
- **GOTCHA**: `GetGameInstance()->GetWorld()` may return null during subsystem Initialize if called too early. The handlers won't fire until gameplay starts, so this is safe at bind time; `GetCurrentTime()` has a null fallback.
- **GOTCHA**: `VQuestManager::GetFlag(FName)` — verify this method exists on VQuestManager from Phase 6. If not, the quest flag gate should be guarded with a null check and a `Warning` log rather than a compile error.
- **VALIDATE**: All 8 UFUNCTION handlers implemented. `BanterRegistry.FindOrAdd()` pattern used. DismissBanter dequeues correctly (removes index 0, not pop from back).

---

### Task 6: UI/VBanterWidget.h — widget header
- **ACTION**: Create `Valdruun/Source/VGame/UI/VBanterWidget.h`
- **IMPLEMENT**:
```cpp
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Companions/VBanterManager.h"   // FVBanterLine, FOnBanterLineReady
#include "VBanterWidget.generated.h"


/**
 * UVBanterWidget
 *
 * Abstract HUD speech bubble that displays a companion banter line.
 * Shown by VHUD or bound directly to UVBanterManager::OnBanterLineReady.
 *
 * ARCHITECTURE
 * ─────────────
 * C++ handles:
 *   - Binding to VBanterManager delegates in NativeConstruct / NativeDestruct
 *   - Auto-dismiss timer via NativeTick (Tick disabled when not showing)
 *   - Forwarding the resolved FVBanterLine to Blueprint via OnBanterLineShown BIE
 *
 * Blueprint handles:
 *   - Companion portrait lookup (via VCompanionManager::GetCompanionDisplayData)
 *   - Voice line playback (OnVoiceLineRequested → VAudioManager)
 *   - Show/hide animations
 *
 * ZOrder: BanterWidgetZOrder (38) — above hotbar (30), below HUD layer (45).
 *
 * GDD reference: § 12 — Companion personality
 */
UCLASS(Abstract)
class VGAME_API UVBanterWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ── Lifecycle ──────────────────────────────────────────────────────────

    /** Binds to VBanterManager::OnBanterLineReady and OnBanterLineDismissed. */
    virtual void NativeConstruct() override;

    /** Removes delegate bindings before widget is garbage collected. */
    virtual void NativeDestruct() override;

    /** Auto-dismiss tick — only runs while bIsShowing. */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ── API ────────────────────────────────────────────────────────────────

    /**
     * Returns true while a banter line is being displayed.
     * VHUD Blueprint can check this before creating a new widget instance.
     */
    UFUNCTION(BlueprintPure, Category = "Banter")
    bool IsBanterShowing() const { return bIsShowing; }

    /**
     * Returns elapsed display time normalized to [0, 1].
     * Blueprint can bind this to a progress bar for the auto-dismiss indicator.
     * Returns 1.0 when not showing.
     */
    UFUNCTION(BlueprintPure, Category = "Banter")
    float GetDisplayProgress() const;


    // ── BlueprintImplementableEvents ───────────────────────────────────────

    /**
     * Fired when a new banter line should be shown.
     * Blueprint sets portrait, text, and plays show animation.
     *
     * @param Line        The resolved banter line (speaker ID, text, voice ID).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Banter")
    void OnBanterLineShown(const FVBanterLine& Line);

    /**
     * Fired when the active banter line should be hidden.
     * Blueprint plays the hide animation, then calls RemoveFromParent()
     * or hides the widget.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Banter")
    void OnBanterLineCleared();

    /**
     * Fired when a voice line should play.
     * Blueprint routes VoiceLineID to VAudioManager::PlayVoiceLine() or equivalent.
     * NAME_None = no voice line; Blueprint should no-op.
     *
     * @param VoiceLineID  The voice asset to play.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Banter")
    void OnVoiceLineRequested(FName VoiceLineID);


private:

    // ── Delegate Handlers ─────────────────────────────────────────────────

    /** Bound to VBanterManager::OnBanterLineReady. Requires UFUNCTION(). */
    UFUNCTION()
    void HandleBanterLineReady(FVBanterLine Line);

    /** Bound to VBanterManager::OnBanterLineDismissed. Requires UFUNCTION(). */
    UFUNCTION()
    void HandleBanterLineDismissed();


    // ── State ─────────────────────────────────────────────────────────────

    /** True while a banter line is on screen. Gates NativeTick work. */
    bool bIsShowing = false;

    /** Elapsed seconds since the current line was shown. */
    float ElapsedDisplayTime = 0.0f;
};
```
- **MIRROR**: VTutorialWidget.h (Phase 62) — NativeTick only runs while showing, BlueprintImplementableEvents for content, UFUNCTION() on private callbacks
- **IMPORTS**: `CoreMinimal.h`, `Blueprint/UserWidget.h`, `Companions/VBanterManager.h`
- **GOTCHA**: Including `VBanterManager.h` pulls in `FVBanterLine` and the delegate type — no forward declaration needed because the BIE parameter is `const FVBanterLine&` which requires the complete type.
- **VALIDATE**: UCLASS(Abstract), NativeTick declared, both UFUNCTION() handlers declared.

---

### Task 7: UI/VBanterWidget.cpp — widget implementation
- **ACTION**: Create `Valdruun/Source/VGame/UI/VBanterWidget.cpp`
- **IMPLEMENT**:
```cpp
// VBanterWidget.cpp

#include "VBanterWidget.h"
#include "Companions/VBanterManager.h"
#include "Kismet/GameplayStatics.h"


// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVBanterWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Tick is disabled by default — we enable it only while showing a line.
    SetTickableWhenPaused(false);

    UVBanterManager* BanterMgr = GetGameInstance()->GetSubsystem<UVBanterManager>();
    if (BanterMgr)
    {
        BanterMgr->OnBanterLineReady.AddDynamic(this,    &UVBanterWidget::HandleBanterLineReady);
        BanterMgr->OnBanterLineDismissed.AddDynamic(this, &UVBanterWidget::HandleBanterLineDismissed);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVBanterWidget::NativeConstruct — VBanterManager not found. Widget will not receive banter events."));
    }
}

void UVBanterWidget::NativeDestruct()
{
    UVBanterManager* BanterMgr = GetGameInstance()->GetSubsystem<UVBanterManager>();
    if (BanterMgr)
    {
        BanterMgr->OnBanterLineReady.RemoveDynamic(this,     &UVBanterWidget::HandleBanterLineReady);
        BanterMgr->OnBanterLineDismissed.RemoveDynamic(this, &UVBanterWidget::HandleBanterLineDismissed);
    }

    Super::NativeDestruct();
}

void UVBanterWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // NativeTick is enabled only while bIsShowing — see HandleBanterLineReady.
    if (!bIsShowing) return;

    ElapsedDisplayTime += InDeltaTime;

    if (ElapsedDisplayTime >= ValdruunConstants::BanterDisplaySeconds)
    {
        // Auto-dismiss: notify VBanterManager which will broadcast OnBanterLineDismissed.
        UVBanterManager* BanterMgr = GetGameInstance()->GetSubsystem<UVBanterManager>();
        if (BanterMgr)
        {
            BanterMgr->DismissBanter();
        }
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

float UVBanterWidget::GetDisplayProgress() const
{
    if (!bIsShowing) return 1.0f;
    return FMath::Clamp(
        ElapsedDisplayTime / ValdruunConstants::BanterDisplaySeconds, 0.0f, 1.0f);
}


// ─────────────────────────────────────────────────────────────────────────────
// Delegate Handlers
// ─────────────────────────────────────────────────────────────────────────────

void UVBanterWidget::HandleBanterLineReady(FVBanterLine Line)
{
    bIsShowing        = true;
    ElapsedDisplayTime = 0.0f;

    // Enable NativeTick for auto-dismiss tracking.
    SetCanTick(true);

    // Fire BIEs so Blueprint can render and animate.
    OnBanterLineShown(Line);

    if (!Line.VoiceLineID.IsNone())
    {
        OnVoiceLineRequested(Line.VoiceLineID);
    }
}

void UVBanterWidget::HandleBanterLineDismissed()
{
    bIsShowing         = false;
    ElapsedDisplayTime = 0.0f;

    // Disable tick when not showing — zero overhead at rest.
    SetCanTick(false);

    OnBanterLineCleared();
}
```
- **MIRROR**: VTutorialWidget.cpp (Phase 62) — SetCanTick(true/false) pattern, NativeTick check, delegate lifecycle
- **IMPORTS**: `VBanterWidget.h`, `Companions/VBanterManager.h`, `Kismet/GameplayStatics.h`
- **GOTCHA**: `SetCanTick(bool)` is `UUserWidget`'s method. In UE5 it's `SetTickableWhenPaused(false)` + the base `SetCanEverTick(bool)`. Verify: `UUserWidget` exposes `SetCanTick` or use `PrimaryComponentTick.bCanEverTick` approach. Use `TSharedPtr<FSlateThrottleManager>` or simply override `GetDesiredTickFrequency()` returning `EWidgetTickFrequency::Never` when not showing. **Alternative (safe UE5 pattern): just check `if (!bIsShowing) return;` at the top of NativeTick** — simpler and avoids the SetCanTick API uncertainty.
- **GOTCHA**: `DismissBanter()` is called from NativeTick — this broadcasts `OnBanterLineDismissed` which calls `HandleBanterLineDismissed` on this same widget. This is a same-frame re-entrant call but it only sets state (bIsShowing=false), doesn't fire the tick again. Safe.
- **VALIDATE**: `GetDisplayProgress()` returns 1.0 when not showing. `HandleBanterLineReady` resets ElapsedDisplayTime to 0 (not additive).

---

## Testing Strategy

### Unit Tests
N/A — UE5 gameplay module; UBT compile is the validation gate.

### Edge Cases Checklist
- [ ] **No companions in party**: `GetEligibleLines()` returns empty → no banter, no error
- [ ] **All companions below approval tier**: filtered out, no banter
- [ ] **Context filter mismatch**: zone-specific line doesn't fire in wrong zone
- [ ] **Global cooldown active**: `TriggerBanter()` returns early silently
- [ ] **Queue full**: line 3+ discarded with Verbose log
- [ ] **Null BanterData in AllBanterData**: `RegisterBanterData()` skips with Warning
- [ ] **NullriftLevel oscillates around 0.5**: `WarnedZones` prevents repeat fire; clears on drop below 0.5
- [ ] **DismissBanter called while queue empty**: no crash, bBanterActive = false
- [ ] **Widget NativeDestruct before DismissBanter**: delegate removed, no dangling callback
- [ ] **LineCooldownSeconds = 0**: uses global `BanterLineCooldownSeconds` constant
- [ ] **HandleLevelUp fires for companion XP grant**: Only fires for player pawn; companions should NOT trigger LevelUp banter (VGameEventDispatcher::OnLevelUp passes the character's name — implement a protagonist name check or use VBlueprintQueryLibrary::GetProtagonistName for comparison)

---

## Validation Commands

### Static Analysis
```bash
# No UBT available in CLI — static validation is clangd only.
# All CoreMinimal.h / USTRUCT "unknown type" diagnostics are pre-existing UE5 false positives.
# Look for: missing UFUNCTION(), wrong parameter types on AddDynamic callbacks,
#           missing GENERATED_BODY(), misspelled delegate names.
```

### Build
```bash
# Requires Unreal Editor UBT. Verify no logical/API errors before handing to Brenden.
# Run: UnrealEditor.exe project.uproject -build -module VGame
```
EXPECT: Zero new errors beyond pre-existing clangd false positives.

### Manual Validation
- [ ] Create BP_VBanterManager child class in UE5 editor
- [ ] Assign AllBanterData array with test entries in BP_VBanterManager defaults
- [ ] Create BP_VBanterWidget child class; implement OnBanterLineShown to set a TextBlock
- [ ] Add BP_VBanterWidget to VHUD at ZOrder 38
- [ ] In PIE: kill an enemy → confirm speech bubble appears for 3.5s
- [ ] Confirm global cooldown: second kill within 8s does not fire
- [ ] Enter a new zone → confirm ZoneEntered banter fires with correct companion
- [ ] Verify unapproved companions do not speak (set approval below gate in test)

---

## Acceptance Criteria
- [ ] All 7 tasks completed
- [ ] EVBanterTrigger enum in VTypes.h with 11 values
- [ ] VGameConstants.h has all 7 banter constants
- [ ] VBanterData.h compiles — UPrimaryDataAsset, all UPROPERTY fields
- [ ] VBanterManager binds/unbinds 8 delegates; selection pipeline filters all 6 gates
- [ ] VBanterWidget NativeTick only processes when bIsShowing
- [ ] No crashes on empty party, empty registry, null entries
- [ ] `WarnedZones` is a member variable (not local static) — must be listed in header

## Completion Checklist
- [ ] All UFUNCTION() macros on delegate callback methods
- [ ] All USTRUCT types have GENERATED_BODY()
- [ ] All new classes in `Valdruun/Source/VGame/` (not the outer Source/ directory)
- [ ] No magic numbers — all timing values from ValdruunConstants namespace
- [ ] Every function has a comment explaining what it does and why
- [ ] NullriftWarnedZones is a UPROPERTY TSet<FName> member, not a local static
- [ ] docs/claude-phases.md updated with Phase 74 notes
- [ ] CLAUDE.md updated: build status + DO NOT RECREATE list
- [ ] README.md updated: Phase 74 row ✅, file/line counts

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VQuestManager::GetFlag() missing | Low | Medium | Guard with null check + Warning log; gate will pass (no block) |
| HandleLevelUp fires for companions | Medium | Low | Compare CharacterID to protagonist pawn name; only protagonist triggers LevelUp banter |
| NullriftLevelChanged fires too frequently | Medium | Medium | WarnedZones TSet debounce prevents repeat fire per zone per session |
| SetCanTick UUserWidget API uncertainty | Low | Low | Use `if (!bIsShowing) return;` guard at top of NativeTick — simpler, no API risk |
| VGameFlowManager::GetCurrentFlowState() wrong cast | Low | Medium | If GetGameMode cast fails, IsInCombat() returns false (uses exploration cooldown) — safe fallback |

## Notes
- **VBanterManager is the only new subsystem** — VBanterData and VBanterWidget are supporting types
- **NullriftWarnedZones must be a member** (not local static) so it can be cleared in Deinitialize() and on NG+ reset via `VNewGamePlusManager::ResetAllProgress()`
- **VAudioManager::NotifyEnemyKilled/Staggered** remain no-ops — banter stings are voice lines played via Blueprint OnVoiceLineRequested, not combat SFX stings. These reserved hooks are still available for a future SFX phase.
- **Blueprint must NOT call TriggerBanter** for events already handled by the dispatcher bindings — that would double-fire. Use TriggerBanter only for moments NOT covered by the 8 bound dispatcher events.
- **Approval note**: at game start all companions are Guarded (0). Lines with MinApprovalTier=Guarded fire immediately, ensuring even early-game players hear banter. Reserve Trusted/Bond lines for personal revelations and late-game moments.
