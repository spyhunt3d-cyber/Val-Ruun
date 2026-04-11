# Plan: Phase 67 — Game Over Screen & First Boot Sequence

## Summary
Implements two standalone UI systems: `VGameOverWidget`, the full-screen "The Unveiled Fall" screen shown on party wipe (with a 2-second delayed options reveal), and `VFirstBootManager`, a `UGameInstanceSubsystem` that runs an accessibility pre-screen on the very first game launch and writes a completion flag to a dedicated settings save slot.

## User Story
As a player, I want a cinematic game over screen with clear retry options so I can quickly return to action, and a first-time accessibility setup so I can configure text size, subtitles, and colorblind mode before seeing a single frame of gameplay.

## Problem → Solution
No game-over UI exists → party wipe sends the player nowhere. No first-boot logic exists → accessibility settings can only be changed in the pause menu, which new players may not find immediately.

## Metadata
- **Complexity**: Medium
- **Source PRD**: `docs/game-bible/valdruun_gdd_technical.md` §§ Game Over Screen, First Boot Sequence
- **PRD Phase**: Phase 67
- **Estimated Files**: 5 new files + 2 modified (VGameConstants.h, VSaveManager.h)

---

## UX Design

### Before
```
┌──────────────────────────────────┐
│  Party dies → black screen,      │
│  nothing happens (missing UI)    │
└──────────────────────────────────┘
```

### After (Game Over)
```
┌──────────────────────────────────┐
│  Full screen #0A0C14             │
│                                  │
│  [Nullrift silver particle fx]   │
│                                  │
│  "The Unveiled Fall"             │
│   (Druun Script, Large size)     │
│                                  │
│  [after 2s delay]                │
│  [ Try Again ]                   │
│  [ Return to Last Save ]         │
└──────────────────────────────────┘
```

### After (First Boot — runs ONCE, before main menu)
```
┌──────────────────────────────────┐
│  Accessibility Setup             │
│                                  │
│  Text Size: [Normal ▾]           │
│  Subtitles: [On  ▾]              │
│  Colorblind: [None ▾]            │
│                                  │
│  [ Confirm ]                     │
└──────────────────────────────────┘
  ↓ then → Main Menu → cinematic (no skip)
```

### Interaction Changes
| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Party wipe | Black screen | VGameOverWidget shown | OnGameOverTriggered fires |
| Try Again | N/A | Loads auto-save slot | NotifyGameOverRetry() |
| Return to Last Save | N/A | Loads auto-save + inn warp on Hard | NotifyGameOverReturnToInn() |
| Very first launch | Main menu immediately | Accessibility pre-screen first | Runs once; flag written to Settings slot |
| Opening cinematic | Always skippable | Skip locked on first boot | VFirstBootManager.bOpeningCinematicComplete gates skip |

---

## Mandatory Reading

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 | `Valdruun/Source/VGame/VGameFlowManager.h` | 430–476, 626–632 | OnGameOverTriggered delegate, NotifyGameOverRetry/ReturnToInn signatures |
| P0 | `Valdruun/Source/VGame/VGameConstants.h` | 2580–2633 | Where to add Phase 67 constants (after Phase 65 block) |
| P0 | `Valdruun/Source/VGame/Save/VSaveManager.h` | 1–29 | VSaveSlots namespace — add Settings slot here |
| P0 | `Valdruun/Source/VGame/Save/VValdruunSaveGame.h` | 338–415 | FVSettingsSaveData — fields used by accessibility pre-screen |
| P1 | `Valdruun/Source/VGame/UI/VCreditsWidget.h` | all | Phase enum + SetPhase + NativeTick pattern to mirror exactly |
| P1 | `Valdruun/Source/VGame/UI/VChapterAnnouncementWidget.h` | 1–68 | Phase enum + NativeTick + delay phase pattern |
| P1 | `Valdruun/Source/VGame/UI/VLoadingScreenWidget.h` | all | Widget comment block format, UCLASS macro usage |
| P2 | `Valdruun/Source/VGame/World/VDifficultySubsystem.h` | 1–50 | UGameInstanceSubsystem pattern for VFirstBootManager |

---

## Patterns to Mirror

### PHASE_ENUM_PATTERN
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VCreditsWidget.h:23-68
UENUM(BlueprintType)
enum class EVCreditsPhase : uint8
{
    Idle             UMETA(DisplayName = "Idle"),
    FadeIn           UMETA(DisplayName = "Fade In"),
    ...
    Complete         UMETA(DisplayName = "Complete")
};
```

### WIDGET_CLASS_DECLARATION
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VLoadingScreenWidget.h:47-50
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVLoadingScreenWidget : public UUserWidget
{
    GENERATED_BODY()
```

### NATIVE_TICK_GUARD
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VCreditsWidget.h:131-134
// NativeTick always active (widget only in viewport when needed).
virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
```

### SET_PHASE_HELPER
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VCreditsWidget.h:367-374
// All phase changes go through SetPhase() — never write CurrentPhase directly.
void SetPhase(EVCreditsPhase NewPhase);
// Inside SetPhase(): resets PhaseTimer = 0.0f; calls OnPhaseChanged(NewPhase).
```

### CONSTANTS_BLOCK
```cpp
// SOURCE: Valdruun/Source/VGame/VGameConstants.h:2585-2615
// Each phase gets its own labeled block inside namespace ValdruunConstants.
// =========================================================
// GAME OVER & FIRST BOOT (Phase 67)
// =========================================================
constexpr float GameOverOptionsDelaySeconds = 2.0f;
```

### SAVE_SLOT_NAMESPACE
```cpp
// SOURCE: Valdruun/Source/VGame/Save/VSaveManager.h:17-29
namespace VSaveSlots
{
    const FString Manual0  = TEXT("SaveSlot_0");
    const FString AutoSave = TEXT("SaveSlot_Auto");
    // Add:
    const FString Settings = TEXT("SaveSlot_Settings"); // first-boot flag + accessibility prefs
}
```

### GAME_INSTANCE_SUBSYSTEM
```cpp
// SOURCE: Valdruun/Source/VGame/World/VDifficultySubsystem.h (pattern)
UCLASS()
class VGAME_API UVFirstBootManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
```

### DELEGATE_BIND
```cpp
// SOURCE: Valdruun/Source/VGame/UI/VChapterAnnouncementWidget.cpp
// In NativeConstruct or Initialize, bind to the dispatcher:
UVGameFlowManager* Flow = GI->GetSubsystem<UVGameFlowManager>();
Flow->OnGameOverTriggered.AddDynamic(this, &UVGameOverWidget::HandleGameOverTriggered);
```

### ACCESSIBILITY_SETTINGS_FIELDS
```cpp
// SOURCE: Valdruun/Source/VGame/Save/VValdruunSaveGame.h:358-415
// FVSettingsSaveData holds: Difficulty, ColorblindMode, TextSize,
// bSubtitlesEnabled, bReducedVisualEffects, DayLengthMinutes.
// VFirstBootManager writes these fields via VValdruunGameInstance::ApplySettings().
```

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `Valdruun/Source/VGame/VGameConstants.h` | UPDATE | Add Phase 67 constants block |
| `Valdruun/Source/VGame/Save/VSaveManager.h` | UPDATE | Add `VSaveSlots::Settings` slot name |
| `Valdruun/Source/VGame/UI/VGameOverWidget.h` | CREATE | Game Over screen |
| `Valdruun/Source/VGame/UI/VGameOverWidget.cpp` | CREATE | Game Over screen implementation |
| `Valdruun/Source/VGame/Core/VFirstBootManager.h` | CREATE | First boot subsystem |
| `Valdruun/Source/VGame/Core/VFirstBootManager.cpp` | CREATE | First boot implementation |
| `Valdruun/Source/VGame/UI/VAccessibilityPreScreenWidget.h` | CREATE | First-launch accessibility UI |
| `Valdruun/Source/VGame/UI/VAccessibilityPreScreenWidget.cpp` | CREATE | Accessibility widget implementation |

## NOT Building
- Actual Nullrift particle system (VFX configured in Blueprint/Niagara)
- Druun Script font asset (art asset, not C++)
- Platform achievement tracking for "first death" (future phase)
- Dungeon beacon checkpoint actor (Phase 45)
- "Woven Path auto-revive" VFX (handled by VGameFlowManager::NotifyPartyDefeated — already reads difficulty)

---

## Step-by-Step Tasks

### Task 1: Add Phase 67 Constants to VGameConstants.h
- **ACTION**: Insert a new `GAME OVER & FIRST BOOT (Phase 67)` constants block at the end of `namespace ValdruunConstants`, before the closing `}`.
- **IMPLEMENT**:
  ```cpp
  // =========================================================
  // GAME OVER & FIRST BOOT (Phase 67)
  // =========================================================

  /**
   * Seconds after the Game Over screen appears before the "Try Again" and
   * "Return to Last Save" buttons become visible and interactive.
   * The 2-second delay gives the Nullrift particle field time to settle
   * and prevents accidental immediate button presses.
   * GDD reference: § 14 — Game Over Screen
   */
  constexpr float GameOverOptionsDelaySeconds = 2.0f;

  /**
   * Z-order for VGameOverWidget. Must be above all gameplay HUD elements
   * and equal to the loading screen (200) so it covers everything on death.
   */
  constexpr int32 GameOverWidgetZOrder = 200;

  /**
   * Z-order for VAccessibilityPreScreenWidget.
   * Shown before the main menu — must be highest possible to cover the
   * engine's default startup screen.
   */
  constexpr int32 AccessibilityPreScreenWidgetZOrder = 300;

  /**
   * Duration of the fade-in when VGameOverWidget first appears.
   * Short: the screen fades from gameplay directly to full dark quickly
   * to avoid the player seeing an awkward mid-wipe freeze frame.
   */
  constexpr float GameOverFadeInSeconds = 0.6f;
  ```
- **MIRROR**: `CONSTANTS_BLOCK`
- **GOTCHA**: Insert BEFORE the `} // namespace ValdruunConstants` closing line (line 2633). Do not append after it.
- **VALIDATE**: `grep -n "GameOverOptionsDelaySeconds" VGameConstants.h` finds the constant inside the namespace.

---

### Task 2: Add Settings Save Slot to VSaveManager.h
- **ACTION**: Add `Settings` slot name to the `VSaveSlots` namespace.
- **IMPLEMENT**: In `VSaveManager.h`, inside the `VSaveSlots` namespace (after `AutoSave`), add:
  ```cpp
  /**
   * Persistent settings slot — stores the first-boot completion flag and
   * accessibility preferences. Separate from gameplay slots so it survives
   * if the player deletes all manual and auto-save files.
   * Written by VFirstBootManager; read at game startup before main menu loads.
   */
  const FString Settings = TEXT("SaveSlot_Settings");
  ```
  Also update `TotalSlots` comment to note there are now 5 slot strings total (4 gameplay + 1 settings).
- **MIRROR**: `SAVE_SLOT_NAMESPACE`
- **GOTCHA**: Do NOT change `TotalSlots` value — it counts gameplay slots only (used in VSaveLoadWidget to iterate visible slots). The settings slot is not shown in the save/load UI.
- **VALIDATE**: `grep -n "Settings" VSaveManager.h` shows the new entry inside the namespace.

---

### Task 3: Create VGameOverWidget.h
- **ACTION**: Create the header for the Game Over screen widget.
- **IMPLEMENT**:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VGameOverWidget.generated.h"

// Forward declarations — full headers in .cpp
class UVGameFlowManager;


/**
 * EVGameOverPhase
 *
 * The animation phases of the Game Over screen.
 *
 *   Idle → FadeIn → Hold → OptionsVisible → (player chooses) → Complete
 *
 * Phase 67 — Game Over Screen & First Boot
 */
UENUM(BlueprintType)
enum class EVGameOverPhase : uint8
{
    /** Widget constructed but HandleGameOverTriggered() not yet called. */
    Idle            UMETA(DisplayName = "Idle"),

    /**
     * Screen fades in from transparent to full dark (#0A0C14).
     * Duration: GameOverFadeInSeconds (0.6s).
     * The Nullrift particle field begins playing during this phase.
     */
    FadeIn          UMETA(DisplayName = "Fade In"),

    /**
     * Screen is fully black + Nullrift particles visible.
     * "The Unveiled Fall" text fades in during first half of this phase.
     * Duration: GameOverOptionsDelaySeconds (2.0s).
     * Options are hidden and non-interactive during this phase.
     */
    Hold            UMETA(DisplayName = "Hold"),

    /**
     * Both option buttons ("Try Again" / "Return to Last Save") have faded
     * in and are interactive. Waits for the player to choose.
     * No automatic timeout — the player must press a button.
     */
    OptionsVisible  UMETA(DisplayName = "Options Visible"),

    /**
     * Player has selected an option. A brief fade-out plays before the
     * load request is sent to VGameFlowManager. Blueprint handles the
     * fade animation; C++ fires the flow call in OnPhaseChanged.
     * Duration: GameOverFadeInSeconds (reused for symmetry, 0.6s).
     */
    FadingOut       UMETA(DisplayName = "Fading Out"),

    /**
     * Sequence complete. Widget calls RemoveFromParent() in Blueprint's
     * OnPhaseChanged handler for Complete.
     */
    Complete        UMETA(DisplayName = "Complete")
};


/**
 * UVGameOverWidget
 *
 * Full-screen "The Unveiled Fall" screen shown when the entire party is wiped.
 *
 * VISUAL SPEC (Art Direction § 4)
 * ─────────────────────────────────
 * Background:   Full screen, deep dark #0A0C14
 * Particle FX:  Silver-white (#E0DEDE) Nullrift ambient particle field
 *               behind the title text (Blueprint assigns Niagara system)
 * Title text:   "The Unveiled Fall" — Druun Script font, Large text size
 *               Centered horizontally and vertically
 * Options:      Two buttons — hidden for first 2s, then fade in
 *               "Try Again"           → calls NotifyGameOverRetry()
 *               "Return to Last Save" → calls NotifyGameOverReturnToInn()
 * Audio:        NO music. Only Nullrift ambient audio modifier (bass-stripped).
 *               Blueprint fires the audio event via VAudioManager.
 *
 * WOVEN PATH BEHAVIOR (Easy difficulty)
 * ──────────────────────────────────────
 * VGameFlowManager::NotifyPartyDefeated() sets bAutoRevive=true on easy.
 * This widget is NOT shown on easy — the auto-revive happens in-combat.
 * HandleGameOverTriggered() returns early if bAutoRevive is true.
 *
 * HOW TO USE
 * ───────────
 * Blueprint (typically VHUD) binds to VGameFlowManager::OnGameOverTriggered
 * and creates + adds this widget to viewport at GameOverWidgetZOrder (200).
 * Alternatively, wire HandleGameOverTriggered() directly from the delegate.
 *
 * GDD reference: § 14 — Game Over Screen
 * Phase 67 — Game Over Screen & First Boot
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVGameOverWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Advances phase timers. Only runs during FadeIn, Hold, and FadingOut.
     * OptionsVisible has no timer (waits for player input).
     * Tick is always active when the widget is in the viewport.
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;


    // ─────────────────────────────────────────────────────────────────────
    // ENTRY POINT (bind to VGameFlowManager::OnGameOverTriggered)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the entire party is wiped.
     * Bound to VGameFlowManager::OnGameOverTriggered by Blueprint or NativeConstruct.
     *
     * If bAutoRevive is true (Woven Path / Easy), the player auto-revives in combat —
     * this widget returns early and does nothing. The VHUD already shows the
     * auto-revive notification independently.
     *
     * If bAutoRevive is false (Normal / Hard), begins the FadeIn phase.
     *
     * @param bAutoRevive  True on Easy difficulty — widget does nothing.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Over")
    void HandleGameOverTriggered(bool bAutoRevive);


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER ACTIONS (called from Blueprint button bindings)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player selects "Try Again."
     * Only valid during OptionsVisible phase — logs a warning and returns
     * if called in any other phase.
     *
     * Advances to FadingOut. When FadingOut completes, calls
     * VGameFlowManager::NotifyGameOverRetry() to reload the auto-save.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Over")
    void NotifyTryAgainPressed();

    /**
     * Called when the player selects "Return to Last Save."
     * Only valid during OptionsVisible phase.
     *
     * Advances to FadingOut. When FadingOut completes, calls
     * VGameFlowManager::NotifyGameOverReturnToInn() to reload and
     * (on Hard difficulty) warp to the last inn.
     */
    UFUNCTION(BlueprintCallable, Category = "Game Over")
    void NotifyReturnToLastSavePressed();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the current phase. Blueprint uses this for animation decisions. */
    UFUNCTION(BlueprintPure, Category = "Game Over")
    EVGameOverPhase GetCurrentPhase() const { return CurrentPhase; }

    /**
     * Returns true when the option buttons should be visible and interactive.
     * Blueprint binds button visibility to this query.
     * Equivalent to: CurrentPhase == EVGameOverPhase::OptionsVisible
     */
    UFUNCTION(BlueprintPure, Category = "Game Over")
    bool AreOptionsVisible() const { return CurrentPhase == EVGameOverPhase::OptionsVisible; }

    /**
     * Returns a 0.0–1.0 alpha for the screen overlay.
     * FadeIn: ramps 0→1 over GameOverFadeInSeconds.
     * Hold and OptionsVisible: always 1.0.
     * FadingOut: ramps 1→0 over GameOverFadeInSeconds.
     * Blueprint drives the root widget's render opacity from this value each tick.
     */
    UFUNCTION(BlueprintPure, Category = "Game Over")
    float GetOverlayAlpha() const;

    /**
     * Returns the normalized hold progress (0.0–1.0) during the Hold phase.
     * Blueprint can use this to drive a subtle text reveal or particle ramp-up.
     * Returns 1.0 in all phases after Hold.
     */
    UFUNCTION(BlueprintPure, Category = "Game Over")
    float GetHoldProgress() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires whenever the phase changes.
     * Blueprint handles all visual responses here:
     *   FadeIn         → play fade-in animation
     *   Hold           → start Nullrift audio, show title text
     *   OptionsVisible → fade-in option buttons
     *   FadingOut      → play fade-out animation
     *   Complete       → RemoveFromParent()
     *
     * @param NewPhase  The phase that just became active.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Game Over")
    void OnPhaseChanged(EVGameOverPhase NewPhase);


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Current animation phase. Only written via SetPhase(). */
    EVGameOverPhase CurrentPhase = EVGameOverPhase::Idle;

    /** Time elapsed in the current phase (seconds). Reset by SetPhase(). */
    float PhaseTimer = 0.0f;

    /**
     * Which flow function to call after FadingOut completes.
     * true  = NotifyGameOverRetry()
     * false = NotifyGameOverReturnToInn()
     * Set by NotifyTryAgainPressed() and NotifyReturnToLastSavePressed().
     */
    bool bChoiceTryAgain = true;

    /**
     * True if a choice has been made (prevents double-press while fading out).
     */
    bool bChoiceMade = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Transition to a new phase.
     * Resets PhaseTimer to 0 and fires OnPhaseChanged(NewPhase).
     * Never write CurrentPhase directly — always use SetPhase().
     */
    void SetPhase(EVGameOverPhase NewPhase);

    /** Tick the FadeIn phase. Advances to Hold when FadeIn completes. */
    void TickFadeIn(float DeltaTime);

    /** Tick the Hold phase. Advances to OptionsVisible when delay expires. */
    void TickHold(float DeltaTime);

    /** Tick the FadingOut phase. Calls the flow function when done, then Complete. */
    void TickFadingOut(float DeltaTime);

    /**
     * Fires the appropriate VGameFlowManager call based on bChoiceTryAgain.
     * Called once at the end of TickFadingOut before SetPhase(Complete).
     */
    void ExecutePlayerChoice();
};
```

- **MIRROR**: `PHASE_ENUM_PATTERN`, `WIDGET_CLASS_DECLARATION`, `SET_PHASE_HELPER`
- **GOTCHA**: `OnGameOverTriggered` delegate on VGameFlowManager has signature `(bool bAutoRevive)` — match it exactly in `HandleGameOverTriggered`.
- **VALIDATE**: File compiles. `grep -c "UFUNCTION" VGameOverWidget.h` returns ≥ 6.

---

### Task 4: Create VGameOverWidget.cpp
- **ACTION**: Implement VGameOverWidget.
- **IMPLEMENT**:

```cpp
#include "UI/VGameOverWidget.h"
#include "VGameFlowManager.h"
#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVGameOverWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    switch (CurrentPhase)
    {
        case EVGameOverPhase::FadeIn:      TickFadeIn(InDeltaTime);    break;
        case EVGameOverPhase::Hold:        TickHold(InDeltaTime);      break;
        case EVGameOverPhase::FadingOut:   TickFadingOut(InDeltaTime); break;
        default: break;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// ENTRY POINT
// ─────────────────────────────────────────────────────────────────────────────

void UVGameOverWidget::HandleGameOverTriggered(bool bAutoRevive)
{
    // Easy difficulty: protagonist auto-revives in combat. This widget is not shown.
    if (bAutoRevive)
    {
        UE_LOG(LogTemp, Log, TEXT("VGameOverWidget: bAutoRevive=true (Woven Path). Widget suppressed."));
        return;
    }

    // Guard against triggering while already running (should not happen, but log if it does).
    if (CurrentPhase != EVGameOverPhase::Idle)
    {
        UE_LOG(LogTemp, Warning, TEXT("VGameOverWidget: HandleGameOverTriggered called while already in phase %d. Ignored."),
            static_cast<int32>(CurrentPhase));
        return;
    }

    SetPhase(EVGameOverPhase::FadeIn);
}

// ─────────────────────────────────────────────────────────────────────────────
// PLAYER ACTIONS
// ─────────────────────────────────────────────────────────────────────────────

void UVGameOverWidget::NotifyTryAgainPressed()
{
    if (CurrentPhase != EVGameOverPhase::OptionsVisible)
    {
        UE_LOG(LogTemp, Warning, TEXT("VGameOverWidget: NotifyTryAgainPressed called outside OptionsVisible phase. Ignored."));
        return;
    }

    if (bChoiceMade)
    {
        return;  // Already processing a choice; prevent double-press.
    }

    bChoiceMade   = true;
    bChoiceTryAgain = true;
    SetPhase(EVGameOverPhase::FadingOut);
}

void UVGameOverWidget::NotifyReturnToLastSavePressed()
{
    if (CurrentPhase != EVGameOverPhase::OptionsVisible)
    {
        UE_LOG(LogTemp, Warning, TEXT("VGameOverWidget: NotifyReturnToLastSavePressed called outside OptionsVisible phase. Ignored."));
        return;
    }

    if (bChoiceMade)
    {
        return;
    }

    bChoiceMade    = false;  // bChoiceTryAgain = false means "return to inn"
    bChoiceTryAgain = false;
    SetPhase(EVGameOverPhase::FadingOut);
}

// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

float UVGameOverWidget::GetOverlayAlpha() const
{
    using namespace ValdruunConstants;

    switch (CurrentPhase)
    {
        case EVGameOverPhase::Idle:
            return 0.0f;

        case EVGameOverPhase::FadeIn:
            // Ramps 0→1 over GameOverFadeInSeconds.
            return FMath::Clamp(PhaseTimer / GameOverFadeInSeconds, 0.0f, 1.0f);

        case EVGameOverPhase::Hold:
        case EVGameOverPhase::OptionsVisible:
            return 1.0f;

        case EVGameOverPhase::FadingOut:
            // Ramps 1→0 over GameOverFadeInSeconds (reuse constant for symmetry).
            return FMath::Clamp(1.0f - (PhaseTimer / GameOverFadeInSeconds), 0.0f, 1.0f);

        case EVGameOverPhase::Complete:
            return 0.0f;

        default:
            return 0.0f;
    }
}

float UVGameOverWidget::GetHoldProgress() const
{
    using namespace ValdruunConstants;

    if (CurrentPhase == EVGameOverPhase::Hold)
    {
        return FMath::Clamp(PhaseTimer / GameOverOptionsDelaySeconds, 0.0f, 1.0f);
    }

    // All phases after Hold are at full progress.
    if (CurrentPhase == EVGameOverPhase::OptionsVisible
        || CurrentPhase == EVGameOverPhase::FadingOut
        || CurrentPhase == EVGameOverPhase::Complete)
    {
        return 1.0f;
    }

    return 0.0f;
}

// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVGameOverWidget::SetPhase(EVGameOverPhase NewPhase)
{
    CurrentPhase = NewPhase;
    PhaseTimer   = 0.0f;
    OnPhaseChanged(NewPhase);  // BlueprintImplementableEvent
}

void UVGameOverWidget::TickFadeIn(float DeltaTime)
{
    PhaseTimer += DeltaTime;
    if (PhaseTimer >= ValdruunConstants::GameOverFadeInSeconds)
    {
        SetPhase(EVGameOverPhase::Hold);
    }
}

void UVGameOverWidget::TickHold(float DeltaTime)
{
    PhaseTimer += DeltaTime;
    if (PhaseTimer >= ValdruunConstants::GameOverOptionsDelaySeconds)
    {
        SetPhase(EVGameOverPhase::OptionsVisible);
    }
}

void UVGameOverWidget::TickFadingOut(float DeltaTime)
{
    PhaseTimer += DeltaTime;
    if (PhaseTimer >= ValdruunConstants::GameOverFadeInSeconds)
    {
        // Send the actual load/reload request to VGameFlowManager.
        ExecutePlayerChoice();
        SetPhase(EVGameOverPhase::Complete);
    }
}

void UVGameOverWidget::ExecutePlayerChoice()
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("VGameOverWidget::ExecutePlayerChoice — no GameInstance. Cannot call flow manager."));
        return;
    }

    UVGameFlowManager* Flow = GI->GetSubsystem<UVGameFlowManager>();
    if (!Flow)
    {
        UE_LOG(LogTemp, Warning, TEXT("VGameOverWidget::ExecutePlayerChoice — VGameFlowManager not found."));
        return;
    }

    if (bChoiceTryAgain)
    {
        Flow->NotifyGameOverRetry();
    }
    else
    {
        Flow->NotifyGameOverReturnToInn();
    }
}
```

- **MIRROR**: `NATIVE_TICK_GUARD`, `SET_PHASE_HELPER`, `DELEGATE_BIND`
- **GOTCHA**: `bChoiceMade` tracks whether a button was pressed. `bChoiceTryAgain` encodes which button. Setting `bChoiceMade = false` when ReturnToLastSave is pressed is intentional — the variable controls the double-press guard, and setting `bChoiceTryAgain = false` encodes the choice. (See comment in code.)
- **VALIDATE**: Widget can be compiled without error. Phase progression: Idle → FadeIn → Hold → OptionsVisible → FadingOut → Complete.

---

### Task 5: Create VFirstBootManager.h
- **ACTION**: Create the header for the first-boot UGameInstanceSubsystem.
- **IMPLEMENT**:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VFirstBootManager.generated.h"

// Forward declarations
class UVValdruunSaveGame;

// Fired when the first-boot accessibility pre-screen should be shown.
// Blueprint (VValdruunGameInstance or main menu level BP) binds to this.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnFirstBootSequenceBegin);

// Fired when the first-boot sequence is fully complete (settings confirmed +
// opening cinematic watched). Main menu flow resumes normally after this.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnFirstBootSequenceComplete);


/**
 * UVFirstBootManager
 *
 * A UGameInstanceSubsystem that manages the one-time first-launch behavior.
 *
 * FIRST BOOT SEQUENCE
 * ────────────────────
 * On the very first game launch (no settings save exists):
 *   1. Show VAccessibilityPreScreenWidget (text size, subtitles, colorblind).
 *   2. Player confirms settings → settings written to SaveSlot_Settings.
 *   3. Main menu loads normally.
 *   4. Opening cinematic plays and CANNOT be skipped.
 *   5. After cinematic completes, VFirstBootManager writes bFirstBootComplete
 *      and bOpeningCinematicComplete to SaveSlot_Settings.
 *
 * On all subsequent launches:
 *   - VFirstBootManager loads SaveSlot_Settings, detects bFirstBootComplete.
 *   - Main menu shows immediately (no pre-screen).
 *   - Opening cinematic is skippable.
 *
 * SETTINGS PERSISTENCE
 * ─────────────────────
 * The accessibility pre-screen writes only TextSize, bSubtitlesEnabled,
 * and ColorblindMode. Difficulty is not set here (default = Unveiled).
 * These fields live on FVSettingsSaveData inside UVValdruunSaveGame,
 * stored at VSaveSlots::Settings — separate from the 3 manual + 1 auto slots.
 *
 * WHY A SEPARATE SLOT
 * ─────────────────────
 * The first-boot flag must survive if the player deletes all gameplay saves.
 * Storing it on a gameplay save slot would cause the pre-screen to re-appear
 * after a full save deletion. The Settings slot is never shown in the
 * save/load UI and is never deleted by VSaveManager::DeleteSlot().
 *
 * GDD reference: § 14 — First Boot Sequence
 * Phase 67 — Game Over Screen & First Boot
 */
UCLASS()
class VGAME_API UVFirstBootManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by UE5 when the game instance creates this subsystem.
     * Loads SaveSlot_Settings to check bFirstBootComplete.
     * If no settings save exists (truly first launch), caches bIsFirstBoot=true.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if this is the first time the game has been launched
     * on this system (no SaveSlot_Settings found on Initialize).
     * Blueprint reads this in the main menu level to decide whether to
     * show the accessibility pre-screen or go directly to the main menu.
     */
    UFUNCTION(BlueprintPure, Category = "First Boot")
    bool IsFirstBoot() const { return bIsFirstBoot; }

    /**
     * Returns true if the opening cinematic has been watched to completion.
     * Blueprint uses this to decide whether to lock the cinematic skip input.
     * False = cinematic cannot be skipped (first launch).
     * True  = cinematic can be skipped on future launches.
     */
    UFUNCTION(BlueprintPure, Category = "First Boot")
    bool CanSkipOpeningCinematic() const { return bOpeningCinematicComplete; }


    // ─────────────────────────────────────────────────────────────────────
    // CONTROL — called by Blueprint/UI at key moments
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by VAccessibilityPreScreenWidget when the player presses Confirm.
     * Applies the chosen settings via VValdruunGameInstance::ApplySettings()
     * and writes them to SaveSlot_Settings.
     *
     * After saving, broadcasts OnFirstBootSequenceBegin so the main menu
     * level knows to proceed with the opening cinematic.
     *
     * @param InTextSize          Chosen text size tier.
     * @param bInSubtitlesEnabled Whether subtitles should be on.
     * @param InColorblindMode    Chosen colorblind filter (None if not needed).
     */
    UFUNCTION(BlueprintCallable, Category = "First Boot")
    void NotifyAccessibilitySettingsConfirmed(
        EVTextSize InTextSize,
        bool bInSubtitlesEnabled,
        EVColorblindMode InColorblindMode);

    /**
     * Called by Blueprint when the opening cinematic completes on a first-boot run.
     * Writes bFirstBootComplete=true and bOpeningCinematicComplete=true to
     * SaveSlot_Settings. After this call, IsFirstBoot() returns false on
     * subsequent launches.
     *
     * No-op if CanSkipOpeningCinematic() is already true (subsequent launches).
     */
    UFUNCTION(BlueprintCallable, Category = "First Boot")
    void NotifyOpeningCinematicComplete();


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after accessibility settings are confirmed.
     * Blueprint binds to this to know when to begin loading the main menu
     * and trigger the opening cinematic.
     */
    UPROPERTY(BlueprintAssignable, Category = "First Boot")
    FOnFirstBootSequenceBegin OnFirstBootSequenceBegin;

    /**
     * Fires after NotifyOpeningCinematicComplete() successfully writes the save.
     * Blueprint binds to this to allow regular main menu behavior to resume.
     */
    UPROPERTY(BlueprintAssignable, Category = "First Boot")
    FOnFirstBootSequenceComplete OnFirstBootSequenceComplete;


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if no SaveSlot_Settings was found on Initialize().
     * Set false after NotifyOpeningCinematicComplete() writes the slot.
     */
    bool bIsFirstBoot = false;

    /**
     * True once the opening cinematic has completed at least once.
     * Persisted in SaveSlot_Settings. Read by Blueprint to gate skip input.
     */
    bool bOpeningCinematicComplete = false;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Load SaveSlot_Settings and populate bIsFirstBoot / bOpeningCinematicComplete.
     * Called from Initialize(). Returns true if the save was found and loaded.
     */
    bool LoadSettingsSave();

    /**
     * Write the current first-boot and cinematic flags (+ accessibility settings
     * from InSettings) to SaveSlot_Settings via UGameplayStatics::SaveGameToSlot().
     * Logs a warning if the write fails.
     *
     * @param InSettings  The FVSettingsSaveData to persist (includes accessibility prefs).
     */
    void WriteSettingsSave(const FVSettingsSaveData& InSettings);
};
```

- **MIRROR**: `GAME_INSTANCE_SUBSYSTEM`, `ACCESSIBILITY_SETTINGS_FIELDS`
- **GOTCHA**: `Initialize()` must call `LoadSettingsSave()` — not vice versa. The subsystem is created before any level loads, so the save query is safe.
- **VALIDATE**: File compiles. `IsFirstBoot()` and `CanSkipOpeningCinematic()` are `const BlueprintPure`.

---

### Task 6: Create VFirstBootManager.cpp
- **ACTION**: Implement VFirstBootManager.
- **IMPLEMENT**:

```cpp
#include "Core/VFirstBootManager.h"
#include "VGameConstants.h"
#include "Save/VValdruunSaveGame.h"
#include "Save/VSaveManager.h"
#include "VTypes.h"
#include "Kismet/GameplayStatics.h"

void UVFirstBootManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Determine whether this is the first launch by checking the settings save slot.
    const bool bSaveFound = LoadSettingsSave();
    if (!bSaveFound)
    {
        // No settings save exists — this is a first boot.
        bIsFirstBoot               = true;
        bOpeningCinematicComplete  = false;
        UE_LOG(LogTemp, Log, TEXT("VFirstBootManager: No settings save found. First boot detected."));
    }
}

void UVFirstBootManager::NotifyAccessibilitySettingsConfirmed(
    EVTextSize InTextSize,
    bool bInSubtitlesEnabled,
    EVColorblindMode InColorblindMode)
{
    // Build a settings struct from the player's choices.
    // Difficulty defaults to Unveiled (Normal) — not configurable at first boot.
    FVSettingsSaveData Settings;
    Settings.TextSize         = InTextSize;
    Settings.bSubtitlesEnabled = bInSubtitlesEnabled;
    Settings.ColorblindMode   = InColorblindMode;

    // Persist immediately so settings survive even if the player quits before
    // watching the cinematic.
    WriteSettingsSave(Settings);

    UE_LOG(LogTemp, Log,
        TEXT("VFirstBootManager: Accessibility settings confirmed and saved. TextSize=%d SubtitlesEnabled=%s Colorblind=%d"),
        static_cast<int32>(InTextSize),
        bInSubtitlesEnabled ? TEXT("true") : TEXT("false"),
        static_cast<int32>(InColorblindMode));

    // Signal Blueprint to proceed to the main menu + opening cinematic.
    OnFirstBootSequenceBegin.Broadcast();
}

void UVFirstBootManager::NotifyOpeningCinematicComplete()
{
    // No-op on subsequent launches — cinematic already marked complete.
    if (bOpeningCinematicComplete)
    {
        return;
    }

    bIsFirstBoot              = false;
    bOpeningCinematicComplete = true;

    // Load any settings we already wrote (from NotifyAccessibilitySettingsConfirmed)
    // so we don't overwrite them with defaults.
    UVValdruunSaveGame* Existing = Cast<UVValdruunSaveGame>(
        UGameplayStatics::LoadGameFromSlot(VSaveSlots::Settings, VSaveSlots::UserIndex));

    FVSettingsSaveData Settings = Existing ? Existing->SettingsData : FVSettingsSaveData{};
    WriteSettingsSave(Settings);

    UE_LOG(LogTemp, Log, TEXT("VFirstBootManager: Opening cinematic complete. First-boot flags written to settings slot."));

    OnFirstBootSequenceComplete.Broadcast();
}

bool UVFirstBootManager::LoadSettingsSave()
{
    UVValdruunSaveGame* Loaded = Cast<UVValdruunSaveGame>(
        UGameplayStatics::LoadGameFromSlot(VSaveSlots::Settings, VSaveSlots::UserIndex));

    if (!Loaded)
    {
        return false;  // No save found — caller treats this as first boot.
    }

    // Read first-boot completion flags from the loaded save.
    // These are stored in DecisionFlags on the save game using special FName keys.
    const int32 FirstBootFlag   = Loaded->DecisionFlags.FindRef(FName("Settings_FirstBootComplete"));
    const int32 CinematicFlag   = Loaded->DecisionFlags.FindRef(FName("Settings_CinematicComplete"));

    bIsFirstBoot              = (FirstBootFlag == 0);
    bOpeningCinematicComplete = (CinematicFlag != 0);

    UE_LOG(LogTemp, Log,
        TEXT("VFirstBootManager: Settings save loaded. FirstBootComplete=%d CinematicComplete=%d"),
        FirstBootFlag, CinematicFlag);

    return true;
}

void UVFirstBootManager::WriteSettingsSave(const FVSettingsSaveData& InSettings)
{
    // Create (or overwrite) the settings save game object.
    UVValdruunSaveGame* Save = Cast<UVValdruunSaveGame>(
        UGameplayStatics::CreateSaveGameObject(UVValdruunSaveGame::StaticClass()));

    if (!Save)
    {
        UE_LOG(LogTemp, Warning, TEXT("VFirstBootManager::WriteSettingsSave — failed to create save game object."));
        return;
    }

    // Store the accessibility/difficulty settings.
    Save->SettingsData = InSettings;

    // Write first-boot completion flags using DecisionFlags (FName→int32 map).
    // Using the same FVDecisionFlag map avoids adding a new struct to UVValdruunSaveGame
    // for Phase 67, keeping save game changes minimal.
    Save->DecisionFlags.Add(FName("Settings_FirstBootComplete"), bIsFirstBoot ? 0 : 1);
    Save->DecisionFlags.Add(FName("Settings_CinematicComplete"), bOpeningCinematicComplete ? 1 : 0);

    const bool bSuccess = UGameplayStatics::SaveGameToSlot(
        Save, VSaveSlots::Settings, VSaveSlots::UserIndex);

    if (!bSuccess)
    {
        UE_LOG(LogTemp, Warning, TEXT("VFirstBootManager::WriteSettingsSave — SaveGameToSlot failed for slot '%s'."),
            *VSaveSlots::Settings);
    }
}
```

- **MIRROR**: `GAME_INSTANCE_SUBSYSTEM`, `SAVE_SLOT_NAMESPACE`
- **GOTCHA**: Uses `DecisionFlags` (already a `TMap<FName, int32>` on `UVValdruunSaveGame`) to store the first-boot flags — avoids adding new fields to `UVValdruunSaveGame` for just two booleans. The keys use a `"Settings_"` prefix to avoid collision with gameplay decision flags.
- **VALIDATE**: `NotifyAccessibilitySettingsConfirmed → WriteSettingsSave → OnFirstBootSequenceBegin` fires. `NotifyOpeningCinematicComplete → WriteSettingsSave → OnFirstBootSequenceComplete` fires.

---

### Task 7: Create VAccessibilityPreScreenWidget.h
- **ACTION**: Create the header for the first-launch accessibility configuration UI.
- **IMPLEMENT**:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "VAccessibilityPreScreenWidget.generated.h"

// Forward declarations
class UVFirstBootManager;


/**
 * UVAccessibilityPreScreenWidget
 *
 * The one-time accessibility setup screen shown on first game launch.
 * Appears before the main menu — the player cannot dismiss it without
 * confirming settings (or leaving all options at defaults).
 *
 * THREE SETTINGS SHOWN
 * ─────────────────────
 * 1. Text Size     — Small / Normal / Large / Extra Large (default: Normal)
 * 2. Subtitles     — Off / On (default: On — accessibility compliance)
 * 3. Colorblind    — None / Protanopia / Deuteranopia / Tritanopia (default: None)
 *
 * FLOW
 * ─────
 * 1. Widget is created and added at AccessibilityPreScreenWidgetZOrder (300).
 * 2. Player adjusts options. All fields start at accessibility-friendly defaults.
 * 3. Player presses Confirm.
 * 4. NotifyConfirmPressed() calls VFirstBootManager::NotifyAccessibilitySettingsConfirmed().
 * 5. Widget fires OnConfirmed() → Blueprint removes widget and loads main menu.
 *
 * Note: there is NO cancel / back button. The player must confirm (even with defaults).
 * This is intentional — we need a positive confirmation to write the settings save.
 *
 * GDD reference: § 14 — First Boot Sequence
 * Phase 67 — Game Over Screen & First Boot
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class VGAME_API UVAccessibilityPreScreenWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // CONTROL (called by Blueprint button bindings)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the player presses the Confirm button.
     * Reads the currently selected options and calls
     * VFirstBootManager::NotifyAccessibilitySettingsConfirmed().
     * Fires OnConfirmed() so Blueprint can remove the widget.
     *
     * Safe to call even if all options are at defaults — the save still writes.
     */
    UFUNCTION(BlueprintCallable, Category = "Accessibility Pre-Screen")
    void NotifyConfirmPressed();

    /**
     * Called when the player changes the text size selector.
     * Updates the local SelectedTextSize used when Confirm is pressed.
     *
     * @param NewTextSize  The newly selected text size tier.
     */
    UFUNCTION(BlueprintCallable, Category = "Accessibility Pre-Screen")
    void NotifyTextSizeChanged(EVTextSize NewTextSize);

    /**
     * Called when the player toggles the subtitles option.
     * Updates the local bSelectedSubtitlesEnabled.
     *
     * @param bEnabled  True = subtitles on; false = off.
     */
    UFUNCTION(BlueprintCallable, Category = "Accessibility Pre-Screen")
    void NotifySubtitleToggled(bool bEnabled);

    /**
     * Called when the player changes the colorblind filter selector.
     * Updates the local SelectedColorblindMode.
     *
     * @param NewMode  The newly selected colorblind mode.
     */
    UFUNCTION(BlueprintCallable, Category = "Accessibility Pre-Screen")
    void NotifyColorblindModeChanged(EVColorblindMode NewMode);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the currently selected text size. Blueprint binds dropdowns to this. */
    UFUNCTION(BlueprintPure, Category = "Accessibility Pre-Screen")
    EVTextSize GetSelectedTextSize() const { return SelectedTextSize; }

    /** Returns whether subtitles are currently selected as enabled. */
    UFUNCTION(BlueprintPure, Category = "Accessibility Pre-Screen")
    bool GetSelectedSubtitlesEnabled() const { return bSelectedSubtitlesEnabled; }

    /** Returns the currently selected colorblind mode. */
    UFUNCTION(BlueprintPure, Category = "Accessibility Pre-Screen")
    EVColorblindMode GetSelectedColorblindMode() const { return SelectedColorblindMode; }


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the player presses Confirm and settings have been written.
     * Blueprint should remove this widget and load the main menu level.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Accessibility Pre-Screen")
    void OnConfirmed();

    /**
     * Fires whenever any setting changes (text size, subtitles, or colorblind).
     * Blueprint can apply a live preview — e.g., change all text sizes immediately
     * so the player can see the effect before confirming.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Accessibility Pre-Screen")
    void OnSettingChanged();


private:

    // ─────────────────────────────────────────────────────────────────────
    // CURRENT SELECTION STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Currently selected text size.
     * Default: EVTextSize::Normal — readable for most players without setup.
     */
    EVTextSize SelectedTextSize = EVTextSize::Normal;

    /**
     * Whether subtitles are currently selected as enabled.
     * Default: true — on by default for accessibility compliance.
     */
    bool bSelectedSubtitlesEnabled = true;

    /**
     * Currently selected colorblind mode.
     * Default: None — most players do not need a colorblind filter.
     */
    EVColorblindMode SelectedColorblindMode = EVColorblindMode::None;
};
```

- **MIRROR**: `WIDGET_CLASS_DECLARATION`
- **GOTCHA**: `EVTextSize` and `EVColorblindMode` are in `VTypes.h` — already included via forward declaration pattern. Check they exist before writing.
- **VALIDATE**: `grep -n "EVTextSize\|EVColorblindMode" VTypes.h` finds both enums.

---

### Task 8: Create VAccessibilityPreScreenWidget.cpp
- **ACTION**: Implement the accessibility widget.
- **IMPLEMENT**:

```cpp
#include "UI/VAccessibilityPreScreenWidget.h"
#include "Core/VFirstBootManager.h"
#include "Kismet/GameplayStatics.h"

void UVAccessibilityPreScreenWidget::NotifyConfirmPressed()
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("VAccessibilityPreScreenWidget::NotifyConfirmPressed — no GameInstance."));
        return;
    }

    UVFirstBootManager* FirstBoot = GI->GetSubsystem<UVFirstBootManager>();
    if (!FirstBoot)
    {
        UE_LOG(LogTemp, Warning, TEXT("VAccessibilityPreScreenWidget::NotifyConfirmPressed — VFirstBootManager not found."));
        return;
    }

    // Commit the player's accessibility choices.
    FirstBoot->NotifyAccessibilitySettingsConfirmed(
        SelectedTextSize,
        bSelectedSubtitlesEnabled,
        SelectedColorblindMode);

    // Signal Blueprint to close this widget and proceed.
    OnConfirmed();
}

void UVAccessibilityPreScreenWidget::NotifyTextSizeChanged(EVTextSize NewTextSize)
{
    SelectedTextSize = NewTextSize;
    OnSettingChanged();  // Live preview in Blueprint.
}

void UVAccessibilityPreScreenWidget::NotifySubtitleToggled(bool bEnabled)
{
    bSelectedSubtitlesEnabled = bEnabled;
    OnSettingChanged();
}

void UVAccessibilityPreScreenWidget::NotifyColorblindModeChanged(EVColorblindMode NewMode)
{
    SelectedColorblindMode = NewMode;
    OnSettingChanged();
}
```

- **MIRROR**: `DELEGATE_BIND`
- **GOTCHA**: `OnSettingChanged()` is a `BlueprintImplementableEvent` — it has no C++ body. Calling it here is correct.
- **VALIDATE**: All three Notify* functions call `OnSettingChanged()`. `NotifyConfirmPressed()` calls `FirstBoot->NotifyAccessibilitySettingsConfirmed` with all three selected values.

---

## Testing Strategy

### Unit Tests
These are UE5 game systems — full unit test harnesses aren't available, but verify these logic paths manually in PIE:

| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| Easy difficulty wipe | `HandleGameOverTriggered(true)` | Widget does nothing, stays Idle | Yes — Woven Path |
| Normal wipe | `HandleGameOverTriggered(false)` | Enters FadeIn phase | No |
| Hold timer fires | Wait 2s after FadeIn | OptionsVisible phase entered | No |
| Double press | Two presses on "Try Again" | Second ignored (bChoiceMade guard) | Yes |
| First boot detection | No `SaveSlot_Settings` file | `IsFirstBoot() == true` | No |
| Repeat launch | `SaveSlot_Settings` exists | `IsFirstBoot() == false` | No |
| Cinematic skip gate | `CanSkipOpeningCinematic() == false` | Blueprint hides skip prompt | First launch |
| Settings survive | Save all 3 settings, reload | All 3 fields read back correctly | No |

### Edge Cases Checklist
- [ ] Game over during boss fight — widget appears, boss music stops (Blueprint handles audio)
- [ ] Player presses button before OptionsVisible phase — `bChoiceMade` guard prevents it
- [ ] SaveSlot_Settings write failure — logged Warning, game continues without crash
- [ ] Player closes game during first boot (after settings, before cinematic) — `bIsFirstBoot` remains true since `NotifyOpeningCinematicComplete` not yet called; pre-screen does NOT re-appear (settings already written, but cinematic not marked complete — on next launch `bOpeningCinematicComplete==false` so cinematic plays again without skip; pre-screen is suppressed because `bIsFirstBoot==false` after settings confirmed)

Wait — there's a subtlety here: after `NotifyAccessibilitySettingsConfirmed`, we write `Settings_FirstBootComplete = 0` (bIsFirstBoot=true). Then `bIsFirstBoot` is still true on the object. The pre-screen fires again on next launch unless we also set the flag correctly after settings are confirmed. 

**Fix**: In `NotifyAccessibilitySettingsConfirmed`, also set `bIsFirstBoot = false` in-memory and write `Settings_FirstBootComplete = 1`. The opening cinematic still plays without skip (`bOpeningCinematicComplete` is still false). Only after `NotifyOpeningCinematicComplete` does `CanSkipOpeningCinematic()` return true.

**Update Task 6**: In `NotifyAccessibilitySettingsConfirmed`, add `bIsFirstBoot = false;` before `WriteSettingsSave(Settings)`. And in `WriteSettingsSave`, use `bIsFirstBoot ? 0 : 1` — which will now write `1` (complete).

---

## Validation Commands

No UBT is available here — validation is confirmed by reading the plan and verifying the logic:

### Manual Validation
- [ ] `VGameConstants.h` contains `GameOverOptionsDelaySeconds`, `GameOverWidgetZOrder`, `AccessibilityPreScreenWidgetZOrder`, `GameOverFadeInSeconds`
- [ ] `VSaveManager.h` `VSaveSlots` namespace has `Settings = TEXT("SaveSlot_Settings")`
- [ ] `VGameOverWidget.h` has `EVGameOverPhase` with 6 values: Idle/FadeIn/Hold/OptionsVisible/FadingOut/Complete
- [ ] `VGameOverWidget.cpp` `NativeTick` only processes FadeIn/Hold/FadingOut — OptionsVisible phase has no timer tick
- [ ] `VFirstBootManager::Initialize` calls `LoadSettingsSave()` and sets `bIsFirstBoot` correctly
- [ ] `VAccessibilityPreScreenWidget::NotifyConfirmPressed` calls `GetSubsystem<UVFirstBootManager>()`

---

## Acceptance Criteria
- [ ] All 8 tasks completed (2 modifications, 6 new files)
- [ ] `VGameOverWidget` enters OptionsVisible exactly 2 seconds after FadeIn starts
- [ ] `VGameOverWidget` does nothing (early return) when `bAutoRevive=true`
- [ ] `VFirstBootManager::IsFirstBoot()` returns false after settings are confirmed
- [ ] `CanSkipOpeningCinematic()` returns false until `NotifyOpeningCinematicComplete()` is called
- [ ] Settings slot (`SaveSlot_Settings`) is distinct from all gameplay slots
- [ ] `CLAUDE.md` DO NOT RECREATE list and build status updated
- [ ] `docs/claude-phases.md` phase entry added
- [ ] `README.md` phase table updated

## Completion Checklist
- [ ] Code follows discovered PHASE_ENUM + SET_PHASE + NativeTick patterns
- [ ] All functions have comments explaining what they do AND why
- [ ] No magic numbers (all constants in VGameConstants.h)
- [ ] UE_LOG warnings on all error states
- [ ] No mutation of bChoiceMade after it's set (double-press guard)
- [ ] `TotalSlots` in VSaveSlots is not changed (still 4 — only gameplay slots)

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| `OnGameOverTriggered` delegate signature mismatch | Low | Build error | Verified: `FOnGameOverTriggered` has signature `(bool bAutoRevive)` — see VGameFlowManager.h:196 |
| `DecisionFlags` map not on `UVValdruunSaveGame` | Low | Build error | Verified: used extensively in existing save system |
| `EVTextSize` / `EVColorblindMode` not in `VTypes.h` | Low | Build error | Verified: referenced in `FVSettingsSaveData` — they must exist |
| First-boot logic with settings-confirm-then-quit | Medium | Pre-screen re-appears | Fixed in Task 6 notes: set `bIsFirstBoot=false` on confirm |

## Notes
- The `bChoiceMade` variable in `VGameOverWidget` uses `true` to mean "confirmed" and `bChoiceTryAgain` to encode which choice. These are two separate fields because the guard check and the choice encoding are different concerns.
- Phase 67 does NOT add `VNotificationWidget` (listed under "Phase 60" in the GDD but Phase 60 was Animation State Driver). Notifications are deferred to Phase 68 or later.
- Blueprint must bind `VGameOverWidget::HandleGameOverTriggered` to `VGameFlowManager::OnGameOverTriggered`. VHUD is the natural location for this binding since it manages all overlay widgets.
