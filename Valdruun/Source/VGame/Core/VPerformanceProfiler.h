#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VPerformanceProfiler.generated.h"


/**
 * EVProfiledSystem
 *
 * Named systems whose per-frame cost is tracked by VPerformanceProfiler.
 * Adding a new system: add an enum value here and a matching budget constant
 * in VGameConstants.h (PerfBudget*Ms).
 */
UENUM(BlueprintType)
enum class EVProfiledSystem : uint8
{
    /** VCombatComponent + VDamageCalculator ticks. Budget: PerfBudgetCombatMs (2ms) */
    CombatSystem    UMETA(DisplayName = "Combat System"),

    /** NPC schedule polling (VNPCScheduleSubsystem). Budget: PerfBudgetNpcScheduleMs (1ms) */
    NPCSchedule     UMETA(DisplayName = "NPC Schedule"),

    /** VSpawnManager volume iteration. Budget: PerfBudgetSpawnManagerMs (0.5ms) */
    SpawnManager    UMETA(DisplayName = "Spawn Manager"),

    /** VInventoryWidget, VHUD, and active UMG widget tick. Budget: implicit (no separate constant) */
    UIUpdate        UMETA(DisplayName = "UI Update"),
};


/**
 * FVProfileSample
 *
 * A single per-system frame sample: start time, end time, and derived duration.
 * Stored per-frame so VPerformanceProfiler can aggregate over a check window
 * (PerfBudgetCheckIntervalFrames) before logging a budget warning.
 */
USTRUCT()
struct FVProfileSample
{
    GENERATED_BODY()

    /** Platform cycle count when BeginMeasure() was called for this system. */
    uint64 StartCycles = 0;

    /**
     * Last measured duration in milliseconds.
     * Updated by EndMeasure() via FPlatformTime::ToMilliseconds64(Cycles).
     */
    double LastMs = 0.0;

    /**
     * Running total of milliseconds across the current check window
     * (PerfBudgetCheckIntervalFrames frames). Divided by the window size
     * on each check to compute the rolling average.
     */
    double WindowTotalMs = 0.0;

    /** Number of samples accumulated in the current window. */
    int32 WindowSampleCount = 0;
};


/**
 * UVPerformanceProfiler
 *
 * A UGameInstanceSubsystem that instruments per-frame cost for named Valdruun systems
 * and writes results to UE5's CSV Profiler (Unreal Insights format).
 *
 * HOW IT WORKS
 * ─────────────
 * Systems bracket their work with BeginMeasure(System) / EndMeasure(System).
 * Every PerfBudgetCheckIntervalFrames (60) frames, VPerformanceProfiler computes
 * the rolling average and:
 *   1. Writes the value to the CSV profiler via FCsvProfiler::RecordCustomStat().
 *   2. Logs a UE_LOG(LogTemp, Warning) if the rolling average exceeds the budget.
 *
 * WHY NOT JUST USE UNREAL INSIGHTS?
 * ───────────────────────────────────
 * Insights is excellent for one-off profiling sessions. This system provides
 * CONTINUOUS monitoring that surfaces sustained regressions in automated builds
 * and long play sessions without requiring a profiling session to be open.
 * The CSV output can be parsed by automated test pipelines.
 *
 * BUDGETS (from VGameConstants.h — PerfBudget*Ms)
 * ─────────────────────────────────────────────────
 *   CombatSystem  — 2.0 ms
 *   NPCSchedule   — 1.0 ms
 *   SpawnManager  — 0.5 ms
 *
 * UIUpdate has no hard budget — it is tracked for visibility only.
 *
 * USAGE
 * ──────
 *   // At the start of the system's update:
 *   Profiler->BeginMeasure(EVProfiledSystem::CombatSystem);
 *
 *   // After the system's update:
 *   Profiler->EndMeasure(EVProfiledSystem::CombatSystem);
 *
 * Blueprint-callable for convenience, but C++ callers should use the
 * RAII scope helper UVProfileScope (defined in VPerformanceProfiler.cpp).
 *
 * Phase 56 — Technical Systems
 */
UCLASS()
class VGAME_API UVPerformanceProfiler : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Resets all samples and starts the CSV profiler category if not already active.
     * The "Valdruun" CSV category is used for all custom stats.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Stops CSV recording for the Valdruun category and clears sample state.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // MEASURE API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Mark the start of a system's work for this frame.
     * Call once per frame per system, BEFORE the system's main logic.
     *
     * Stores the current platform cycle count in the sample for the given system.
     * Re-entrant calls (BeginMeasure without a matching EndMeasure) overwrite the
     * start time — the previous measurement is discarded.
     *
     * @param System  The system to begin measuring.
     */
    UFUNCTION(BlueprintCallable, Category = "Performance")
    void BeginMeasure(EVProfiledSystem System);

    /**
     * Mark the end of a system's work and record the elapsed duration.
     * Call AFTER the system's main logic, matched to a prior BeginMeasure() call.
     *
     * Computes elapsed milliseconds since the last BeginMeasure() call and:
     *   1. Stores the value in LastMs for immediate query.
     *   2. Accumulates into the rolling window (WindowTotalMs / WindowSampleCount).
     *   3. If WindowSampleCount == PerfBudgetCheckIntervalFrames, runs CheckBudgets().
     *
     * No-op (with a warning) if BeginMeasure() was not called first this frame.
     *
     * @param System  The system to stop measuring (must match the prior BeginMeasure call).
     */
    UFUNCTION(BlueprintCallable, Category = "Performance")
    void EndMeasure(EVProfiledSystem System);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the most recent single-frame measurement for a system in milliseconds.
     * 0.0 if EndMeasure() has never been called for this system.
     *
     * @param System  The system to query.
     * @return        Last frame duration in ms.
     */
    UFUNCTION(BlueprintPure, Category = "Performance")
    double GetLastMs(EVProfiledSystem System) const;

    /**
     * Returns the budget (in ms) for a given system.
     * Used by UI overlays and automated tests to gate warnings.
     * Returns 0.0 for systems with no hard budget (UIUpdate).
     *
     * @param System  The system to query.
     * @return        Budget in milliseconds. 0 = no hard budget.
     */
    UFUNCTION(BlueprintPure, Category = "Performance")
    double GetBudgetMs(EVProfiledSystem System) const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Per-system sample data.
     * Indexed by static_cast<int32>(EVProfiledSystem) — matches the enum count.
     * Sized at compile time so there is no heap allocation per frame.
     */
    static constexpr int32 ProfiledSystemCount = 4; // Must match EVProfiledSystem count.
    FVProfileSample Samples[ProfiledSystemCount];

    /**
     * Shared frame counter incremented by every EndMeasure() call.
     * When it reaches PerfBudgetCheckIntervalFrames, CheckBudgets() runs
     * and the counter resets to 0.
     */
    int32 FrameCounter = 0;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Evaluates rolling averages against per-system budgets.
     * Called every PerfBudgetCheckIntervalFrames frames by EndMeasure().
     *
     * For each system that exceeds its budget:
     *   1. Logs UE_LOG(LogTemp, Warning) with system name and average ms.
     *   2. Writes the stat to FCsvProfiler via RecordCustomStat.
     *
     * Resets WindowTotalMs and WindowSampleCount for all systems after the check.
     */
    void CheckBudgets();

    /**
     * Writes one custom stat to the UE CSV profiler.
     * Wraps FCsvProfiler::RecordCustomStat() with the "Valdruun" category.
     *
     * @param StatName  Human-readable name for the column in the CSV output.
     * @param ValueMs   The value to record (in milliseconds).
     */
    void RecordCsvStat(const FString& StatName, double ValueMs);

    /**
     * Returns a display-friendly name for a profiled system.
     * Used in log messages and CSV stat names.
     *
     * @param System  The system to name.
     * @return        A non-empty string, e.g. "CombatSystem".
     */
    static FString GetSystemName(EVProfiledSystem System);
};
