#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Input/VInputConfig.h"           // UVInputConfig, EVInputContext
#include "VTypes.h"                       // EVInputDeviceType (Phase 68)
#include "VPlayerController.generated.h"

// Forward declarations — full headers in .cpp.
struct FInputActionValue;


// ─────────────────────────────────────────────────────────────────────────────
// DELEGATES
//
// VPlayerController does NOT directly call combat or UI functions.
// It fires delegates that the active BattleManager, UI widgets, or Blueprint
// listen to. This keeps input decoupled from game logic.
//
// Blueprint binds these in the level or game mode to wire up the correct targets.
// ─────────────────────────────────────────────────────────────────────────────

/** Fired when a button action is pressed (no payload needed). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnVSimpleAction);

/** Fired by movement actions with a 2D direction vector. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVAxisAction, FVector2D, AxisValue);

/** Fired when the player switches rows. bForward=true → Vanguard direction. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVSwitchRow, bool, bForward);

/** Fired each frame (Triggered) while the cutscene skip is being held.
    HoldProgress is 0.0–1.0 (progress toward the 3-second threshold). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVSkipHoldProgress, float, HoldProgress);

/** Fired when the last-used input device family changes (KB/Mouse ↔ Gamepad).
 *  VButtonPromptWidget binds to this to swap icons instantaneously.
 *  Phase 68 — Button Prompt System */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInputDeviceChanged,
    EVInputDeviceType, NewDevice);

/**
 * Fired whenever the active input context changes.
 * VQuestTrackerWidget and VSubtitleWidget bind to this in NativeConstruct so
 * they can show or hide reactively without polling GetCurrentInputContext()
 * every frame.
 *
 * OldContext is EVInputContext::None on the very first context activation.
 * When the Menu context is stacked on top of a base context:
 *   Opening menu → OldContext = base (Exploration/Combat), NewContext = Menu
 *   Closing menu → OldContext = Menu, NewContext = base (Exploration/Combat)
 *
 * Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInputContextChanged,
    EVInputContext, OldContext,
    EVInputContext, NewContext);


/**
 * AVValdruunPlayerController
 *
 * The player controller for all of Valdruun. Manages:
 *   - Enhanced Input context switching (Exploration ↔ Combat ↔ Menu ↔ Cutscene)
 *   - Binding all input actions to delegate broadcasts
 *   - Cutscene skip hold-timer (3 seconds)
 *
 * INPUT CONTEXT RULES
 * ────────────────────
 *   Exploration ←→ Combat   Mutually exclusive — clear one, add the other.
 *   Menu                    Stacked on top of the active base context (does NOT
 *                           remove Exploration or Combat underneath).
 *   Cutscene                Replaces ALL contexts. Only SkipCutscene passes through.
 *
 * HOW TO WIRE INPUT TO GAME SYSTEMS
 * ───────────────────────────────────
 * This controller fires delegates. Game systems (BattleManager, UI widgets,
 * protagonist actor) bind to these delegates in their own BeginPlay or
 * NativeConstruct. No direct calls to combat/UI functions from here.
 *
 * SETUP IN PROJECT SETTINGS
 * ──────────────────────────
 * 1. Open Edit → Project Settings → Maps & Modes.
 * 2. Set Player Controller Class to BP_VPlayerController
 *    (a Blueprint child of this class that assigns the InputConfig asset).
 * 3. In BP_VPlayerController's Class Defaults, set InputConfig to
 *    your DA_VInputConfig data asset.
 *
 * GDD reference:       §§ 2.1, 3.1, 3.3, 13
 * ARCHITECTURE.md ref: § 1 — Player Controller, Module Dependencies
 */
UCLASS()
class VGAME_API AVValdruunPlayerController : public APlayerController
{
    GENERATED_BODY()

public:

    AVValdruunPlayerController();


    // ─────────────────────────────────────────────────────────────────────
    // CONFIGURATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The data asset holding all input action and mapping context references.
     * Set this in the Blueprint class defaults on BP_VPlayerController.
     * If null at BeginPlay, all input bindings will be skipped with a log error.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UVInputConfig> InputConfig;

    /**
     * True when building for PlayStation; VButtonPromptWidget will use the
     * PlayStationGamepadIcons set from UVButtonPromptLibrary instead of XboxGamepadIcons.
     * Set this in BP_VPlayerController class defaults per platform build target.
     * FKey::IsGamepadKey() does not distinguish Xbox from PS at the UE5 key level —
     * this bool is the authoring-time gate.
     *
     * Phase 68 — Button Prompt System
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input Device")
    bool bIsPlayStationPlatform = false;


    // ─────────────────────────────────────────────────────────────────────
    // CONTEXT SWITCHING (BlueprintCallable — called by game systems)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Switch to Exploration context (default world navigation).
     * Removes any active context and adds IMC_Exploration.
     * Called by the BattleManager when combat ends.
     */
    UFUNCTION(BlueprintCallable, Category = "Input Context")
    void SetInputContextExploration();

    /**
     * Switch to Combat context (ATB+ turn actions).
     * Removes any active context and adds IMC_Combat.
     * Called by the BattleManager when combat begins.
     */
    UFUNCTION(BlueprintCallable, Category = "Input Context")
    void SetInputContextCombat();

    /**
     * Stack the Menu context on top of the active base context.
     * Does NOT remove Exploration or Combat — they remain active underneath
     * so the correct base context is restored when the menu closes.
     * Called whenever any menu screen opens (pause, inventory, map, skill tree).
     */
    UFUNCTION(BlueprintCallable, Category = "Input Context")
    void SetInputContextMenu();

    /**
     * Remove the Menu context, returning to the active base context.
     * Called when a menu screen closes.
     */
    UFUNCTION(BlueprintCallable, Category = "Input Context")
    void ExitMenuContext();

    /**
     * Switch to Cutscene context.
     * Removes ALL active contexts, then adds only IMC_Cutscene.
     * Only SkipCutscene input passes through.
     * Called by the Cinematic Manager (level Blueprint or sequencer) when a
     * cutscene begins.
     */
    UFUNCTION(BlueprintCallable, Category = "Input Context")
    void SetInputContextCutscene();

    /**
     * Returns the currently active base input context (Exploration, Combat,
     * Cutscene, or Menu if no base has been set yet).
     */
    UFUNCTION(BlueprintPure, Category = "Input Context")
    EVInputContext GetCurrentInputContext() const;

    /**
     * Returns true if the Menu context is currently stacked on top of
     * the base context. UI widgets can read this to decide their open/close state.
     */
    UFUNCTION(BlueprintPure, Category = "Input Context")
    bool IsMenuContextActive() const;

    /**
     * Returns the last detected input device type (KeyboardMouse, XboxGamepad,
     * or PlayStationGamepad). VButtonPromptWidget reads this on NativeConstruct
     * to set its initial icon before any device-change event has fired.
     *
     * Phase 68 — Button Prompt System
     */
    UFUNCTION(BlueprintPure, Category = "Input Device")
    EVInputDeviceType GetCurrentInputDevice() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES — COMBAT ACTIONS
    // BattleManager and VCombatComponent bind these to execute turn actions.
    // ─────────────────────────────────────────────────────────────────────

    /** Player pressed Primary Action (attack, skill, or spell). */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Combat")
    FOnVSimpleAction OnPrimaryAction;

    /** Player pressed Reaction Action (guard, parry, dodge). */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Combat")
    FOnVSimpleAction OnReactionAction;

    /** Player pressed Quick Action (item, reposition, off-hand). */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Combat")
    FOnVSimpleAction OnQuickAction;

    /** Player triggered Burst Phase (burst bar was full). */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Combat")
    FOnVSimpleAction OnTriggerBurst;

    /**
     * Player switched row.
     * bForward=true → moving toward Vanguard (backward=Rearguard direction).
     * GDD § 3.3: costs the Quick Action for that turn.
     */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Combat")
    FOnVSwitchRow OnSwitchRow;

    /** Player cycled through available combat targets. Axis = scroll direction. */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Combat")
    FOnVAxisAction OnSelectTarget;

    /** Player confirmed the highlighted action or target. */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Combat")
    FOnVSimpleAction OnCombatConfirm;

    /** Player cancelled the current combat selection. */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Combat")
    FOnVSimpleAction OnCombatCancel;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES — EXPLORATION ACTIONS
    // VProtagonist and camera systems bind these for movement.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Player applied forward/backward movement.
     * AxisValue.X = 1D float (-1 = back, 0 = still, +1 = forward).
     */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Exploration")
    FOnVAxisAction OnMoveForward;

    /**
     * Player applied left/right movement.
     * AxisValue.X = 1D float (-1 = left, 0 = still, +1 = right).
     */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Exploration")
    FOnVAxisAction OnMoveRight;

    /** Player pressed Interact (NPC dialogue, pickup, waystone, door). */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Exploration")
    FOnVSimpleAction OnInteract;

    /** Player pressed Open Menu (pause menu). */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Exploration")
    FOnVSimpleAction OnOpenMenu;

    /** Player pressed Open Inventory. */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Exploration")
    FOnVSimpleAction OnOpenInventory;

    /** Player pressed Open Map. */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Exploration")
    FOnVSimpleAction OnOpenMap;

    /** Player pressed Open Skill Tree. */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Exploration")
    FOnVSimpleAction OnOpenSkillTree;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES — MENU ACTIONS
    // UMG widget Blueprints bind these to drive UI navigation.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Player navigated in a menu.
     * AxisValue = 2D direction: X = horizontal, Y = vertical.
     * KB: arrow keys. Gamepad: left stick or D-pad.
     */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Menu")
    FOnVAxisAction OnMenuNavigate;

    /** Player confirmed a menu option. */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Menu")
    FOnVSimpleAction OnMenuConfirm;

    /** Player cancelled a menu operation. */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Menu")
    FOnVSimpleAction OnMenuCancel;

    /** Player pressed Back (retreat one level in menu hierarchy). */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Menu")
    FOnVSimpleAction OnMenuBack;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES — CUTSCENE ACTIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired while the player is holding the Skip button during a cutscene.
     * HoldProgress is 0.0 (just pressed) to 1.0 (3 seconds reached).
     * VHUD binds this to show a hold-progress ring indicator.
     */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Cutscene")
    FOnVSkipHoldProgress OnSkipCutsceneHoldProgress;

    /**
     * Fired when the player has held Skip for the full 3 seconds.
     * Cinematic Manager (level Blueprint) binds this to stop the sequence.
     */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Cutscene")
    FOnVSimpleAction OnSkipCutsceneConfirmed;

    /**
     * Fired when the player releases Skip before the 3-second threshold.
     * VHUD binds this to hide/reset the hold-progress indicator.
     */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Cutscene")
    FOnVSimpleAction OnSkipCutsceneCanceled;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES — INPUT DEVICE (Phase 68)
    // VButtonPromptWidget instances bind to this to swap icons on device change.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires whenever the last-used input device changes (KB/Mouse ↔ Gamepad).
     * VButtonPromptWidget binds AddDynamic in NativeConstruct and
     * RemoveDynamic in NativeDestruct. Swap is instantaneous — no animation.
     *
     * Phase 68 — Button Prompt System
     */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Device")
    FOnInputDeviceChanged OnInputDeviceChanged;

    /**
     * Fires whenever the active input context changes.
     * VQuestTrackerWidget and VSubtitleWidget bind this in NativeConstruct
     * (RemoveDynamic in NativeDestruct) so they show/hide reactively without
     * polling GetCurrentInputContext() every frame.
     *
     * OldContext = EVInputContext::None on the very first context activation.
     * Menu context:
     *   Opening: OldContext = base (Exploration/Combat), NewContext = Menu
     *   Closing:  OldContext = Menu, NewContext = base (Exploration/Combat)
     *
     * Phase 69 — Quest HUD, Subtitle Sync & Platform Hooks
     */
    UPROPERTY(BlueprintAssignable, Category = "Input Events | Context")
    FOnInputContextChanged OnInputContextChanged;


protected:

    // ─────────────────────────────────────────────────────────────────────
    // APlayerController lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the controller possesses a pawn.
     * Sets up the initial input context (Exploration) if no context is active.
     */
    virtual void BeginPlay() override;

    /**
     * Override to detect keyboard vs gamepad input device changes.
     * Called by UE5 for every key/button event before Enhanced Input processes it.
     * Calls SetInputDevice() which broadcasts OnInputDeviceChanged if the device
     * family changed. Always calls and returns Super::InputKey() so Enhanced Input
     * continues to process the event normally.
     *
     * Phase 68 — Button Prompt System
     */
    virtual bool InputKey(const FInputKeyParams& Params) override;

    /**
     * Called every frame (tick is enabled in the constructor).
     * Updates the cutscene skip hold-progress delegate each frame while
     * the skip button is held.
     */
    virtual void Tick(float DeltaTime) override;

    /**
     * Called by UE5 to bind actions to the InputComponent.
     * Creates a UVValdruunInputComponent and registers all action callbacks.
     * Logs an error if InputConfig is not set.
     */
    virtual void SetupInputComponent() override;


private:

    // ─────────────────────────────────────────────────────────────────────
    // CONTEXT TRACKING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The currently active base context (Exploration or Combat).
     * Menu is a separate layer — tracked by bMenuContextActive.
     * Cutscene replaces the base and is tracked via CurrentContext == Cutscene.
     */
    EVInputContext CurrentContext = EVInputContext::None;

    /**
     * True while the Menu context is stacked on top of the base context.
     * Set by SetInputContextMenu(), cleared by ExitMenuContext().
     */
    bool bMenuContextActive = false;


    // ─────────────────────────────────────────────────────────────────────
    // CUTSCENE SKIP HOLD STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Whether the player is currently holding the Skip button.
     * True from ETriggerEvent::Started until ETriggerEvent::Completed or Canceled.
     */
    bool bSkipHoldInProgress = false;


    // ─────────────────────────────────────────────────────────────────────
    // INPUT DEVICE TRACKING (Phase 68)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The last detected input device family. Defaults to KeyboardMouse.
     * Updated by SetInputDevice() when InputKey() detects a device switch.
     * Not a UPROPERTY — only exposed via GetCurrentInputDevice() and the delegate.
     */
    EVInputDeviceType CurrentInputDevice = EVInputDeviceType::KeyboardMouse;

    /**
     * Sets the current input device and broadcasts OnInputDeviceChanged if
     * the device actually changed. The redundancy guard prevents firing the
     * delegate on every single key press of the same device type.
     *
     * @param NewDevice  The device family detected from the latest InputKey event.
     */
    void SetInputDevice(EVInputDeviceType NewDevice);

    /**
     * How many seconds the player has been holding Skip so far.
     * Incremented each Tick while bSkipHoldInProgress is true.
     * Reset to 0 when the button is released.
     */
    float SkipHoldElapsedSeconds = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // INPUT ACTION HANDLERS (bound in SetupInputComponent)
    // Each function is called by the Enhanced Input system when its action fires.
    // ─────────────────────────────────────────────────────────────────────

    // — Combat —
    void Handle_PrimaryAction(const FInputActionValue& Value);
    void Handle_ReactionAction(const FInputActionValue& Value);
    void Handle_QuickAction(const FInputActionValue& Value);
    void Handle_TriggerBurst(const FInputActionValue& Value);
    void Handle_SwitchRowForward(const FInputActionValue& Value);
    void Handle_SwitchRowBack(const FInputActionValue& Value);
    void Handle_SelectTarget(const FInputActionValue& Value);
    void Handle_ConfirmAction(const FInputActionValue& Value);
    void Handle_CancelAction(const FInputActionValue& Value);

    // — Exploration —
    void Handle_MoveForward(const FInputActionValue& Value);
    void Handle_MoveRight(const FInputActionValue& Value);
    void Handle_Interact(const FInputActionValue& Value);
    void Handle_OpenMenu(const FInputActionValue& Value);
    void Handle_OpenInventory(const FInputActionValue& Value);
    void Handle_OpenMap(const FInputActionValue& Value);
    void Handle_OpenSkillTree(const FInputActionValue& Value);

    // — Menu —
    void Handle_Navigate(const FInputActionValue& Value);
    void Handle_Confirm(const FInputActionValue& Value);
    void Handle_Cancel(const FInputActionValue& Value);
    void Handle_Back(const FInputActionValue& Value);

    // — Cutscene —

    /**
     * Called when the Skip button is first pressed (ETriggerEvent::Started).
     * Sets bSkipHoldInProgress so Tick starts accumulating SkipHoldElapsedSeconds.
     */
    void Handle_SkipCutsceneStarted(const FInputActionValue& Value);

    /**
     * Called when the Skip button is released before the threshold (ETriggerEvent::Canceled).
     * Resets hold state and fires OnSkipCutsceneCanceled.
     */
    void Handle_SkipCutsceneCanceled(const FInputActionValue& Value);

    /**
     * Called internally by Tick once SkipHoldElapsedSeconds >= CutsceneSkipHoldSeconds.
     * Fires OnSkipCutsceneConfirmed and resets hold state.
     */
    void ExecuteSkipCutscene();
};
