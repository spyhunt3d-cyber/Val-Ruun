#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/EngineTypes.h"
#include "VTimeSubsystem.generated.h"

/**
 * The four time-of-day zones in Valdruun (ARCHITECTURE.md §5).
 *
 * Used to gate quests, NPC behaviour, and enemy spawns.
 * Boundaries (normalized 0.0–1.0 where 0.0 = midnight, 0.5 = noon):
 *   Dawn  0.25 → 0.333
 *   Day   0.333 → 0.75
 *   Dusk  0.75 → 0.833
 *   Night 0.833 → 1.0 / 0.0 → 0.25  (wraps through midnight)
 */
UENUM(BlueprintType)
enum class EVTimeZone : uint8
{
    Dawn    UMETA(DisplayName = "Dawn"),    // Markets opening, dawn-only quests
    Day     UMETA(DisplayName = "Day"),     // Full activity, all shops open
    Dusk    UMETA(DisplayName = "Dusk"),    // Ferali prayers, Fae rituals
    Night   UMETA(DisplayName = "Night")   // Reduced NPCs, night encounters
};

// Broadcast when the time-of-day zone changes (e.g. Day → Dusk).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTimezoneChanged,
    EVTimeZone, OldZone, EVTimeZone, NewZone);

// Broadcast at midnight when a new in-game day begins.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNewDay, int32, DayNumber);

/**
 * UVTimeSubsystem
 *
 * A UGameInstanceSubsystem that drives the 24-minute real-time game day cycle.
 *
 * DAY CYCLE (ARCHITECTURE.md §5)
 * ─────────────────────────────────
 * TimeOfDay is a normalized float from 0.0 to 1.0:
 *   0.0  = Midnight (start of Night)
 *   0.25 = Dawn begins (6 AM)
 *   0.33 = Day begins  (8 AM)
 *   0.75 = Dusk begins (6 PM)
 *   0.83 = Night begins (8 PM)
 *
 * One full cycle = RealSecondsPerGameDay (1440 real seconds = 24 minutes).
 *
 * PAUSING
 * ────────
 * Time pauses during combat, cutscenes, menus, and dungeons.
 * Dungeons are "timeless" — no time passes inside them.
 * Call PauseTime() / ResumeTime() from the appropriate systems.
 *
 * TICKING
 * ────────
 * The subsystem uses a UE5 timer (FTimerHandle) rather than implementing
 * FTickableGameObject — this integrates cleanly with time pause/resume
 * and avoids per-frame overhead when time is paused.
 *
 * PERSISTENCE
 * ────────────
 * VSaveManager stores TimeOfDay and DayNumber in the save file.
 * Use SetTimeOfDay() and SetDayNumber() to restore them on load.
 *
 * GDD reference:       § 3.2 — Day/Night Cycle
 * ARCHITECTURE.md ref: § 5 — VTimeSubsystem
 */
UCLASS()
class VALDRUUN_API UVTimeSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the subsystem initializes. Sets up the repeating tick timer
     * that advances TimeOfDay each frame-equivalent interval.
     * Starts at 0.333 (morning of Day 1) so the game begins in daylight.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Called when the subsystem is being destroyed (e.g. returning to main menu).
     * Clears the tick timer.
     */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // PAUSE / RESUME
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Pause time advancement. Call when entering combat, a cutscene, a menu,
     * or a dungeon. Safe to call multiple times — only the first call takes effect.
     * Pause is reference-counted via PauseCount so multiple systems can pause.
     *
     * Matching ResumeTime() call required for each PauseTime() call.
     */
    UFUNCTION(BlueprintCallable, Category = "Time")
    void PauseTime();

    /**
     * Resume time advancement. Call when exiting combat, cutscene, menu, or dungeon.
     * Each ResumeTime() decrements PauseCount. Time only actually resumes when
     * PauseCount reaches 0 — this prevents one system's resume from unpausing
     * another system's pause.
     */
    UFUNCTION(BlueprintCallable, Category = "Time")
    void ResumeTime();

    /**
     * Returns true if time is currently paused (PauseCount > 0).
     */
    UFUNCTION(BlueprintPure, Category = "Time")
    bool IsTimePaused() const;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current normalized time of day (0.0 = midnight, 0.5 = noon).
     * Use this to drive sun angle, sky color, and ambient light intensity.
     */
    UFUNCTION(BlueprintPure, Category = "Time")
    float GetTimeOfDay() const;

    /**
     * Returns the current time-of-day zone (Dawn, Day, Dusk, Night).
     * VQuestManager checks this to gate time-sensitive quest triggers.
     */
    UFUNCTION(BlueprintPure, Category = "Time")
    EVTimeZone GetCurrentTimeZone() const;

    /**
     * Returns the current in-game day number (starts at 1).
     * Increments at midnight each time TimeOfDay wraps from ~1.0 to 0.0.
     */
    UFUNCTION(BlueprintPure, Category = "Time")
    int32 GetDayNumber() const;

    /**
     * Converts the current normalized TimeOfDay to a displayable hour and minute.
     * e.g. TimeOfDay = 0.25 → OutHour = 6, OutMinute = 0 (6:00 AM)
     *
     * @param OutHour    24-hour format (0–23).
     * @param OutMinute  Minute within the hour (0–59).
     */
    UFUNCTION(BlueprintPure, Category = "Time")
    void GetTimeAsHourMinute(int32& OutHour, int32& OutMinute) const;

    /** Convenience: returns true if the current zone is Dawn. */
    UFUNCTION(BlueprintPure, Category = "Time")
    bool IsDawn() const;

    /** Convenience: returns true if the current zone is Day. */
    UFUNCTION(BlueprintPure, Category = "Time")
    bool IsDay() const;

    /** Convenience: returns true if the current zone is Dusk. */
    UFUNCTION(BlueprintPure, Category = "Time")
    bool IsDusk() const;

    /** Convenience: returns true if the current zone is Night. */
    UFUNCTION(BlueprintPure, Category = "Time")
    bool IsNight() const;


    // ─────────────────────────────────────────────────────────────────────
    // SAVE / LOAD SUPPORT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Directly set the time of day. Used by VSaveManager to restore
     * the saved time when loading a game.
     * Clamped to [0.0, 1.0]. Does not fire zone-change delegates.
     *
     * @param InTimeOfDay  The normalized time to restore (0.0–1.0).
     */
    UFUNCTION(BlueprintCallable, Category = "Time")
    void SetTimeOfDay(float InTimeOfDay);

    /**
     * Directly set the day number. Used by VSaveManager on game load.
     *
     * @param InDayNumber  The day number to restore (must be >= 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Time")
    void SetDayNumber(int32 InDayNumber);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast whenever the time-of-day zone changes (Dawn→Day, Day→Dusk, etc.).
     * World actors and quest triggers listen to this.
     */
    UPROPERTY(BlueprintAssignable, Category = "Time")
    FOnTimezoneChanged OnTimezoneChanged;

    /**
     * Broadcast at midnight when a new in-game day starts.
     * VCityStanding uses this for daily event resets.
     */
    UPROPERTY(BlueprintAssignable, Category = "Time")
    FOnNewDay OnNewDay;


private:

    /** Normalized time of day (0.0 = midnight, 1.0 = next midnight). */
    UPROPERTY()
    float TimeOfDay = 0.333f;   // Start at ~8 AM (beginning of Day zone)

    /** How many in-game days have passed since the start of a new game. */
    UPROPERTY()
    int32 DayNumber = 1;

    /**
     * Reference count for pause requests. Time advances only when this is 0.
     * Incremented by PauseTime(), decremented by ResumeTime().
     * Using a count (not a bool) means multiple systems can pause independently
     * and time only resumes when ALL of them call ResumeTime().
     */
    UPROPERTY()
    int32 PauseCount = 0;

    /** The time zone active at the last tick — used to detect zone transitions. */
    UPROPERTY()
    EVTimeZone PreviousTimeZone = EVTimeZone::Day;

    /** Timer handle for the tick function that advances time each interval. */
    FTimerHandle TimeTickHandle;

    /**
     * How often (in real seconds) we advance TimeOfDay.
     * Advancing by 1 tick every TickIntervalSeconds covers one full day in
     * RealSecondsPerGameDay seconds total.
     */
    static constexpr float TickIntervalSeconds = 0.1f;   // 10 ticks per real second

    /**
     * The amount TimeOfDay advances each tick.
     * = TickIntervalSeconds / RealSecondsPerGameDay
     * Calculated once in Initialize() to avoid per-tick division.
     */
    float TimeAdvancePerTick = 0.0f;

    /**
     * The actual tick function registered with the timer.
     * Advances TimeOfDay, wraps at 1.0, fires delegates on zone change.
     */
    UFUNCTION()
    void TickTime();

    /**
     * Convert a normalized time-of-day float to its EVTimeZone.
     * Used internally to detect zone boundaries each tick.
     *
     * @param InTime  Normalized time (0.0–1.0).
     * @return        The zone that time falls within.
     */
    EVTimeZone TimeToZone(float InTime) const;
};
