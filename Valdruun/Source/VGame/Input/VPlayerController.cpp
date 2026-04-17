#include "VPlayerController.h"

// VValdruunInputComponent wraps UEnhancedInputComponent with safe binding helpers.
#include "Input/VValdruunInputComponent.h"

// FInputActionValue holds the value of a triggered input action
// (float for 1D, FVector2D for 2D, FVector for 3D actions).
#include "InputActionValue.h"

// The game constants namespace (ValdruunConstants::CutsceneSkipHoldSeconds, etc.)
#include "VGameConstants.h"


// ─────────────────────────────────────────────────────────────────────────────
// CONSTRUCTOR
// ─────────────────────────────────────────────────────────────────────────────

AVValdruunPlayerController::AVValdruunPlayerController()
{
    // Enable Tick so we can accumulate the cutscene skip hold time each frame.
    PrimaryActorTick.bCanEverTick = true;

}


// ─────────────────────────────────────────────────────────────────────────────
// APLAYERCONTROLLER LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void AVValdruunPlayerController::BeginPlay()
{
    Super::BeginPlay();

    // Start in Exploration mode  -  the player always begins in the open world.
    // Combat context is set by the BattleManager when a battle starts.
    SetInputContextExploration();
}

void AVValdruunPlayerController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // Accumulate skip hold time each frame while the player is holding the Skip button.
    if (bSkipHoldInProgress)
    {
        SkipHoldElapsedSeconds += DeltaTime;

        // Calculate progress as a 0.0–1.0 fraction of the required hold time.
        const float Progress = FMath::Clamp(
            SkipHoldElapsedSeconds / ValdruunConstants::CutsceneSkipHoldSeconds,
            0.0f, 1.0f);

        // Broadcast progress so VHUD can update the hold-ring indicator.
        OnSkipCutsceneHoldProgress.Broadcast(Progress);

        // Check if the player has held long enough to skip.
        if (SkipHoldElapsedSeconds >= ValdruunConstants::CutsceneSkipHoldSeconds)
        {
            ExecuteSkipCutscene();
        }
    }
}

void AVValdruunPlayerController::SetupInputComponent()
{
    // Pre-create our custom component so Super::SetupInputComponent() skips its
    // default UInputComponent creation (it guards with: if (InputComponent == nullptr)).
    InputComponent = NewObject<UVValdruunInputComponent>(this, TEXT("PC_InputComponent0"));
    InputComponent->RegisterComponent();

    Super::SetupInputComponent();

    // Validate that the InputConfig DataAsset has been set in the Blueprint defaults.
    // If null, all bindings are skipped  -  input will not work. This is a designer error.
    if (!InputConfig)
    {
        UE_LOG(LogTemp, Error,
            TEXT("AVValdruunPlayerController::SetupInputComponent  -  "
                 "InputConfig is null! Set the VInputConfig DataAsset on the "
                 "BP_VPlayerController Blueprint class defaults. No input will work."));
        return;
    }

    // Cast to our custom component (guaranteed to succeed because we set
    // InputComponentClass = UVValdruunInputComponent::StaticClass() in the constructor).
    UVValdruunInputComponent* VIC = CastChecked<UVValdruunInputComponent>(InputComponent);

    // ─────────────────────────────────────────────────────────────────────
    // COMBAT BINDINGS
    // ETriggerEvent::Started fires once on button press (digital actions).
    // ─────────────────────────────────────────────────────────────────────

    VIC->BindActionSafe(InputConfig->IA_PrimaryAction,
        ETriggerEvent::Started, this, &ThisClass::Handle_PrimaryAction);

    VIC->BindActionSafe(InputConfig->IA_ReactionAction,
        ETriggerEvent::Started, this, &ThisClass::Handle_ReactionAction);

    VIC->BindActionSafe(InputConfig->IA_QuickAction,
        ETriggerEvent::Started, this, &ThisClass::Handle_QuickAction);

    VIC->BindActionSafe(InputConfig->IA_TriggerBurst,
        ETriggerEvent::Started, this, &ThisClass::Handle_TriggerBurst);

    VIC->BindActionSafe(InputConfig->IA_SwitchRowForward,
        ETriggerEvent::Started, this, &ThisClass::Handle_SwitchRowForward);

    VIC->BindActionSafe(InputConfig->IA_SwitchRowBack,
        ETriggerEvent::Started, this, &ThisClass::Handle_SwitchRowBack);

    // SelectTarget uses ETriggerEvent::Triggered so it fires every frame while
    // the stick is held, allowing the player to scroll through targets continuously.
    VIC->BindActionSafe(InputConfig->IA_SelectTarget,
        ETriggerEvent::Triggered, this, &ThisClass::Handle_SelectTarget);

    VIC->BindActionSafe(InputConfig->IA_ConfirmAction,
        ETriggerEvent::Started, this, &ThisClass::Handle_ConfirmAction);

    VIC->BindActionSafe(InputConfig->IA_CancelAction,
        ETriggerEvent::Started, this, &ThisClass::Handle_CancelAction);


    // ─────────────────────────────────────────────────────────────────────
    // EXPLORATION BINDINGS
    // Movement uses ETriggerEvent::Triggered so it fires every frame while held.
    // ─────────────────────────────────────────────────────────────────────

    // Triggered fires each frame the axis is non-zero (stick held or key held).
    VIC->BindActionSafe(InputConfig->IA_MoveForward,
        ETriggerEvent::Triggered, this, &ThisClass::Handle_MoveForward);

    VIC->BindActionSafe(InputConfig->IA_MoveRight,
        ETriggerEvent::Triggered, this, &ThisClass::Handle_MoveRight);

    VIC->BindActionSafe(InputConfig->IA_Interact,
        ETriggerEvent::Started, this, &ThisClass::Handle_Interact);

    VIC->BindActionSafe(InputConfig->IA_OpenMenu,
        ETriggerEvent::Started, this, &ThisClass::Handle_OpenMenu);

    VIC->BindActionSafe(InputConfig->IA_OpenInventory,
        ETriggerEvent::Started, this, &ThisClass::Handle_OpenInventory);

    VIC->BindActionSafe(InputConfig->IA_OpenMap,
        ETriggerEvent::Started, this, &ThisClass::Handle_OpenMap);

    VIC->BindActionSafe(InputConfig->IA_OpenSkillTree,
        ETriggerEvent::Started, this, &ThisClass::Handle_OpenSkillTree);


    // ─────────────────────────────────────────────────────────────────────
    // MENU BINDINGS
    // Navigate fires Triggered (continuous for scroll-repeat feel).
    // ─────────────────────────────────────────────────────────────────────

    VIC->BindActionSafe(InputConfig->IA_Navigate,
        ETriggerEvent::Triggered, this, &ThisClass::Handle_Navigate);

    VIC->BindActionSafe(InputConfig->IA_Confirm,
        ETriggerEvent::Started, this, &ThisClass::Handle_Confirm);

    VIC->BindActionSafe(InputConfig->IA_Cancel,
        ETriggerEvent::Started, this, &ThisClass::Handle_Cancel);

    VIC->BindActionSafe(InputConfig->IA_Back,
        ETriggerEvent::Started, this, &ThisClass::Handle_Back);


    // ─────────────────────────────────────────────────────────────────────
    // CUTSCENE BINDINGS
    // Three events needed to implement the 3-second hold:
    //   Started    -  player pressed the button (begin accumulating time)
    //   Canceled   -  player released before threshold (abort)
    // The "confirmed" case is handled internally by Tick + ExecuteSkipCutscene.
    // ─────────────────────────────────────────────────────────────────────

    VIC->BindActionSafe(InputConfig->IA_SkipCutscene,
        ETriggerEvent::Started, this, &ThisClass::Handle_SkipCutsceneStarted);

    VIC->BindActionSafe(InputConfig->IA_SkipCutscene,
        ETriggerEvent::Canceled, this, &ThisClass::Handle_SkipCutsceneCanceled);

    // Also bind Completed (button released after reaching threshold) as a cancel guard.
    VIC->BindActionSafe(InputConfig->IA_SkipCutscene,
        ETriggerEvent::Completed, this, &ThisClass::Handle_SkipCutsceneCanceled);
}


// ─────────────────────────────────────────────────────────────────────────────
// CONTEXT SWITCHING
// ─────────────────────────────────────────────────────────────────────────────

void AVValdruunPlayerController::SetInputContextExploration()
{
    if (!InputConfig)
    {
        return;
    }

    // Remove all active contexts before switching to ensure a clean state.
    UVValdruunInputComponent::ClearAllMappingContexts(this);
    bMenuContextActive = false;

    // Add the Exploration context at baseline priority.
    UVValdruunInputComponent::AddMappingContext(
        this, InputConfig->IMC_Exploration, ValdruunConstants::InputPriorityExploration);

    // Phase 69: capture old context before overwriting, then broadcast so widgets
    // can show/hide reactively (VQuestTrackerWidget, VSubtitleWidget).
    const EVInputContext OldContext_Exploration = CurrentContext;
    CurrentContext = EVInputContext::Exploration;
    OnInputContextChanged.Broadcast(OldContext_Exploration, EVInputContext::Exploration);

    UE_LOG(LogTemp, Log,
        TEXT("AVValdruunPlayerController: Input context → Exploration."));
}

void AVValdruunPlayerController::SetInputContextCombat()
{
    if (!InputConfig)
    {
        return;
    }

    // Clear any previous context (usually Exploration) before switching.
    UVValdruunInputComponent::ClearAllMappingContexts(this);
    bMenuContextActive = false;

    // Add the Combat context. Same priority as Exploration (0)  -  they never coexist.
    UVValdruunInputComponent::AddMappingContext(
        this, InputConfig->IMC_Combat, ValdruunConstants::InputPriorityCombat);

    // Phase 69: capture-then-assign pattern — old context must be read BEFORE the write.
    const EVInputContext OldContext_Combat = CurrentContext;
    CurrentContext = EVInputContext::Combat;
    OnInputContextChanged.Broadcast(OldContext_Combat, EVInputContext::Combat);

    UE_LOG(LogTemp, Log,
        TEXT("AVValdruunPlayerController: Input context → Combat."));
}

void AVValdruunPlayerController::SetInputContextMenu()
{
    if (!InputConfig)
    {
        return;
    }

    // Stack the Menu context on top of whichever base context is active.
    // This does NOT remove Exploration or Combat  -  they remain in the stack
    // so they're automatically restored when ExitMenuContext() removes Menu.
    UVValdruunInputComponent::AddMappingContext(
        this, InputConfig->IMC_Menu, ValdruunConstants::InputPriorityMenu);

    bMenuContextActive = true;

    // Phase 69: CurrentContext is the base (Exploration/Combat) — broadcast that
    // Menu is now the effective context. No OldContext capture needed because
    // SetInputContextMenu does not modify CurrentContext.
    OnInputContextChanged.Broadcast(CurrentContext, EVInputContext::Menu);

    UE_LOG(LogTemp, Log,
        TEXT("AVValdruunPlayerController: Menu context stacked (base: %s)."),
        CurrentContext == EVInputContext::Combat ? TEXT("Combat") : TEXT("Exploration"));
}

void AVValdruunPlayerController::ExitMenuContext()
{
    if (!InputConfig || !bMenuContextActive)
    {
        return;
    }

    // Remove only the Menu layer  -  the base context (Exploration or Combat)
    // remains active underneath and immediately takes effect again.
    UVValdruunInputComponent::RemoveMappingContext(this, InputConfig->IMC_Menu);
    bMenuContextActive = false;

    // Phase 69: re-broadcast the base context so widgets know the menu closed.
    // Symmetric pair with SetInputContextMenu: (Menu → CurrentContext).
    OnInputContextChanged.Broadcast(EVInputContext::Menu, CurrentContext);

    UE_LOG(LogTemp, Log,
        TEXT("AVValdruunPlayerController: Menu context removed (returned to %s)."),
        CurrentContext == EVInputContext::Combat ? TEXT("Combat") : TEXT("Exploration"));
}

void AVValdruunPlayerController::SetInputContextCutscene()
{
    if (!InputConfig)
    {
        return;
    }

    // Remove ALL contexts  -  cutscene must block everything, including any open menus.
    UVValdruunInputComponent::ClearAllMappingContexts(this);
    bMenuContextActive = false;

    // Reset any in-progress skip hold so it doesn't carry over from a previous cutscene.
    bSkipHoldInProgress   = false;
    SkipHoldElapsedSeconds = 0.0f;

    // Add the Cutscene context at a very high priority.
    // Only IA_SkipCutscene is mapped in IMC_Cutscene so everything else is blocked.
    UVValdruunInputComponent::AddMappingContext(
        this, InputConfig->IMC_Cutscene, ValdruunConstants::InputPriorityCutscene);

    // Phase 69: capture-then-assign pattern, same as Exploration/Combat.
    const EVInputContext OldContext_Cutscene = CurrentContext;
    CurrentContext = EVInputContext::Cutscene;
    OnInputContextChanged.Broadcast(OldContext_Cutscene, EVInputContext::Cutscene);

    UE_LOG(LogTemp, Log,
        TEXT("AVValdruunPlayerController: Input context → Cutscene (all other input blocked)."));
}

EVInputContext AVValdruunPlayerController::GetCurrentInputContext() const
{
    return CurrentContext;
}


// ─────────────────────────────────────────────────────────────────────────────
// INPUT DEVICE DETECTION  (Phase 68 — Button Prompt System)
// ─────────────────────────────────────────────────────────────────────────────

EVInputDeviceType AVValdruunPlayerController::GetCurrentInputDevice() const
{
    // Returns the cached device family so VButtonPromptWidget can read the
    // initial state on NativeConstruct before any device-change event fires.
    return CurrentInputDevice;
}

void AVValdruunPlayerController::SetInputDevice(EVInputDeviceType NewDevice)
{
    // Guard: only broadcast if the device family actually changed.
    // InputKey() fires on EVERY key event — without this guard, the
    // OnInputDeviceChanged delegate would fire on every single key press,
    // causing all VButtonPromptWidgets to re-query their library redundantly.
    if (NewDevice == CurrentInputDevice) { return; }

    CurrentInputDevice = NewDevice;
    OnInputDeviceChanged.Broadcast(CurrentInputDevice);
}

bool AVValdruunPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
    // Detect which input device family this key event belongs to and update
    // all VButtonPromptWidgets via the OnInputDeviceChanged delegate.
    if (Params.Key.IsGamepadKey())
    {
        // Both Xbox and PlayStation gamepad keys report IsGamepadKey() == true.
        // Distinguish between them using the platform build flag — there is no
        // UE5 API to detect Xbox vs PS at the key level without platform SDKs.
        const EVInputDeviceType GamepadType = bIsPlayStationPlatform
            ? EVInputDeviceType::PlayStationGamepad
            : EVInputDeviceType::XboxGamepad;
        SetInputDevice(GamepadType);
    }
    else
    {
        // Any non-gamepad key (keyboard keys, mouse buttons) counts as
        // keyboard/mouse input. Mouse movement axes do not come through
        // InputKey, but digital mouse buttons do.
        SetInputDevice(EVInputDeviceType::KeyboardMouse);
    }

    // ALWAYS call and return Super::InputKey() — Enhanced Input processes
    // the actual action binding inside Super. Returning before Super would
    // silently break ALL player input (movement, combat, menus, cutscenes).
    return Super::InputKey(Params);
}

bool AVValdruunPlayerController::IsMenuContextActive() const
{
    return bMenuContextActive;
}


// ─────────────────────────────────────────────────────────────────────────────
// INPUT ACTION HANDLERS  -  COMBAT
// ─────────────────────────────────────────────────────────────────────────────

void AVValdruunPlayerController::Handle_PrimaryAction(const FInputActionValue& Value)
{
    OnPrimaryAction.Broadcast();
}

void AVValdruunPlayerController::Handle_ReactionAction(const FInputActionValue& Value)
{
    OnReactionAction.Broadcast();
}

void AVValdruunPlayerController::Handle_QuickAction(const FInputActionValue& Value)
{
    OnQuickAction.Broadcast();
}

void AVValdruunPlayerController::Handle_TriggerBurst(const FInputActionValue& Value)
{
    OnTriggerBurst.Broadcast();
}

void AVValdruunPlayerController::Handle_SwitchRowForward(const FInputActionValue& Value)
{
    // bForward = true means moving toward Vanguard (GDD § 3.3).
    OnSwitchRow.Broadcast(true);
}

void AVValdruunPlayerController::Handle_SwitchRowBack(const FInputActionValue& Value)
{
    // bForward = false means moving toward Rearguard.
    OnSwitchRow.Broadcast(false);
}

void AVValdruunPlayerController::Handle_SelectTarget(const FInputActionValue& Value)
{
    // IA_SelectTarget is mapped as a 2D axis in IMC_Combat.
    // Positive X = cycle to the next target, negative X = previous target.
    const FVector2D Axis = Value.Get<FVector2D>();
    OnSelectTarget.Broadcast(Axis);
}

void AVValdruunPlayerController::Handle_ConfirmAction(const FInputActionValue& Value)
{
    OnCombatConfirm.Broadcast();
}

void AVValdruunPlayerController::Handle_CancelAction(const FInputActionValue& Value)
{
    OnCombatCancel.Broadcast();
}


// ─────────────────────────────────────────────────────────────────────────────
// INPUT ACTION HANDLERS  -  EXPLORATION
// ─────────────────────────────────────────────────────────────────────────────

void AVValdruunPlayerController::Handle_MoveForward(const FInputActionValue& Value)
{
    // IA_MoveForward is a 1D float axis. Wrap in FVector2D.X for the delegate.
    const float Axis = Value.Get<float>();
    OnMoveForward.Broadcast(FVector2D(Axis, 0.0f));
}

void AVValdruunPlayerController::Handle_MoveRight(const FInputActionValue& Value)
{
    const float Axis = Value.Get<float>();
    OnMoveRight.Broadcast(FVector2D(Axis, 0.0f));
}

void AVValdruunPlayerController::Handle_Interact(const FInputActionValue& Value)
{
    OnInteract.Broadcast();
}

void AVValdruunPlayerController::Handle_OpenMenu(const FInputActionValue& Value)
{
    OnOpenMenu.Broadcast();
}

void AVValdruunPlayerController::Handle_OpenInventory(const FInputActionValue& Value)
{
    OnOpenInventory.Broadcast();
}

void AVValdruunPlayerController::Handle_OpenMap(const FInputActionValue& Value)
{
    OnOpenMap.Broadcast();
}

void AVValdruunPlayerController::Handle_OpenSkillTree(const FInputActionValue& Value)
{
    OnOpenSkillTree.Broadcast();
}


// ─────────────────────────────────────────────────────────────────────────────
// INPUT ACTION HANDLERS  -  MENU
// ─────────────────────────────────────────────────────────────────────────────

void AVValdruunPlayerController::Handle_Navigate(const FInputActionValue& Value)
{
    // IA_Navigate is mapped as a 2D axis in IMC_Menu.
    // X = horizontal, Y = vertical.
    const FVector2D Axis = Value.Get<FVector2D>();
    OnMenuNavigate.Broadcast(Axis);
}

void AVValdruunPlayerController::Handle_Confirm(const FInputActionValue& Value)
{
    OnMenuConfirm.Broadcast();
}

void AVValdruunPlayerController::Handle_Cancel(const FInputActionValue& Value)
{
    OnMenuCancel.Broadcast();
}

void AVValdruunPlayerController::Handle_Back(const FInputActionValue& Value)
{
    OnMenuBack.Broadcast();
}


// ─────────────────────────────────────────────────────────────────────────────
// INPUT ACTION HANDLERS  -  CUTSCENE
// ─────────────────────────────────────────────────────────────────────────────

void AVValdruunPlayerController::Handle_SkipCutsceneStarted(const FInputActionValue& Value)
{
    // The player just pressed the Skip button. Begin accumulating hold time in Tick.
    bSkipHoldInProgress   = true;
    SkipHoldElapsedSeconds = 0.0f;

    // Broadcast initial progress (0%) so VHUD shows the hold-ring immediately.
    OnSkipCutsceneHoldProgress.Broadcast(0.0f);
}

void AVValdruunPlayerController::Handle_SkipCutsceneCanceled(const FInputActionValue& Value)
{
    if (!bSkipHoldInProgress)
    {
        // Nothing to cancel  -  this can happen if the button was never fully pressed.
        return;
    }

    // Player released the Skip button before the threshold. Reset hold state.
    bSkipHoldInProgress   = false;
    SkipHoldElapsedSeconds = 0.0f;

    // Notify VHUD to hide the hold-progress ring.
    OnSkipCutsceneCanceled.Broadcast();
}

void AVValdruunPlayerController::ExecuteSkipCutscene()
{
    // The hold threshold has been reached. Fire the skip event and reset state.
    bSkipHoldInProgress   = false;
    SkipHoldElapsedSeconds = 0.0f;

    UE_LOG(LogTemp, Log,
        TEXT("AVValdruunPlayerController: Cutscene skip confirmed (%.1f s hold)."),
        ValdruunConstants::CutsceneSkipHoldSeconds);

    // The cinematic manager (level Blueprint) is bound to this delegate and will
    // stop the sequence when it fires.
    OnSkipCutsceneConfirmed.Broadcast();
}
