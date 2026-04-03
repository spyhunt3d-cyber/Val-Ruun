#include "VTimeSubsystem.h"
#include "VGameConstants.h"
#include "Engine/World.h"
#include "TimerManager.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVTimeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Start at roughly 8 AM (Day zone) so the game begins in full daylight.
    // DayStartTime = 0.333 (8 AM in the 24-hour normalized scale).
    TimeOfDay      = ValdruunConstants::DayStartTime;
    DayNumber      = 1;
    PauseCount     = 0;
    PreviousTimeZone = EVTimeZone::Day;

    // Calculate how much normalized time to advance each tick.
    // TickIntervalSeconds ticks happen per real second, and we need to
    // cover one full day (0.0 to 1.0) in RealSecondsPerGameDay real seconds.
    // AdvancePerTick = TickInterval / TotalRealSecondsForOneDay
    TimeAdvancePerTick = TickIntervalSeconds / ValdruunConstants::RealSecondsPerGameDay;

    // Register a repeating timer that calls TickTime() at TickIntervalSeconds.
    // We use a timer rather than FTickableGameObject so we can pause/resume
    // the timer directly instead of managing bShouldTick state manually.
    UWorld* World = GetGameInstance()->GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVTimeSubsystem::Initialize  -  Could not get World. Time tick will not run."));
        return;
    }

    World->GetTimerManager().SetTimer(
        TimeTickHandle,
        this,
        &UVTimeSubsystem::TickTime,
        TickIntervalSeconds,
        /*bLoop=*/true);

    UE_LOG(LogTemp, Log,
        TEXT("UVTimeSubsystem: Initialized. Starting at Day %d, time %.3f (Day zone). "
             "Advance per tick: %.6f. Real seconds per game day: %.0f."),
        DayNumber,
        TimeOfDay,
        TimeAdvancePerTick,
        ValdruunConstants::RealSecondsPerGameDay);
}

void UVTimeSubsystem::Deinitialize()
{
    // Clear the timer to prevent ticks from firing after subsystem teardown.
    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (World && World->GetTimerManager().IsTimerActive(TimeTickHandle))
    {
        World->GetTimerManager().ClearTimer(TimeTickHandle);
    }

    Super::Deinitialize();
}


// =============================================================================
// PAUSE / RESUME
// =============================================================================

void UVTimeSubsystem::PauseTime()
{
    // Increment the pause count. Time only actually pauses when PauseCount
    // goes from 0 to 1  -  additional Pause calls just increment the count.
    PauseCount++;

    if (PauseCount == 1)
    {
        // First pause request  -  pause the timer.
        UWorld* World = GetGameInstance()->GetWorld();
        if (World)
        {
            World->GetTimerManager().PauseTimer(TimeTickHandle);
        }

        UE_LOG(LogTemp, Verbose,
            TEXT("UVTimeSubsystem: Time paused. (PauseCount = 1)"));
    }
    else
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVTimeSubsystem::PauseTime  -  Already paused. PauseCount = %d."),
            PauseCount);
    }
}

void UVTimeSubsystem::ResumeTime()
{
    if (PauseCount <= 0)
    {
        // Mismatched Resume call  -  no corresponding Pause was issued.
        UE_LOG(LogTemp, Warning,
            TEXT("UVTimeSubsystem::ResumeTime  -  Called with PauseCount already at 0. "
                 "Check for unmatched PauseTime/ResumeTime calls."));
        return;
    }

    PauseCount--;

    if (PauseCount == 0)
    {
        // All pause requests have been resolved  -  resume the timer.
        UWorld* World = GetGameInstance()->GetWorld();
        if (World)
        {
            World->GetTimerManager().UnPauseTimer(TimeTickHandle);
        }

        UE_LOG(LogTemp, Verbose,
            TEXT("UVTimeSubsystem: Time resumed. All pause requests cleared."));
    }
    else
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVTimeSubsystem::ResumeTime  -  Still paused by %d other system(s)."),
            PauseCount);
    }
}

bool UVTimeSubsystem::IsTimePaused() const
{
    return PauseCount > 0;
}


// =============================================================================
// QUERIES
// =============================================================================

float UVTimeSubsystem::GetTimeOfDay() const
{
    return TimeOfDay;
}

EVTimeZone UVTimeSubsystem::GetCurrentTimeZone() const
{
    return TimeToZone(TimeOfDay);
}

int32 UVTimeSubsystem::GetDayNumber() const
{
    return DayNumber;
}

void UVTimeSubsystem::GetTimeAsHourMinute(int32& OutHour, int32& OutMinute) const
{
    // TimeOfDay is normalized 0.0–1.0 representing 24 hours.
    // Multiply by 24 to get a fractional hour, then split into hour and minute.
    // e.g. TimeOfDay = 0.25  → FractionalHour = 6.0  → Hour 6, Minute 0 (6:00 AM)
    //      TimeOfDay = 0.333 → FractionalHour = 7.992 → Hour 7, Minute 59 (approx 8 AM)

    constexpr float HoursPerDay   = 24.0f;
    constexpr float MinutesPerHour = 60.0f;

    const float FractionalHour = TimeOfDay * HoursPerDay;
    OutHour   = static_cast<int32>(FractionalHour) % static_cast<int32>(HoursPerDay);
    OutMinute = static_cast<int32>((FractionalHour - FMath::FloorToFloat(FractionalHour)) * MinutesPerHour);
}

bool UVTimeSubsystem::IsDawn() const  { return TimeToZone(TimeOfDay) == EVTimeZone::Dawn;  }
bool UVTimeSubsystem::IsDay()  const  { return TimeToZone(TimeOfDay) == EVTimeZone::Day;   }
bool UVTimeSubsystem::IsDusk() const  { return TimeToZone(TimeOfDay) == EVTimeZone::Dusk;  }
bool UVTimeSubsystem::IsNight() const { return TimeToZone(TimeOfDay) == EVTimeZone::Night; }


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

void UVTimeSubsystem::SetTimeOfDay(float InTimeOfDay)
{
    // Clamp and store. Does not fire zone-change delegates to avoid
    // spurious transitions on load. The world will read the correct
    // zone state on the next normal tick.
    TimeOfDay        = FMath::Clamp(InTimeOfDay, 0.0f, 1.0f);
    PreviousTimeZone = TimeToZone(TimeOfDay);   // Sync so next tick doesn't fire a false transition.

    UE_LOG(LogTemp, Log,
        TEXT("UVTimeSubsystem: TimeOfDay restored to %.3f (%s zone)."),
        TimeOfDay,
        *StaticEnum<EVTimeZone>()->GetDisplayNameTextByValue(static_cast<int64>(PreviousTimeZone)).ToString());
}

void UVTimeSubsystem::SetDayNumber(int32 InDayNumber)
{
    if (InDayNumber < 1)
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVTimeSubsystem::SetDayNumber  -  DayNumber must be >= 1. Clamping to 1."));
        InDayNumber = 1;
    }

    DayNumber = InDayNumber;

    UE_LOG(LogTemp, Log,
        TEXT("UVTimeSubsystem: DayNumber restored to %d."),
        DayNumber);
}


// =============================================================================
// PRIVATE  -  TICK
// =============================================================================

void UVTimeSubsystem::TickTime()
{
    // Advance normalized time by the pre-calculated per-tick amount.
    TimeOfDay += TimeAdvancePerTick;

    // Detect midnight wrap (TimeOfDay crossing 1.0).
    if (TimeOfDay >= 1.0f)
    {
        TimeOfDay -= 1.0f;   // Wrap to [0.0, 1.0)
        DayNumber++;

        UE_LOG(LogTemp, Log,
            TEXT("UVTimeSubsystem: New day  -  Day %d begins."),
            DayNumber);

        // Notify systems that care about daily resets (VCityStanding, etc.)
        OnNewDay.Broadcast(DayNumber);
    }

    // Check for time zone boundary crossing.
    const EVTimeZone NewZone = TimeToZone(TimeOfDay);
    if (NewZone != PreviousTimeZone)
    {
        UE_LOG(LogTemp, Log,
            TEXT("UVTimeSubsystem: Time zone changed from %d to %d at time %.3f."),
            static_cast<int32>(PreviousTimeZone),
            static_cast<int32>(NewZone),
            TimeOfDay);

        OnTimezoneChanged.Broadcast(PreviousTimeZone, NewZone);
        PreviousTimeZone = NewZone;
    }
}

EVTimeZone UVTimeSubsystem::TimeToZone(float InTime) const
{
    // Map a normalized time value to the appropriate EVTimeZone.
    // Night wraps around midnight, so it covers two segments:
    //   Night segment A: NightStartTime (0.833) to 1.0
    //   Night segment B: 0.0 to DawnStartTime (0.25)
    //
    // All thresholds come from VGameConstants.h  -  no magic numbers here.

    if (InTime >= ValdruunConstants::NightStartTime)
    {
        return EVTimeZone::Night;   // 0.833 → 1.0
    }
    if (InTime >= ValdruunConstants::DuskStartTime)
    {
        return EVTimeZone::Dusk;    // 0.75 → 0.833
    }
    if (InTime >= ValdruunConstants::DayStartTime)
    {
        return EVTimeZone::Day;     // 0.333 → 0.75
    }
    if (InTime >= ValdruunConstants::DawnStartTime)
    {
        return EVTimeZone::Dawn;    // 0.25 → 0.333
    }

    // 0.0 → 0.25 is Night (post-midnight, before Dawn)
    return EVTimeZone::Night;
}
