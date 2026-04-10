#include "VDamageNumberWidget.h"
#include "VHUD.h"       // GetElementColor() — authoritative element color table


// =============================================================================
// ACTIVATION
// =============================================================================

void UVDamageNumberWidget::ShowDamageNumber(
    int32 DamageValue,
    EVDamageNumberType Type,
    EVElementType Element,
    EVStatusEffect StatusEffectApplied)
{
    // Cache all display state before firing the Blueprint event.
    DisplayValue    = DamageValue;
    NumberType      = Type;
    HitElement      = Element;
    StatusApplied   = StatusEffectApplied;

    // Pre-compute the display color so Blueprint does not need a switch statement.
    // Priority: Critical overrides element → Healing overrides element → Null pulse → element.
    if (Type == EVDamageNumberType::Critical)
    {
        // CRIT numbers always use warm gold regardless of element.
        DisplayColor = GetCritColor();
    }
    else if (Type == EVDamageNumberType::Miss)
    {
        // Miss numbers always use grey.
        DisplayColor = GetMissColor();
    }
    else if (Type == EVDamageNumberType::Healing)
    {
        // Healing numbers always use green.
        DisplayColor = GetHealingColor();
    }
    else
    {
        // Normal hit and StatusApply use the element color from AVHUD's table.
        DisplayColor = AVHUD::GetElementColor(Element);
    }

    // Flag Null specifically so Blueprint can enable the pulse animation loop.
    bIsNullDamage = (Element == EVElementType::Null) &&
                    (Type != EVDamageNumberType::Healing) &&
                    (Type != EVDamageNumberType::Miss);

    // Notify Blueprint — it sets text, color, scale, and starts the float animation.
    OnDamageNumberReady();
}

void UVDamageNumberWidget::ReturnToPool()
{
    // Reset all state so the widget is clean when reused by the pool.
    DisplayValue    = 0;
    NumberType      = EVDamageNumberType::Normal;
    HitElement      = EVElementType::None;
    DisplayColor    = FLinearColor::White;
    bIsNullDamage   = false;
    StatusApplied   = EVStatusEffect::None;

    // Signal the pool manager that this widget is available for reuse.
    OnReadyForPool();
}


// =============================================================================
// COLOR LOOKUP
// =============================================================================

FLinearColor UVDamageNumberWidget::GetElementDisplayColor(EVElementType Element)
{
    // Delegates to AVHUD::GetElementColor() — single source of truth for all element
    // colors in the project (art direction § 4). Any future color change updates both
    // shield gems and damage numbers automatically.
    return AVHUD::GetElementColor(Element);
}

FLinearColor UVDamageNumberWidget::GetHealingColor()
{
    // Green HP bar start color from art direction § 4: #3A7A28
    // Converted to linear (not sRGB) for FLinearColor.
    return FLinearColor(0.054f, 0.228f, 0.024f);
}

FLinearColor UVDamageNumberWidget::GetCritColor()
{
    // Warm gold accent color from art direction § 4: #C4960A
    // Converted to linear for FLinearColor.
    return FLinearColor(0.588f, 0.345f, 0.002f);
}

FLinearColor UVDamageNumberWidget::GetMissColor()
{
    // Secondary text warm grey from art direction § 4: #9A9080
    // Converted to linear for FLinearColor.
    return FLinearColor(0.349f, 0.318f, 0.251f);
}
