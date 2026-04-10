#include "VNullShieldVisualComponent.h"

#include "Combat/VBreakSystem.h"
#include "AI/VEnemyCharacter.h"


// =============================================================================
// STATIC DATA — Element color and shape tables
// =============================================================================

// Stagger-pulse color: vivid red applied over all gems when the enemy staggers.
const FLinearColor UVNullShieldVisualComponent::StaggerPulseColor = FLinearColor(1.0f, 0.1f, 0.1f, 1.0f);


// static
FLinearColor UVNullShieldVisualComponent::GetElementColor(EVElementType Element)
{
    // Palette chosen to be distinct under the most common forms of colour blindness.
    // Brenden should adjust values once the final art pass locks in kingdom/element colours.
    switch (Element)
    {
        case EVElementType::Ice:    return FLinearColor(0.659f, 0.831f, 0.941f, 1.0f); // #A8D4F0 pale blue
        case EVElementType::Fire:   return FLinearColor(0.910f, 0.439f, 0.188f, 1.0f); // #E87030 ember orange
        case EVElementType::Water:  return FLinearColor(0.188f, 0.565f, 0.659f, 1.0f); // #3090A8 teal blue
        case EVElementType::Earth:  return FLinearColor(0.565f, 0.376f, 0.188f, 1.0f); // #906030 earthy brown
        case EVElementType::Air:    return FLinearColor(0.847f, 0.910f, 0.941f, 1.0f); // #D8E8F0 pale sky
        case EVElementType::Light:  return FLinearColor(0.941f, 0.847f, 0.282f, 1.0f); // #F0D848 warm gold
        case EVElementType::Shadow: return FLinearColor(0.290f, 0.157f, 0.439f, 1.0f); // #4A2870 deep violet
        case EVElementType::Null:   return FLinearColor(0.894f, 0.878f, 0.878f, 1.0f); // #E4E0E0 silver-white
        default:                   return FLinearColor::White;
    }
}

// static
EVNullShieldGemShape UVNullShieldVisualComponent::GetElementShape(EVElementType Element)
{
    // Each element gets a distinct shape for accessibility (colorblind-friendly).
    switch (Element)
    {
        case EVElementType::Ice:    return EVNullShieldGemShape::Pentagon;
        case EVElementType::Fire:   return EVNullShieldGemShape::Triangle;
        case EVElementType::Water:  return EVNullShieldGemShape::Wave;
        case EVElementType::Earth:  return EVNullShieldGemShape::Square;
        case EVElementType::Air:    return EVNullShieldGemShape::Circle;
        case EVElementType::Light:  return EVNullShieldGemShape::StarEight;
        case EVElementType::Shadow: return EVNullShieldGemShape::StarFour;
        case EVElementType::Null:   return EVNullShieldGemShape::DiamondHollow;
        default:                   return EVNullShieldGemShape::Pentagon;
    }
}

// static
FVShieldGemState UVNullShieldVisualComponent::BuildGemState(EVElementType Element, int32 LayerIndex)
{
    FVShieldGemState State;

    State.ElementType     = Element;
    State.Shape           = GetElementShape(Element);
    State.ElementBaseColor = GetElementColor(Element);
    State.GemColor        = State.ElementBaseColor;   // Start at the element color.
    State.LayerIndex      = LayerIndex;
    // bPlayShatterAnimation and bStaggerPulse both default to false.

    return State;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

UVNullShieldVisualComponent::UVNullShieldVisualComponent()
{
    // Tick disabled by default — state is refreshed on demand (delegate-driven).
    PrimaryComponentTick.bCanEverTick = false;
}

void UVNullShieldVisualComponent::BeginPlay()
{
    Super::BeginPlay();

    // Find the VBreakSystem component on the owning enemy character.
    CachedBreakSystem = GetOwner()->FindComponentByClass<UVBreakSystem>();

    if (!IsValid(CachedBreakSystem))
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VNullShieldVisualComponent: No VBreakSystem found on '%s'. Gem display will be empty."),
               *GetOwner()->GetName());
        return;
    }

    // Bind to the stagger delegate so we can trigger the pulse animation automatically.
    CachedBreakSystem->OnStaggerApplied.AddDynamic(this, &UVNullShieldVisualComponent::HandleStaggerApplied);

    // Build the initial gem layout.
    RefreshGemStates();
}

void UVNullShieldVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Unbind the delegate to prevent calling into a destroyed VBreakSystem.
    if (IsValid(CachedBreakSystem))
    {
        CachedBreakSystem->OnStaggerApplied.RemoveDynamic(this, &UVNullShieldVisualComponent::HandleStaggerApplied);
    }

    Super::EndPlay(EndPlayReason);
}


// =============================================================================
// MAIN API
// =============================================================================

void UVNullShieldVisualComponent::RefreshGemStates()
{
    if (!IsValid(CachedBreakSystem))
    {
        UE_LOG(LogTemp, VeryVerbose,
               TEXT("VNullShieldVisualComponent: RefreshGemStates — no VBreakSystem cached. Skipping."));
        return;
    }

    const TArray<EVElementType>& Layers = CachedBreakSystem->ShieldLayers;

    // Detect which layer broke (if any) by comparing to the previous count.
    // VBreakSystem removes the outermost layer (index 0) when it breaks.
    if (Layers.Num() < PreviousLayerCount)
    {
        // A layer broke — fire the shatter event for the outermost gem.
        // The element that broke was previously at index 0 of GemStates.
        if (GemStates.IsValidIndex(0))
        {
            const EVElementType BrokenElement = GemStates[0].ElementType;
            OnGemShattered(BrokenElement, 0);

            UE_LOG(LogTemp, Log,
                   TEXT("VNullShieldVisualComponent: Layer broken — element %d shattered."),
                   static_cast<int32>(BrokenElement));
        }
    }

    // Rebuild GemStates from the current ShieldLayers array.
    GemStates.Reset();
    for (int32 i = 0; i < Layers.Num(); ++i)
    {
        GemStates.Add(BuildGemState(Layers[i], i));
    }

    PreviousLayerCount = Layers.Num();

    UE_LOG(LogTemp, VeryVerbose,
           TEXT("VNullShieldVisualComponent: Refreshed — %d shield layers remaining."),
           GemStates.Num());

    // Notify Blueprint to rebuild the gem row widget.
    OnGemStatesUpdated(GemStates);
}

void UVNullShieldVisualComponent::TriggerStaggerPulse()
{
    // Apply the stagger-pulse color to all current gems.
    for (FVShieldGemState& Gem : GemStates)
    {
        Gem.bStaggerPulse = true;
        Gem.GemColor      = StaggerPulseColor;
    }

    UE_LOG(LogTemp, Log,
           TEXT("VNullShieldVisualComponent: Stagger pulse triggered on '%s'."),
           *GetOwner()->GetName());

    // Blueprint plays the pulse animation.
    OnStaggerPulseTriggered();
}

void UVNullShieldVisualComponent::ClearStaggerPulse()
{
    // Restore each gem to its original element color.
    for (FVShieldGemState& Gem : GemStates)
    {
        Gem.bStaggerPulse = false;
        Gem.GemColor      = Gem.ElementBaseColor;
    }
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVNullShieldVisualComponent::HandleStaggerApplied()
{
    // All layers have broken — trigger the red pulse then refresh (gems disappear).
    TriggerStaggerPulse();

    // After the pulse animation, Blueprint should call RefreshGemStates().
    // The gem row will then be empty (no layers remain) and Blueprint hides it.
}
