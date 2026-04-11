#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"
#include "VKeyboardLayoutWidget.generated.h"

/**
 * FVKeyboardBindingDisplay
 *
 * One row in the keyboard layout overview.
 * Read-only reference — not used for rebinding (that is VKeybindMenuWidget).
 *
 * KeyName        — the physical key (e.g. "J", "Space", "Esc")
 * ActionDescription — what the key does in the given context
 * Category       — used by Blueprint to colour-code rows and group into sections
 *
 * Phase 71 — Hotbar & Control Layout
 */
USTRUCT(BlueprintType)
struct FVKeyboardBindingDisplay
{
    GENERATED_BODY()

    /** Display name of the physical key (e.g. "J", "1", "Space", "Esc"). */
    UPROPERTY(BlueprintReadOnly, Category = "Keyboard Layout")
    FText KeyName;

    /** What the key does in this context. */
    UPROPERTY(BlueprintReadOnly, Category = "Keyboard Layout")
    FText ActionDescription;

    /** Gameplay context group — used to colour-code rows in the layout grid. */
    UPROPERTY(BlueprintReadOnly, Category = "Keyboard Layout")
    EVKeybindCategory Category = EVKeybindCategory::Exploration;
};

/**
 * UVKeyboardLayoutWidget
 *
 * Full keyboard overview screen showing all default key assignments by context.
 * Shown under Settings → Controls → Keyboard tab as a reference panel.
 *
 * This widget is READ-ONLY. For keybind remapping, use VKeybindMenuWidget.
 *
 * Blueprint calls PopulateLayout() when the tab opens.
 * OnLayoutReady provides the full sorted array of FVKeyboardBindingDisplay rows.
 * Blueprint renders them grouped by Category with colour-coded headers.
 *
 * Phase 71 — Hotbar & Control Layout
 */
UCLASS(Abstract)
class VGAME_API UVKeyboardLayoutWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    /**
     * Build the full keyboard binding display list from the default action set
     * (sourced from VInputConfig IA_ action names) and fire OnLayoutReady.
     * Call this when the keyboard tab becomes visible.
     */
    UFUNCTION(BlueprintCallable, Category = "Keyboard Layout")
    void PopulateLayout();

    /**
     * Fired by PopulateLayout() with all keyboard binding rows.
     * Blueprint renders them as a 3-section layout:
     *   Exploration (green), Combat (red), Menu (blue) using EVKeybindCategory.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Keyboard Layout")
    void OnLayoutReady(const TArray<FVKeyboardBindingDisplay>& AllBindings);
};
