#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VNullShieldVisualComponent.generated.h"

// Forward declarations
class UVBreakSystem;
class AVEnemyCharacter;

/**
 * EVNullShieldGemShape
 *
 * The geometric shape of each shield gem on screen.
 * Each element type gets a distinct shape so colorblind players can still
 * identify element types at a glance.
 *
 * Ordered to match EVElementType (Ice=0, Fire=1, Water=2, Earth=3,
 * Air=4, Light=5, Shadow=6, Null=7).
 *
 * Phase 64 — Combat Utility Systems
 */
UENUM(BlueprintType)
enum class EVNullShieldGemShape : uint8
{
    Pentagon        UMETA(DisplayName = "Pentagon"),         // Ice
    Triangle        UMETA(DisplayName = "Triangle"),         // Fire
    Wave            UMETA(DisplayName = "Wave / Crescent"),  // Water
    Square          UMETA(DisplayName = "Square"),           // Earth
    Circle          UMETA(DisplayName = "Circle"),           // Air
    StarEight       UMETA(DisplayName = "8-Point Star"),     // Light
    StarFour        UMETA(DisplayName = "4-Point Star"),     // Shadow
    DiamondHollow   UMETA(DisplayName = "Diamond Hollow"),   // Null
};


/**
 * FVShieldGemState
 *
 * Represents the current visual state of a single shield gem.
 * Blueprint iterates this array each tick to position and animate each gem.
 *
 * Phase 64 — Combat Utility Systems
 */
USTRUCT(BlueprintType)
struct VGAME_API FVShieldGemState
{
    GENERATED_BODY()

    /** Which element this layer guards against (determines color + shape). */
    UPROPERTY(BlueprintReadOnly, Category = "Shield")
    EVElementType ElementType = EVElementType::None;

    /** Geometric shape for this element — never changes once a layer is created. */
    UPROPERTY(BlueprintReadOnly, Category = "Shield")
    EVNullShieldGemShape Shape = EVNullShieldGemShape::Pentagon;

    /** Current tint color (changes to pulsing red during AllStaggered state). */
    UPROPERTY(BlueprintReadOnly, Category = "Shield")
    FLinearColor GemColor = FLinearColor::White;

    /**
     * Base element color (stored so we can restore it after stagger-pulse fades).
     * Blueprint reads ElementBaseColor to reset GemColor after the stagger animation.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Shield")
    FLinearColor ElementBaseColor = FLinearColor::White;

    /** When true, Blueprint plays the shatter animation and then removes this gem. */
    UPROPERTY(BlueprintReadOnly, Category = "Shield")
    bool bPlayShatterAnimation = false;

    /**
     * When true, all gems pulse bright red (enemy just entered Stagger state).
     * Blueprint drives a pulse animation from this — it does NOT auto-reset.
     * Call ClearStaggerPulse() after the pulse animation completes.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Shield")
    bool bStaggerPulse = false;

    /** Index of this gem in the original ShieldLayers array (for ordering on screen). */
    UPROPERTY(BlueprintReadOnly, Category = "Shield")
    int32 LayerIndex = 0;
};


/**
 * UVNullShieldVisualComponent
 *
 * Reads the VBreakSystem on an enemy character and emits visual state data
 * that Blueprint uses to display the Null Shield gem indicators in the combat HUD.
 *
 * VISUAL DESIGN:
 *   - Each shield layer = one gem on the enemy portrait or above the enemy actor.
 *   - Each element has a unique color AND a unique shape for accessibility.
 *   - When a layer breaks → the gem plays a shatter animation and disappears.
 *   - When all layers break (enemy staggers) → all remaining gems pulse red
 *     before disappearing.
 *   - Gems are displayed outermost-first (index 0 = leftmost/outermost layer).
 *
 * ELEMENT COLOR MAP (linear, approximate — Brenden adjusts in editor):
 *   Ice     — #A8D4F0 (pale blue)
 *   Fire    — #E87030 (ember orange)
 *   Water   — #3090A8 (teal blue)
 *   Earth   — #906030 (earthy brown)
 *   Air     — #D8E8F0 (pale sky)
 *   Light   — #F0D848 (warm gold)
 *   Shadow  — #4A2870 (deep violet)
 *   Null    — #E4E0E0 (pulsing silver-white)
 *   None    — White fallback
 *
 * This component attaches to AVEnemyCharacter. It does NOT tick by default.
 * Call RefreshGemStates() explicitly from the combat HUD each turn or when
 * a shield layer breaks (bind to VBreakSystem delegates for this).
 *
 * Phase 64 — Combat Utility Systems
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent), BlueprintType, Blueprintable)
class VGAME_API UVNullShieldVisualComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UVNullShieldVisualComponent();

    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


    // ─────────────────────────────────────────────────────────────────────
    // MAIN API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Rebuild GemStates from the current ShieldLayers array on VBreakSystem.
     * Call this:
     *   - At combat start (to show the initial gem layout).
     *   - After any shield layer breaks (bound to OnShieldLayerBroken delegate).
     *
     * Fires OnGemStatesUpdated so Blueprint can animate the new layout.
     */
    UFUNCTION(BlueprintCallable, Category = "Shield Visual")
    void RefreshGemStates();

    /**
     * Mark all current gems with bStaggerPulse=true and fire OnStaggerPulse.
     * Called automatically when VBreakSystem::OnStaggerApplied fires.
     *
     * Blueprint plays a red-pulse animation on all visible gems, then calls
     * ClearStaggerPulse() to return them to their element colors.
     */
    UFUNCTION(BlueprintCallable, Category = "Shield Visual")
    void TriggerStaggerPulse();

    /**
     * Reset all gem bStaggerPulse flags to false.
     * Blueprint calls this after the stagger-pulse animation completes.
     */
    UFUNCTION(BlueprintCallable, Category = "Shield Visual")
    void ClearStaggerPulse();


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current array of gem states.
     * Blueprint iterates this to position and draw each shield gem.
     * Array is ordered outermost-first (index 0 = first gem to break).
     */
    UFUNCTION(BlueprintPure, Category = "Shield Visual")
    const TArray<FVShieldGemState>& GetGemStates() const { return GemStates; }

    /**
     * Returns the number of active shield layers (gems currently visible).
     * Blueprint uses this to size the gem row widget.
     */
    UFUNCTION(BlueprintPure, Category = "Shield Visual")
    int32 GetActiveLayerCount() const { return GemStates.Num(); }

    /**
     * Returns true when the enemy has no shield layers remaining.
     * Blueprint uses this to hide the gem row entirely.
     */
    UFUNCTION(BlueprintPure, Category = "Shield Visual")
    bool IsShieldBroken() const { return GemStates.IsEmpty(); }

    /**
     * Returns the element color for a given element type.
     * Blueprint can call this for tooltips and other UI that needs element colors.
     */
    UFUNCTION(BlueprintPure, Category = "Shield Visual")
    static FLinearColor GetElementColor(EVElementType Element);

    /**
     * Returns the shield gem shape for a given element type.
     * Blueprint can call this to look up shapes without a component instance.
     */
    UFUNCTION(BlueprintPure, Category = "Shield Visual")
    static EVNullShieldGemShape GetElementShape(EVElementType Element);


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the gem state array is rebuilt (RefreshGemStates called).
     * Blueprint rebuilds the gem row widget from the new GemStates array.
     *
     * @param NewGemStates  The full updated array of gem states.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shield Visual")
    void OnGemStatesUpdated(const TArray<FVShieldGemState>& NewGemStates);

    /**
     * Fires when a layer just broke and its gem should shatter.
     * Blueprint plays the shatter particle + sound at the gem's screen position.
     *
     * @param BrokenElement  Which element shield just shattered.
     * @param LayerIndex     The index of the gem that broke.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shield Visual")
    void OnGemShattered(EVElementType BrokenElement, int32 LayerIndex);

    /**
     * Fires when TriggerStaggerPulse() is called.
     * Blueprint plays a full-row red-pulse animation across all visible gems.
     * When the animation completes, Blueprint calls ClearStaggerPulse().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Shield Visual")
    void OnStaggerPulseTriggered();


private:

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Current gem states, rebuilt each time RefreshGemStates() is called.
     * Ordered outermost-first (same as VBreakSystem::ShieldLayers index 0).
     */
    UPROPERTY()
    TArray<FVShieldGemState> GemStates;

    /** Cached pointer to the owner's VBreakSystem component. */
    UPROPERTY()
    TObjectPtr<UVBreakSystem> CachedBreakSystem;

    /**
     * Previous layer count, stored to detect which layer broke between refreshes.
     * When Num drops by 1, the outermost layer (index 0) broke.
     */
    int32 PreviousLayerCount = 0;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS
    // ─────────────────────────────────────────────────────────────────────

    /** Bound to VBreakSystem::OnStaggerApplied. Calls TriggerStaggerPulse(). */
    UFUNCTION()
    void HandleStaggerApplied();


    // ─────────────────────────────────────────────────────────────────────
    // PRIVATE HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build a FVShieldGemState for a single shield layer.
     *
     * @param Element     Which element this layer guards.
     * @param LayerIndex  Position in the ShieldLayers array (0 = outermost).
     */
    static FVShieldGemState BuildGemState(EVElementType Element, int32 LayerIndex);

    /** Stagger-pulse color: bright red applied to all gems during stagger. */
    static const FLinearColor StaggerPulseColor;
};
