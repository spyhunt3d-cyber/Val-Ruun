#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VTypes.h"         // EVElementType, EVStatusEffect
#include "VDamageNumberWidget.generated.h"

/**
 * EVDamageNumberType
 *
 * Classifies the combat event a floating number represents.
 * Blueprint reads this to choose the correct text style (font size, color, style).
 */
UENUM(BlueprintType)
enum class EVDamageNumberType : uint8
{
    /** Standard physical or elemental hit. */
    Normal      UMETA(DisplayName = "Normal"),

    /** Critical hit — rendered larger (DamageNumberCritScaleMultiplier) and gold. */
    Critical    UMETA(DisplayName = "Critical"),

    /** Complete miss — grey italic "MISS" text, no damage value shown. */
    Miss        UMETA(DisplayName = "Miss"),

    /** HP restoration from a heal skill or item. */
    Healing     UMETA(DisplayName = "Healing"),

    /** Status effect name shown briefly when a new effect is applied. */
    StatusApply UMETA(DisplayName = "Status Applied"),
};


/**
 * UVDamageNumberWidget
 *
 * A short-lived UUserWidget that displays a single floating combat number
 * (or status effect name) rising from the hit location and fading out.
 *
 * LIFECYCLE
 * ─────────
 * 1. The battle manager (or skill resolver) calls ShowDamageNumber() with
 *    the hit value, type, and element.
 * 2. C++ populates all UPROPERTYs and fires OnDamageNumberReady so Blueprint
 *    can set the correct text block content and color immediately.
 * 3. Blueprint plays the float+fade animation. The total animation must finish
 *    in DamageNumberFloatDuration (1.5s) — Blueprint is responsible for this timing.
 * 4. At animation end, Blueprint calls ReturnToPool() which fires OnReadyForPool
 *    so the pool manager can reclaim the widget.
 *
 * OBJECT POOL
 * ───────────
 * Each widget is expensive to construct. Use an object pool (Blueprint or C++)
 * to pre-spawn N instances and reuse them. When a pool instance is needed,
 * call ShowDamageNumber(); when it finishes, call ReturnToPool().
 * Never destroy these widgets manually — always return them to the pool.
 *
 * COLOR TABLE (art direction § 4)
 * ─────────────────────────────────
 *   Physical (None) : White        #FFFFFF
 *   Fire            : Orange-red   #E87030
 *   Ice             : Pale blue    #A8D4F0
 *   Water           : Teal         #3090A8
 *   Earth           : Brown-gold   #906030
 *   Air             : White-silver #D8E8F0
 *   Light           : Warm yellow  #F0D848
 *   Shadow          : Purple       #4A2870
 *   Null            : Silver-white #E4E0E0  (pulsing)
 *   Healing         : Green        #3A7A28
 *   CRIT            : Gold         #C4960A  (replaces element color)
 *   MISS            : Grey         #9A9080  (italic)
 *
 * GDD reference: § 3.2 — Combat Feedback
 * Phase 55
 */
UCLASS(Abstract)
class VGAME_API UVDamageNumberWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // ACTIVATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate this widget and fire OnDamageNumberReady for Blueprint to render.
     * Call this immediately after acquiring the widget from the object pool.
     *
     * For Miss events, DamageValue is ignored — Blueprint shows "MISS" text.
     * For StatusApply events, DamageValue is ignored — StatusEffectApplied drives text.
     *
     * @param DamageValue          Raw damage or heal amount to display. 0 = not shown.
     * @param Type                 Classification of the hit (Normal, Crit, Miss, etc.).
     * @param Element              Element that was used; drives the text color.
     * @param StatusEffectApplied  For StatusApply type: which status was applied.
     *                             Ignored for all other types.
     */
    UFUNCTION(BlueprintCallable, Category = "Damage Number")
    void ShowDamageNumber(int32 DamageValue,
                          EVDamageNumberType Type,
                          EVElementType Element,
                          EVStatusEffect StatusEffectApplied = EVStatusEffect::None);

    /**
     * Called by Blueprint when the float+fade animation completes.
     * Fires OnReadyForPool so the pool manager can reclaim this widget instance.
     * Do NOT call this before the animation finishes — it will clip the display.
     */
    UFUNCTION(BlueprintCallable, Category = "Damage Number")
    void ReturnToPool();


    // ─────────────────────────────────────────────────────────────────────
    // COLOR LOOKUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the display color for a given element type.
     * Blueprint calls this to set text color on OnDamageNumberReady.
     * Color table matches art direction § 4 and AVHUD::GetElementColor().
     * Healing overrides all element colors — pass EVElementType::None for heals
     * and check bIsHealing separately.
     *
     * @param Element   The element whose color to look up.
     * @return          FLinearColor in linear (not sRGB) space.
     */
    UFUNCTION(BlueprintPure, Category = "Damage Number")
    static FLinearColor GetElementDisplayColor(EVElementType Element);

    /**
     * Returns the healing text color (green, art direction § 4).
     * Blueprint uses this when NumberType == Healing, regardless of element.
     */
    UFUNCTION(BlueprintPure, Category = "Damage Number")
    static FLinearColor GetHealingColor();

    /**
     * Returns the CRIT text color (warm gold, art direction § 4).
     * Blueprint uses this when NumberType == Critical, overriding the element color.
     */
    UFUNCTION(BlueprintPure, Category = "Damage Number")
    static FLinearColor GetCritColor();

    /**
     * Returns the MISS text color (grey, art direction § 4).
     * Blueprint uses this when NumberType == Miss.
     */
    UFUNCTION(BlueprintPure, Category = "Damage Number")
    static FLinearColor GetMissColor();


    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (read by Blueprint in OnDamageNumberReady)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The damage or heal amount to display.
     * 0 for Miss and StatusApply types — Blueprint should hide the number text.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Number")
    int32 DisplayValue = 0;

    /**
     * Classification of this combat event.
     * Blueprint switches on this to choose text style and animation.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Number")
    EVDamageNumberType NumberType = EVDamageNumberType::Normal;

    /**
     * The element of the hit. Drives DisplayColor via GetElementDisplayColor().
     * For heals: EVElementType::None — Blueprint checks NumberType == Healing instead.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Number")
    EVElementType HitElement = EVElementType::None;

    /**
     * The pre-computed display color for this number.
     * Set by ShowDamageNumber() — Blueprint does not need to call GetElementDisplayColor().
     * CRIT and Healing types always override the element color.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Number")
    FLinearColor DisplayColor = FLinearColor::White;

    /**
     * True when NumberType == Null — Blueprint triggers the silver-white pulse
     * animation instead of the standard static color.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Number")
    bool bIsNullDamage = false;

    /**
     * For StatusApply type only: which status effect was just applied.
     * Blueprint converts this to a localized status name string for display.
     * EVStatusEffect::None for all other number types.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Damage Number")
    EVStatusEffect StatusApplied = EVStatusEffect::None;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT IMPLEMENTABLE EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by ShowDamageNumber() after all UPROPERTY fields are populated.
     * Blueprint reads DisplayValue, NumberType, DisplayColor, etc. and sets up
     * the text block content, color, and scale before playing the float animation.
     *
     * CRIT numbers: multiply the text render scale by DamageNumberCritScaleMultiplier.
     * Miss numbers: display the localized string "MISS" in italic at DisplayColor.
     * Null numbers: enable the pulse loop animation on the text block's color.
     * StatusApply: display the localized name of StatusApplied (no number).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Damage Number")
    void OnDamageNumberReady();

    /**
     * Fired by ReturnToPool() after the float animation is complete.
     * The pool manager binds this to know when to reclaim the widget.
     * Blueprint should NOT do any additional work after calling ReturnToPool().
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Damage Number")
    void OnReadyForPool();
};
