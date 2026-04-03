#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VInputConfig.generated.h"

// Forward declarations — UInputAction and UInputMappingContext live in EnhancedInput.
class UInputAction;
class UInputMappingContext;


/**
 * EVInputContext
 *
 * The four mutually-exclusive input contexts in Valdruun.
 * VPlayerController tracks which context is active and switches between them
 * as the game state changes. See VPlayerController.h for switching rules.
 *
 *   Exploration — movement, interaction, menu shortcuts
 *   Combat      — turn actions, row switching, target selection
 *   Menu        — navigation, confirm, cancel (stacked on top of base context)
 *   Cutscene    — all input blocked except SkipCutscene (3-second hold)
 *
 * GDD reference: §§ 2.1, 3.1 — Navigation and Combat action economy
 */
UENUM(BlueprintType)
enum class EVInputContext : uint8
{
    None        UMETA(DisplayName = "None"),
    Exploration UMETA(DisplayName = "Exploration"),
    Combat      UMETA(DisplayName = "Combat"),
    Menu        UMETA(DisplayName = "Menu"),
    Cutscene    UMETA(DisplayName = "Cutscene")
};


/**
 * UVInputConfig
 *
 * A DataAsset that holds references to every UInputAction and
 * UInputMappingContext asset used in the game.
 *
 * HOW TO USE
 * ───────────
 * 1. Create a UVInputConfig asset in the Content Browser (right-click →
 *    Miscellaneous → Data Asset → VInputConfig).
 * 2. In the asset, assign all Input Actions and Mapping Contexts
 *    you created in the editor.
 * 3. Set the asset reference on VPlayerController's InputConfig property
 *    via the Blueprint class defaults or the level's Player Controller override.
 *
 * WHY A DATA ASSET?
 * ──────────────────
 * Using a DataAsset means no hard-coded asset paths in C++. All wiring happens
 * in the editor. This also makes it easy to swap entire control schemes for
 * testing without touching code.
 *
 * INPUT ACTION NAMING CONVENTION
 * ────────────────────────────────
 * All input action assets should be named IA_<ActionName> in the Content Browser.
 * All mapping context assets should be named IMC_<ContextName>.
 *
 * GDD reference:       §§ 3.1, 3.3, 13 — ATB+ Economy, Positioning, Accessibility
 * ARCHITECTURE.md ref: § 1 — Player Controller
 */
UCLASS()
class VALDRUUN_API UVInputConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // COMBAT INPUT ACTIONS
    // Active only while CombatContext is loaded.
    // These actions drive the ATB+ turn economy (GDD § 3.1).
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Execute the character's Primary Action this turn.
     * GDD § 3.1: each character gets 1 Primary Action per turn
     * (attack, skill, or spell).
     * KB/Mouse: J or Enter. Gamepad: X / Square.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Combat")
    TObjectPtr<UInputAction> IA_PrimaryAction;

    /**
     * Execute the character's Reaction Action this turn.
     * GDD § 3.1: 1 Reaction Action per turn (guard, parry, dodge).
     * Can be saved and used during an enemy's turn for a counter.
     * KB/Mouse: K. Gamepad: Y / Triangle.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Combat")
    TObjectPtr<UInputAction> IA_ReactionAction;

    /**
     * Execute the character's Quick Action this turn.
     * GDD § 3.1: 1 Quick Action per turn (item, reposition, off-hand ability).
     * KB/Mouse: L. Gamepad: A / Cross.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Combat")
    TObjectPtr<UInputAction> IA_QuickAction;

    /**
     * Manually trigger Burst Phase when the Burst Bar is full (100).
     * GDD § 3.1: player decides WHEN to spend their full Burst Bar.
     * KB/Mouse: Spacebar. Gamepad: Right Trigger (RT / R2).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Combat")
    TObjectPtr<UInputAction> IA_TriggerBurst;

    /**
     * Move the party one row forward (Rearguard→Mid→Vanguard).
     * GDD § 3.3: costs the Quick Action for that turn.
     * KB/Mouse: W (in combat). Gamepad: D-Pad Up.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Combat")
    TObjectPtr<UInputAction> IA_SwitchRowForward;

    /**
     * Move the party one row back (Vanguard→Mid→Rearguard).
     * GDD § 3.3: costs the Quick Action for that turn.
     * KB/Mouse: S (in combat). Gamepad: D-Pad Down.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Combat")
    TObjectPtr<UInputAction> IA_SwitchRowBack;

    /**
     * Cycle through available targets during the target selection phase.
     * Returns an FVector2D: positive X = next target, negative X = previous target.
     * KB/Mouse: Tab (next) / Shift+Tab (previous). Gamepad: Left Stick.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Combat")
    TObjectPtr<UInputAction> IA_SelectTarget;

    /**
     * Confirm the currently highlighted action or target.
     * Shared with MENU context at a lower priority.
     * KB/Mouse: Enter. Gamepad: A / Cross.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Combat")
    TObjectPtr<UInputAction> IA_ConfirmAction;

    /**
     * Cancel the current action or back out of a selection.
     * KB/Mouse: Backspace. Gamepad: B / Circle.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Combat")
    TObjectPtr<UInputAction> IA_CancelAction;


    // ─────────────────────────────────────────────────────────────────────
    // EXPLORATION INPUT ACTIONS
    // Active only while ExplorationContext is loaded (outside combat).
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Move the character forward / backward on the world axis.
     * This is a float (1D) axis action. Positive = forward, negative = backward.
     * KB/Mouse: W/S or Up/Down arrow. Gamepad: Left Stick Y-axis.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Exploration")
    TObjectPtr<UInputAction> IA_MoveForward;

    /**
     * Strafe the character left / right on the world axis.
     * This is a float (1D) axis action. Positive = right, negative = left.
     * KB/Mouse: A/D or Left/Right arrow. Gamepad: Left Stick X-axis.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Exploration")
    TObjectPtr<UInputAction> IA_MoveRight;

    /**
     * Interact with the world object the player is facing.
     * Triggers dialogue, item pickup, door opening, waystone activation, etc.
     * KB/Mouse: E or F. Gamepad: A / Cross.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Exploration")
    TObjectPtr<UInputAction> IA_Interact;

    /**
     * Open the pause menu (VPauseMenuWidget).
     * KB/Mouse: Escape or P. Gamepad: Start / Options.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Exploration")
    TObjectPtr<UInputAction> IA_OpenMenu;

    /**
     * Open the inventory screen (VInventoryWidget).
     * KB/Mouse: I. Gamepad: D-Pad Left.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Exploration")
    TObjectPtr<UInputAction> IA_OpenInventory;

    /**
     * Open the world map (VWorldMapWidget).
     * KB/Mouse: M. Gamepad: D-Pad Right.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Exploration")
    TObjectPtr<UInputAction> IA_OpenMap;

    /**
     * Open the skill tree (VSkillTreeWidget).
     * KB/Mouse: K. Gamepad: D-Pad Down.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Exploration")
    TObjectPtr<UInputAction> IA_OpenSkillTree;


    // ─────────────────────────────────────────────────────────────────────
    // MENU INPUT ACTIONS
    // Active when MenuContext is stacked on top of the base context.
    // These actions drive all UI navigation — widget Blueprint binds them.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Navigate through a menu grid or list.
     * Returns a FVector2D: X = horizontal, Y = vertical.
     * KB/Mouse: Arrow keys or WASD. Gamepad: Left Stick or D-Pad.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Menu")
    TObjectPtr<UInputAction> IA_Navigate;

    /**
     * Confirm the highlighted menu option.
     * KB/Mouse: Enter or Space. Gamepad: A / Cross.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Menu")
    TObjectPtr<UInputAction> IA_Confirm;

    /**
     * Cancel the current menu operation or dismiss a dialog.
     * KB/Mouse: Escape or Backspace. Gamepad: B / Circle.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Menu")
    TObjectPtr<UInputAction> IA_Cancel;

    /**
     * Navigate back one level in the menu hierarchy.
     * Equivalent to Cancel in most contexts, but semantically distinct.
     * KB/Mouse: Backspace or Q. Gamepad: B / Circle (second press after Cancel).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Menu")
    TObjectPtr<UInputAction> IA_Back;


    // ─────────────────────────────────────────────────────────────────────
    // CUTSCENE INPUT ACTIONS
    // Active only while CutsceneContext is loaded.
    // All other actions are blocked during cutscenes.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Skip the current cutscene.
     * GDD § 13 — Accessibility: must be held for CutsceneSkipHoldSeconds (3.0s)
     * to prevent accidental skips. A hold-progress indicator is shown in the HUD.
     * KB/Mouse: Hold Escape (3 seconds). Gamepad: Hold B / Circle (3 seconds).
     *
     * IMPORTANT: This action should have an ETriggerEvent::Started binding for
     * the "begin hold" indicator, and the VPlayerController uses a FTimerHandle
     * to fire after ValdruunConstants::CutsceneSkipHoldSeconds = 3.0f seconds.
     * If the player releases early, the timer is cleared.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input Actions | Cutscene")
    TObjectPtr<UInputAction> IA_SkipCutscene;


    // ─────────────────────────────────────────────────────────────────────
    // INPUT MAPPING CONTEXTS
    // One context per game mode. Only one base context is active at a time.
    // Menu context can be layered on top (see VInputMappingContext.h for priorities).
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Input context for free-roam exploration outside of combat.
     * Contains: MoveForward, MoveRight, Interact, OpenMenu, OpenInventory,
     *           OpenMap, OpenSkillTree.
     * Priority: ValdruunConstants::InputPriorityExploration (0).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mapping Contexts")
    TObjectPtr<UInputMappingContext> IMC_Exploration;

    /**
     * Input context for ATB+ turn-based combat.
     * Contains: PrimaryAction, ReactionAction, QuickAction, TriggerBurst,
     *           SwitchRowForward, SwitchRowBack, SelectTarget, ConfirmAction, CancelAction.
     * Priority: ValdruunConstants::InputPriorityCombat (0).
     * Note: Combat and Exploration share priority 0 because they never coexist.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mapping Contexts")
    TObjectPtr<UInputMappingContext> IMC_Combat;

    /**
     * Input context for all menu screens (inventory, skill tree, map, pause, etc.).
     * Contains: Navigate, Confirm, Cancel, Back.
     * Priority: ValdruunConstants::InputPriorityMenu (10) — stacks on top of
     * the active base context so menu input is captured first.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mapping Contexts")
    TObjectPtr<UInputMappingContext> IMC_Menu;

    /**
     * Input context active during all cutscenes.
     * Contains ONLY SkipCutscene — all other input is intentionally absent.
     * Priority: ValdruunConstants::InputPriorityCutscene (100) — dominates all other contexts.
     * This context REPLACES all other contexts (none are stacked beneath it).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mapping Contexts")
    TObjectPtr<UInputMappingContext> IMC_Cutscene;
};
