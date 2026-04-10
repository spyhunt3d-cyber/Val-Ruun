#include "VPerformanceProfiler.h"
#include "VGameConstants.h"
#include "HAL/PlatformTime.h"

// CSV profiler header — provides FCsvProfiler::RecordCustomStat.
// The CSV profiler is always available in non-Test/non-Shipping builds;
// in Shipping it compiles to no-ops, so no #if guard is needed here.
#include "ProfilingDebugging/CsvProfiler.h"


// CSV category name used for all Valdruun performance stats.
// Appears as a column group in the Unreal Insights CSV export.
CSV_DEFINE_CATEGORY(Valdruun, true);


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVPerformanceProfiler::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Zero all samples so GetLastMs() returns 0.0 before the first EndMeasure().
    for (FVProfileSample& Sample : Samples)
    {
        Sample = FVProfileSample();
    }

    FrameCounter = 0;
}

void UVPerformanceProfiler::Deinitialize()
{
    // No teardown required — FCsvProfiler is owned by the engine and outlives subsystems.
    Super::Deinitialize();
}


// =============================================================================
// MEASURE API
// =============================================================================

void UVPerformanceProfiler::BeginMeasure(EVProfiledSystem System)
{
    const int32 Index = static_cast<int32>(System);
    if (Index < 0 || Index >= ProfiledSystemCount)
    {
        UE_LOG(LogTemp, Warning, TEXT("VPerformanceProfiler::BeginMeasure — invalid system index %d."), Index);
        return;
    }

    // Capture the platform cycle count at the start of this system's work.
    // FPlatformTime::Cycles64() is the highest-resolution timer available on all platforms.
    Samples[Index].StartCycles = FPlatformTime::Cycles64();
}

void UVPerformanceProfiler::EndMeasure(EVProfiledSystem System)
{
    const int32 Index = static_cast<int32>(System);
    if (Index < 0 || Index >= ProfiledSystemCount)
    {
        UE_LOG(LogTemp, Warning, TEXT("VPerformanceProfiler::EndMeasure — invalid system index %d."), Index);
        return;
    }

    FVProfileSample& Sample = Samples[Index];

    if (Sample.StartCycles == 0)
    {
        // BeginMeasure() was not called before EndMeasure(). Skip this sample.
        UE_LOG(LogTemp, Warning, TEXT("VPerformanceProfiler::EndMeasure — BeginMeasure() not called for '%s'. Sample skipped."),
            *GetSystemName(System));
        return;
    }

    // Convert cycle delta to milliseconds using the platform-calibrated cycle frequency.
    const uint64 EndCycles   = FPlatformTime::Cycles64();
    const double ElapsedMs   = FPlatformTime::ToMilliseconds64(EndCycles - Sample.StartCycles);

    // Update the single-frame value and the rolling window accumulator.
    Sample.LastMs          = ElapsedMs;
    Sample.WindowTotalMs  += ElapsedMs;
    ++Sample.WindowSampleCount;

    // Reset start so a missing BeginMeasure() on the next frame is detected.
    Sample.StartCycles = 0;

    // Advance the global frame counter. When the window is full, run budget checks.
    ++FrameCounter;
    if (FrameCounter >= ValdruunConstants::PerfBudgetCheckIntervalFrames)
    {
        CheckBudgets();
        FrameCounter = 0;
    }
}


// =============================================================================
// QUERIES
// =============================================================================

double UVPerformanceProfiler::GetLastMs(EVProfiledSystem System) const
{
    const int32 Index = static_cast<int32>(System);
    if (Index < 0 || Index >= ProfiledSystemCount)
    {
        return 0.0;
    }

    return Samples[Index].LastMs;
}

double UVPerformanceProfiler::GetBudgetMs(EVProfiledSystem System) const
{
    // Return the per-system budget from VGameConstants.
    // UIUpdate has no hard budget — return 0.0 to indicate "informational only".
    switch (System)
    {
    case EVProfiledSystem::CombatSystem:
        return static_cast<double>(ValdruunConstants::PerfBudgetCombatMs);

    case EVProfiledSystem::NPCSchedule:
        return static_cast<double>(ValdruunConstants::PerfBudgetNpcScheduleMs);

    case EVProfiledSystem::SpawnManager:
        return static_cast<double>(ValdruunConstants::PerfBudgetSpawnManagerMs);

    case EVProfiledSystem::UIUpdate:
        return 0.0; // No hard budget — tracked for visibility only.

    default:
        return 0.0;
    }
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVPerformanceProfiler::CheckBudgets()
{
    for (int32 i = 0; i < ProfiledSystemCount; ++i)
    {
        FVProfileSample& Sample = Samples[i];

        if (Sample.WindowSampleCount == 0)
        {
            // This system was not measured during this window — skip.
            continue;
        }

        // Compute the rolling average over the window.
        const double AverageMs   = Sample.WindowTotalMs / static_cast<double>(Sample.WindowSampleCount);
        const EVProfiledSystem S = static_cast<EVProfiledSystem>(i);
        const FString SystemName = GetSystemName(S);
        const double  BudgetMs   = GetBudgetMs(S);

        // Always write the stat to the CSV profiler so it appears in Insights even
        // when the budget is not exceeded.
        RecordCsvStat(SystemName, AverageMs);

        // Log a warning if the rolling average exceeds the budget (and a budget exists).
        if (BudgetMs > 0.0 && AverageMs > BudgetMs)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("VPerformanceProfiler: '%s' averaged %.3f ms over %d frames — "
                     "exceeds budget of %.1f ms. Investigate for performance regression."),
                *SystemName, AverageMs,
                ValdruunConstants::PerfBudgetCheckIntervalFrames,
                BudgetMs);
        }

        // Reset window accumulators for the next interval.
        Sample.WindowTotalMs      = 0.0;
        Sample.WindowSampleCount  = 0;
    }
}

void UVPerformanceProfiler::RecordCsvStat(const FString& StatName, double ValueMs)
{
    // FCsvProfiler::RecordCustomStat writes a named column into the current CSV capture.
    // The value is a float (UE's CSV API uses float, not double).
    // Category "Valdruun" is declared at the top of this file.
    FCsvProfiler::RecordCustomStat(
        *StatName,
        CSV_CATEGORY_INDEX(Valdruun),
        static_cast<float>(ValueMs),
        ECsvCustomStatOp::Set);
}

FString UVPerformanceProfiler::GetSystemName(EVProfiledSystem System)
{
    // Return a stable, CSV-safe name for each system.
    // These names appear as column headers in the CSV export and in log warnings.
    switch (System)
    {
    case EVProfiledSystem::CombatSystem:  return TEXT("CombatSystemTickMs");
    case EVProfiledSystem::NPCSchedule:  return TEXT("NPCScheduleUpdateMs");
    case EVProfiledSystem::SpawnManager:  return TEXT("SpawnManagerMs");
    case EVProfiledSystem::UIUpdate:      return TEXT("UIUpdateMs");
    default:                              return TEXT("UnknownSystemMs");
    }
}
