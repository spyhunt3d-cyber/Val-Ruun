#include "UI/VRadialMenuWidget.h"

#include "UI/VHotbarComponent.h"
#include "VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// Open / Close
// ─────────────────────────────────────────────────────────────────────────────

void UVRadialMenuWidget::OpenRadial(UVHotbarComponent* HotbarComponent)
{
    if (!HotbarComponent)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VRadialMenuWidget: OpenRadial — HotbarComponent is null. Radial will not populate."));
        return;
    }

    CachedComponent = HotbarComponent;

    // Build 8 sectors from the current hotbar state.
    Sectors.Reset(ValdruunConstants::HotbarSlotCount);

    for (int32 i = 0; i < ValdruunConstants::HotbarSlotCount; ++i)
    {
        const FVHotbarSlot& Slot = HotbarComponent->GetSlot(i);

        FVRadialSector Sector;
        Sector.SectorIndex = i;
        Sector.SlotType    = Slot.SlotType;
        Sector.SlotID      = Slot.SlotID;
        Sector.bIsActive   = false;

        // Build a short display label based on slot type.
        // Blueprint replaces this with the actual skill/item name from the DataAsset.
        switch (Slot.SlotType)
        {
        case EVHotbarSlotType::Empty:
            Sector.DisplayLabel = NSLOCTEXT("VRadialMenu", "EmptySlot", "—");
            break;
        case EVHotbarSlotType::Skill:
            // Slot ID is shown; Blueprint overlays the actual skill name.
            Sector.DisplayLabel = FText::FromName(Slot.SlotID);
            break;
        case EVHotbarSlotType::Item:
            Sector.DisplayLabel = FText::FromName(Slot.SlotID);
            break;
        case EVHotbarSlotType::Weapon:
            if (i == ValdruunConstants::HotbarWeaponSlot1Index)
            {
                Sector.DisplayLabel = NSLOCTEXT("VRadialMenu", "PrimaryWeapon", "Primary");
            }
            else
            {
                Sector.DisplayLabel = NSLOCTEXT("VRadialMenu", "SecondaryWeapon", "Secondary");
            }
            break;
        default:
            Sector.DisplayLabel = NSLOCTEXT("VRadialMenu", "Unknown", "?");
            break;
        }

        Sectors.Add(Sector);
    }

    bIsOpen              = true;
    HighlightedSectorIndex = -1;

    OnRadialOpened(Sectors);
}

void UVRadialMenuWidget::CloseRadial(bool bConfirmed)
{
    bIsOpen = false;

    const int32 ConfirmedSector = bConfirmed ? HighlightedSectorIndex : -1;
    HighlightedSectorIndex = -1;

    // NOTE: Blueprint must restore time dilation in the OnRadialClosed handler:
    //   UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f)
    OnRadialClosed(ConfirmedSector, bConfirmed);
}

// ─────────────────────────────────────────────────────────────────────────────
// Input
// ─────────────────────────────────────────────────────────────────────────────

void UVRadialMenuWidget::NotifyAnalogInput(FVector2D StickInput)
{
    if (!bIsOpen)
    {
        return;
    }

    const int32 NewSector = ComputeSectorFromInput(StickInput);

    if (NewSector != HighlightedSectorIndex)
    {
        HighlightedSectorIndex = NewSector;
        OnSectorHighlighted(NewSector);
    }
}

void UVRadialMenuWidget::NotifyConfirmInput()
{
    if (!bIsOpen)
    {
        return;
    }

    CloseRadial(true);
}

// ─────────────────────────────────────────────────────────────────────────────
// Sector Computation
// ─────────────────────────────────────────────────────────────────────────────

int32 UVRadialMenuWidget::ComputeSectorFromInput(FVector2D StickInput) const
{
    // Below dead zone → cancel sector (index 7).
    if (StickInput.Size() < RadialDeadZone)
    {
        return 7;
    }

    // Compute the clockwise angle from 12 o'clock (positive Y axis).
    // FMath::Atan2 returns the angle from the positive X axis, so we rotate
    // 90° by using Atan2(-X, Y) to shift 0° to the top of the circle.
    const float AngleRad = FMath::Atan2(-StickInput.X, StickInput.Y);

    // Convert to degrees in [0°, 360°).
    float AngleDeg = FMath::RadiansToDegrees(AngleRad);
    if (AngleDeg < 0.0f)
    {
        AngleDeg += 360.0f;
    }

    // Divide into 8 equal 45° arcs starting at 12 o'clock.
    // Sector 0 = [337.5°, 22.5°), sector 1 = [22.5°, 67.5°), etc.
    // Add half a sector offset so the boundary sits between sectors.
    const float SectorSize = 360.0f / 8.0f;                          // 45°
    const int32 Sector     = static_cast<int32>(
        (AngleDeg + SectorSize * 0.5f) / SectorSize) % 8;

    return Sector;
}

// ─────────────────────────────────────────────────────────────────────────────
// NativeTick
// ─────────────────────────────────────────────────────────────────────────────

void UVRadialMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    // No per-frame C++ logic needed — analog input is pushed via NotifyAnalogInput().
    // Tick remains overridden to satisfy Blueprint tick requirements.
}
