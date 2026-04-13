#include "World/VDayNightVisualDriver.h"
#include "World/VTimeSubsystem.h"
#include "World/VZoneManager.h"
#include "World/VLeyLineSubsystem.h"
#include "Core/VGameEventDispatcher.h"
#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UVDayNightVisualDriver::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Bind to the time system so we cache time changes without ticking.
    if (UVTimeSubsystem* TimeSys = GetGameInstance()->GetSubsystem<UVTimeSubsystem>())
    {
        TimeSys->OnTimezoneChanged.AddDynamic(this, &UVDayNightVisualDriver::HandleTimezoneChanged);
        // Warm-up the cached values from current time (don't wait for first transition).
        CachedTimeOfDay = TimeSys->GetTimeOfDay();
        CachedTimeZone  = TimeSys->GetCurrentTimeZone();
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VDayNightVisualDriver: VTimeSubsystem not found — sky will use Dawn defaults."));
    }

    // Bind to zone transitions so we can update the kingdom and Nullrift level.
    if (UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
    {
        Dispatcher->OnZoneTransitioned.AddDynamic(this, &UVDayNightVisualDriver::HandleZoneTransitioned);
    }
}

void UVDayNightVisualDriver::Deinitialize()
{
    // Remove delegate bindings to prevent callbacks into a destroyed subsystem.
    if (UVTimeSubsystem* TimeSys = GetGameInstance()->GetSubsystem<UVTimeSubsystem>())
    {
        TimeSys->OnTimezoneChanged.RemoveDynamic(this, &UVDayNightVisualDriver::HandleTimezoneChanged);
    }
    if (UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
    {
        Dispatcher->OnZoneTransitioned.RemoveDynamic(this, &UVDayNightVisualDriver::HandleZoneTransitioned);
    }

    Super::Deinitialize();
}

// ─────────────────────────────────────────────────────────────────────────────
// Visual data queries (called from Blueprint Tick — keep allocation-free)
// ─────────────────────────────────────────────────────────────────────────────

float UVDayNightVisualDriver::GetSunAngle() const
{
    // Time-of-day is already 0.0=midnight, 0.5=noon in VTimeSubsystem convention.
    // Blueprint converts to degrees by multiplying by 360.
    return CachedTimeOfDay;
}

FLinearColor UVDayNightVisualDriver::GetSunColor() const
{
    // Step 1: base color from current timezone (hand-tuned palette from art direction).
    FLinearColor Color;
    switch (CachedTimeZone)
    {
        case EVTimeZone::Dawn:
            Color = FLinearColor(0.957f, 0.643f, 0.376f); // #F4A460 sandy warm
            break;
        case EVTimeZone::Day:
            Color = FLinearColor(1.000f, 0.980f, 0.941f); // #FFFAF0 near-neutral white
            break;
        case EVTimeZone::Dusk:
            Color = FLinearColor(1.000f, 0.388f, 0.278f); // #FF6347 tomato red-orange
            break;
        case EVTimeZone::Night:
            Color = FLinearColor(0.098f, 0.098f, 0.439f); // #191970 midnight blue
            break;
        default:
            Color = FLinearColor::White;
            break;
    }

    // Step 2: layer kingdom-specific override on top.
    ApplyKingdomColorOverride(Color);

    // Step 3: lerp toward grey based on current Nullrift corruption level.
    ApplyDesaturation(Color);

    return Color;
}

float UVDayNightVisualDriver::GetAmbientIntensity() const
{
    // Noxvael is an underground shadow realm — always near-dark regardless of time.
    if (CachedKingdom == EVKingdom::Noxvael)
    {
        return 0.05f;
    }

    // All other kingdoms lerp between night floor and noon ceiling.
    switch (CachedTimeZone)
    {
        case EVTimeZone::Night:
            return ValdruunConstants::DayNightAmbientIntensityNight;
        case EVTimeZone::Day:
            return ValdruunConstants::DayNightAmbientIntensityNoon;
        case EVTimeZone::Dawn:
            // Dawn is halfway up from night toward full day.
            return FMath::Lerp(ValdruunConstants::DayNightAmbientIntensityNight,
                               ValdruunConstants::DayNightAmbientIntensityNoon, 0.5f);
        case EVTimeZone::Dusk:
            // Dusk is a bit darker than dawn — sun is setting, not rising.
            return FMath::Lerp(ValdruunConstants::DayNightAmbientIntensityNight,
                               ValdruunConstants::DayNightAmbientIntensityNoon, 0.4f);
        default:
            return 0.5f;
    }
}

bool UVDayNightVisualDriver::GetMoonVisible() const
{
    // Moon only appears at night — Blueprint shows/hides the moon mesh.
    return (CachedTimeZone == EVTimeZone::Night);
}

float UVDayNightVisualDriver::GetStarIntensity() const
{
    // Stars only visible at night. Blueprint drives a star particle system intensity.
    return (CachedTimeZone == EVTimeZone::Night) ? 1.0f : 0.0f;
}

bool UVDayNightVisualDriver::GetAuroraActive() const
{
    // Aurora borealis: only in Rimvael (ice kingdom) at night.
    return (CachedTimeZone == EVTimeZone::Night && CachedKingdom == EVKingdom::Rimvael);
}

float UVDayNightVisualDriver::GetDesaturateMultiplier() const
{
    // Direct passthrough of cached Nullrift level.
    // At 0.0 = full color; at 1.0 = fully grey.
    return CachedNullriftLevel;
}

void UVDayNightVisualDriver::GetFullVisualState(float& OutSunAngle, FLinearColor& OutSunColor,
    float& OutAmbientIntensity, bool& OutMoonVisible,
    float& OutStarIntensity, float& OutDesaturateMultiplier) const
{
    // Pack all getters into one call — use this from Blueprint if you prefer a single node.
    OutSunAngle           = GetSunAngle();
    OutSunColor           = GetSunColor();
    OutAmbientIntensity   = GetAmbientIntensity();
    OutMoonVisible        = GetMoonVisible();
    OutStarIntensity      = GetStarIntensity();
    OutDesaturateMultiplier = GetDesaturateMultiplier();
}

void UVDayNightVisualDriver::NotifyZoneChanged(FName NewZoneID)
{
    if (NewZoneID.IsNone())
    {
        return;
    }

    // Update the kingdom from the zone manager so kingdom color overrides are correct.
    if (UVZoneManager* ZoneMgr = GetGameInstance()->GetSubsystem<UVZoneManager>())
    {
        if (const UVZoneData* ZoneData = ZoneMgr->GetZoneDataByID(NewZoneID))
        {
            CachedKingdom = ZoneData->Kingdom;
        }
    }

    // Update the Nullrift desaturation level for the new zone.
    if (UVLeyLineSubsystem* LeySys = GetGameInstance()->GetSubsystem<UVLeyLineSubsystem>())
    {
        CachedNullriftLevel = FMath::Clamp(LeySys->GetZoneNullriftLevel(NewZoneID), 0.0f, 1.0f);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Private delegate handlers
// ─────────────────────────────────────────────────────────────────────────────

void UVDayNightVisualDriver::HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone)
{
    // Called by VTimeSubsystem when the timezone transitions (e.g., Day → Dusk).
    // Also update the raw time-of-day for GetSunAngle().
    CachedTimeZone = NewZone;
    if (UVTimeSubsystem* TimeSys = GetGameInstance()->GetSubsystem<UVTimeSubsystem>())
    {
        CachedTimeOfDay = TimeSys->GetTimeOfDay();
    }
}

void UVDayNightVisualDriver::HandleZoneTransitioned(FName NewZone, FName PrevZone)
{
    // Called when VGameEventDispatcher fires OnZoneTransitioned.
    // Delegates to NotifyZoneChanged so blueprint can also call that directly.
    NotifyZoneChanged(NewZone);
}

// ─────────────────────────────────────────────────────────────────────────────
// Private color helpers
// ─────────────────────────────────────────────────────────────────────────────

void UVDayNightVisualDriver::ApplyKingdomColorOverride(FLinearColor& Color) const
{
    // Each override is a deliberate world-building choice from the art direction doc.
    switch (CachedKingdom)
    {
        case EVKingdom::Lumaveth:
            // Fae crystal kingdom — permanent golden hour, regardless of time of day.
            Color = FLinearColor(0.941f, 0.847f, 0.471f); // #F0D878
            break;

        case EVKingdom::Noxvael:
            // Underground shadow realm — multiply all sky color toward near-black.
            Color = Color * 0.1f;
            break;

        case EVKingdom::Embral:
            // Volcanic fire kingdom — blend 30% red-orange into whatever time color is active.
            Color = FLinearColor::LerpUsingHSV(Color,
                FLinearColor(1.0f, 0.384f, 0.173f), 0.3f);
            break;

        default:
            // All other kingdoms use the unmodified time-of-day color.
            break;
    }
}

void UVDayNightVisualDriver::ApplyDesaturation(FLinearColor& Color) const
{
    if (CachedNullriftLevel <= 0.0f)
    {
        // No Nullrift corruption — skip the lerp entirely.
        return;
    }

    // Lerp each channel toward 0.5 grey based on Nullrift level.
    // At 1.0 the world is fully desaturated (signalling maximum ley line corruption).
    const FLinearColor Grey(0.5f, 0.5f, 0.5f, Color.A);
    Color = FLinearColor::LerpUsingHSV(Color, Grey, CachedNullriftLevel * ValdruunConstants::DayNightNullriftDesaturateMax);
}
