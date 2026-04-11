#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"                       // EVInputDeviceType (Phase 68)
#include "VButtonPromptLibrary.generated.h"


/**
 * FVButtonIconSet
 *
 * One icon set per input device family. Keys are action names ("Confirm",
 * "Cancel", "Interact", "PrimaryAction", etc.) — these must match the
 * ActionName property set on each VButtonPromptWidget instance in UMG.
 *
 * Supported action name convention (fill all three icon sets with the same keys):
 *   "Confirm"         — the universal confirm button (A / Cross / Enter)
 *   "Cancel"          — the universal cancel button (B / Circle / Escape)
 *   "Interact"        — world interaction (E / Square)
 *   "PrimaryAction"   — combat primary action
 *   "ReactionAction"  — combat reaction (guard, parry, dodge)
 *   "QuickAction"     — combat quick action (item, reposition)
 *   "TriggerBurst"    — burst phase trigger
 *   "SwitchRowForward"  — row-switch toward Vanguard
 *   "SwitchRowBack"     — row-switch toward Rearguard
 *   "OpenMenu"        — open the pause menu
 *   "OpenInventory"   — open the inventory screen
 *   "OpenMap"         — open the world map
 *
 * Phase 68 — Button Prompt System
 */
USTRUCT(BlueprintType)
struct FVButtonIconSet
{
    GENERATED_BODY()

    /**
     * ActionName → icon texture mapping.
     * Add one entry per action that any VButtonPromptWidget will display.
     * Missing keys log a Warning and return nullptr (no crash).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icons")
    TMap<FName, TObjectPtr<UTexture2D>> ActionIcons;
};


/**
 * UVButtonPromptLibrary
 *
 * A DataAsset holding all button icon textures for the three supported input
 * device families. Create one asset: DA_ButtonPromptLibrary.
 *
 * VButtonPromptWidget queries this DataAsset at NativeConstruct (for the
 * initial icon) and on every device change (via OnInputDeviceChanged from
 * AVValdruunPlayerController) to get the correct icon for its ActionName.
 * The swap is instantaneous — no animation, per GDD § 564–566.
 *
 * SETUP
 * ──────
 * 1. Create DA_ButtonPromptLibrary in Content/UI/ButtonPrompts/.
 * 2. Fill in ActionIcons for all three device sets using the key convention
 *    in FVButtonIconSet above.
 * 3. Assign DA_ButtonPromptLibrary to BP_VButtonPromptWidget::PromptLibrary
 *    in its Class Defaults (applied to every instance), or set it per-instance
 *    in UMG if different screens use different libraries.
 *
 * PLATFORM SUPPORT
 * ─────────────────
 * To ship a PlayStation build, set bIsPlayStationPlatform = true on
 * BP_VPlayerController's Class Defaults. VButtonPromptWidget will then
 * use PlayStationGamepadIcons instead of XboxGamepadIcons.
 * To support both from the same binary, swap the DataAsset reference at
 * runtime — no code changes required.
 *
 * GDD reference: § 15 — Button Prompt System
 * Phase 68 — Button Prompt System
 */
UCLASS(BlueprintType)
class VGAME_API UVButtonPromptLibrary : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // ICON SETS (one per device family)
    // ─────────────────────────────────────────────────────────────────────

    /** Icons for keyboard and mouse input (WASD, Space, E, mouse buttons, etc.). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icons | Keyboard")
    FVButtonIconSet KeyboardMouseIcons;

    /** Icons for Xbox gamepad (A, B, X, Y, LB, RB, LT, RT, D-pad, etc.). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icons | Xbox")
    FVButtonIconSet XboxGamepadIcons;

    /** Icons for PlayStation gamepad (Cross, Circle, Square, Triangle, L1, R1, etc.). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icons | PlayStation")
    FVButtonIconSet PlayStationGamepadIcons;


    // ─────────────────────────────────────────────────────────────────────
    // QUERY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the icon texture for the given device type and action name.
     * Returns nullptr if the library is not configured or the action name
     * has no entry in the matching icon set.
     * Logs a Warning on nullptr so missing icons are visible in PIE.
     *
     * @param DeviceType  Which device family to query (KeyboardMouse / Xbox / PlayStation).
     * @param ActionName  The action to look up — must match a key in ActionIcons
     *                    (e.g. "Confirm", "Interact", "PrimaryAction").
     * @return            The icon texture, or nullptr if not configured.
     */
    UFUNCTION(BlueprintPure, Category = "Button Prompts")
    UTexture2D* GetIcon(EVInputDeviceType DeviceType, FName ActionName) const;
};
