/**
 * VInputMappingContext.h
 * Config/Input/VInputMappingContext.h
 *
 * DEFAULT INPUT MAPPING REFERENCE
 * ════════════════════════════════════════════════════════════════════════════
 *
 * This file documents the default key bindings for each Input Mapping Context
 * in Valdruun. It is a READ-ONLY reference for designers setting up the
 * UInputMappingContext assets in the Content Browser.
 *
 * The actual runtime bindings live in the UInputMappingContext DATA ASSETS in:
 *   Content/Input/IMC_Exploration.uasset
 *   Content/Input/IMC_Combat.uasset
 *   Content/Input/IMC_Menu.uasset
 *   Content/Input/IMC_Cutscene.uasset
 *
 * These assets must be assigned in:
 *   Content/Input/DA_VInputConfig.uasset  →  UVInputConfig DataAsset
 *
 * For context priorities see: Source/Valdruun/VGameConstants.h
 *   ValdruunConstants::InputPriorityExploration  = 0
 *   ValdruunConstants::InputPriorityCombat       = 0
 *   ValdruunConstants::InputPriorityMenu         = 10
 *   ValdruunConstants::InputPriorityCutscene     = 100
 *
 * For Input Action types see: Source/Valdruun/Input/VInputConfig.h
 *
 * ════════════════════════════════════════════════════════════════════════════
 * CONTEXT: IMC_Exploration   (priority 0 — baseline)
 * ════════════════════════════════════════════════════════════════════════════
 *
 *  Input Action       | Keyboard/Mouse            | Gamepad
 *  ───────────────────┼───────────────────────────┼──────────────────────────
 *  IA_MoveForward     | W / Up Arrow              | Left Stick Y (Axis 1D)
 *                     | S / Down Arrow (Negate)   |   (Negate modifier for back)
 *  IA_MoveRight       | D / Right Arrow           | Left Stick X (Axis 1D)
 *                     | A / Left Arrow (Negate)   |
 *  IA_Interact        | E                         | Face Button Bottom (A/Cross)
 *  IA_OpenMenu        | Escape / P                | Start / Options
 *  IA_OpenInventory   | I                         | D-Pad Left
 *  IA_OpenMap         | M                         | D-Pad Right
 *  IA_OpenSkillTree   | K                         | D-Pad Down
 *
 * NOTE on IA_MoveForward / IA_MoveRight:
 *   These are VALUE_TYPE_AXIS_1D actions. Use a "Negate" modifier on the
 *   S/Down and A/Left keys so they produce negative values.
 *   Gamepad: Left Stick Y naturally provides +1 (forward) / -1 (backward).
 *
 * ════════════════════════════════════════════════════════════════════════════
 * CONTEXT: IMC_Combat   (priority 0 — same as Exploration, never coexist)
 * ════════════════════════════════════════════════════════════════════════════
 *
 *  Input Action       | Keyboard/Mouse            | Gamepad
 *  ───────────────────┼───────────────────────────┼──────────────────────────
 *  IA_PrimaryAction   | J / Enter                 | Face Button Left (X/Square)
 *  IA_ReactionAction  | K                         | Face Button Top (Y/Triangle)
 *  IA_QuickAction     | L                         | Face Button Bottom (A/Cross)
 *  IA_TriggerBurst    | Spacebar                  | Right Trigger (RT/R2)
 *  IA_SwitchRowFwd    | W (combat)                | D-Pad Up
 *  IA_SwitchRowBack   | S (combat)                | D-Pad Down
 *  IA_SelectTarget    | Tab (next) /              | Left Stick X (Axis 2D)
 *                     | Shift+Tab (prev)          |
 *  IA_ConfirmAction   | Enter                     | Face Button Bottom (A/Cross)
 *  IA_CancelAction    | Backspace                 | Face Button Right (B/Circle)
 *
 * NOTE on IA_SelectTarget:
 *   VALUE_TYPE_AXIS_2D. Positive X = cycle forward through targets.
 *   Negative X = cycle backward. On keyboard, use +1.0 for Tab, -1.0 for Shift+Tab
 *   with a "Scalar" modifier on each key.
 *
 * ════════════════════════════════════════════════════════════════════════════
 * CONTEXT: IMC_Menu   (priority 10 — stacked on top of Exploration or Combat)
 * ════════════════════════════════════════════════════════════════════════════
 *
 *  Input Action  | Keyboard/Mouse        | Gamepad
 *  ──────────────┼───────────────────────┼──────────────────────────────────
 *  IA_Navigate   | Arrow Keys / WASD     | Left Stick (Axis 2D) or D-Pad
 *  IA_Confirm    | Enter / Spacebar      | Face Button Bottom (A/Cross)
 *  IA_Cancel     | Escape / Backspace    | Face Button Right (B/Circle)
 *  IA_Back       | Backspace / Q         | Face Button Right (B/Circle)
 *
 * NOTE on IA_Navigate:
 *   VALUE_TYPE_AXIS_2D. Use Swizzle Input Axis Values (YXZ) for gamepad D-Pad
 *   if D-Pad is mapped as separate Up/Down/Left/Right buttons.
 *   Up=+Y, Down=-Y, Right=+X, Left=-X.
 *
 * ════════════════════════════════════════════════════════════════════════════
 * CONTEXT: IMC_Cutscene   (priority 100 — replaces ALL other contexts)
 * ════════════════════════════════════════════════════════════════════════════
 *
 *  Input Action     | Keyboard/Mouse           | Gamepad
 *  ─────────────────┼──────────────────────────┼──────────────────────────────
 *  IA_SkipCutscene  | Escape (hold 3 seconds)  | B/Circle (hold 3 seconds)
 *
 * NOTE on IA_SkipCutscene:
 *   VALUE_TYPE_DIGITAL (boolean). No UE5 Hold trigger is used on the action
 *   itself — the 3-second timing is handled by AVValdruunPlayerController::Tick()
 *   using ValdruunConstants::CutsceneSkipHoldSeconds. The binding fires on
 *   ETriggerEvent::Started (button press) and ETriggerEvent::Canceled (release).
 *   VPlayerController accumulates elapsed time in Tick and fires
 *   OnSkipCutsceneConfirmed when the threshold is reached.
 *
 * ════════════════════════════════════════════════════════════════════════════
 * GAMEPAD LAYOUT SUMMARY (Xbox / PlayStation naming)
 * ════════════════════════════════════════════════════════════════════════════
 *
 *  Exploration:
 *    Left Stick      → Move (Forward + Strafe)
 *    A / Cross       → Interact
 *    Start / Options → Open Menu
 *    D-Pad Left      → Open Inventory
 *    D-Pad Right     → Open Map
 *    D-Pad Down      → Open Skill Tree
 *
 *  Combat (ATB+ turn actions):
 *    X / Square      → Primary Action
 *    Y / Triangle    → Reaction Action
 *    A / Cross       → Quick Action + Confirm
 *    B / Circle      → Cancel
 *    RT / R2         → Trigger Burst Phase
 *    D-Pad Up        → Switch Row Forward
 *    D-Pad Down      → Switch Row Back
 *    Left Stick      → Select Target (horizontal axis)
 *
 *  Menu:
 *    Left Stick / D-Pad → Navigate
 *    A / Cross          → Confirm
 *    B / Circle         → Cancel / Back
 *
 *  Cutscene:
 *    B / Circle (hold 3s) → Skip Cutscene
 *
 * ════════════════════════════════════════════════════════════════════════════
 * EDITOR SETUP CHECKLIST
 * ════════════════════════════════════════════════════════════════════════════
 *
 *  □ Create one UInputAction asset per action listed above (IA_ prefix).
 *  □ Set each action's Value Type:
 *      1D float:   MoveForward, MoveRight
 *      2D vector:  SelectTarget, Navigate
 *      bool:       All others (digital button presses)
 *  □ Create one UInputMappingContext per context (IMC_ prefix).
 *  □ Assign all IA_ → key/button mappings per the table above.
 *  □ Create DA_VInputConfig (VInputConfig DataAsset).
 *  □ Assign all IA_ assets and IMC_ assets in DA_VInputConfig.
 *  □ In BP_VPlayerController class defaults → InputConfig → DA_VInputConfig.
 *  □ In Project Settings → Maps & Modes → Player Controller → BP_VPlayerController.
 *  □ In Project Settings → Input → Default Input Component Class →
 *      VValdruunInputComponent.
 */
