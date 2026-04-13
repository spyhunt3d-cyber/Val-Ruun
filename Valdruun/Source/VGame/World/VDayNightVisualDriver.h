#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "World/VTimeSubsystem.h"
#include "VTypes.h"
#include "VDayNightVisualDriver.generated.h"

/**
 * UVDayNightVisualDriver
 *
 * C++→Blueprint bridge for day/night sky visual data (Phase 81).
 *
 * WHY THIS EXISTS
 * ───────────────
 * VTimeSubsystem tracks game time but never touches UE5 rendering objects
 * (sky sphere, directional light, sky atmosphere). This subsystem converts
 * the normalized 0.0–1.0 time-of-day into visual values (sun angle, sky color,
 * ambient intensity) that Blueprint actors can apply to those objects each tick.
 *
 * C++ provides the data; Blueprint owns the sky sphere, directional light,
 * and any moon/star particle systems. This intentional split means rendering
 * setup can change in Blueprint without touching any C++ code.
 *
 * INTENDED BLUEPRINT USAGE
 * ─────────────────────────
 * Create BP_DayNightController in each playable level.
 * In its Tick function, call:
 *   GetSunAngle(), GetSunColor(), GetAmbientIntensity(), GetMoonVisible(), GetStarIntensity()
 * and feed results to the sky sphere actor and directional light.
 *
 * KINGDOM OVERRIDES
 * ──────────────────
 * Certain kingdoms apply permanent tints regardless of time:
 *   Lumaveth:  all sun colors → perpetual golden hour (#F0D878)
 *   Noxvael:   ambient always 0.05 (underground shadow realm — near-dark)
 *   Embral:    red-orange tint blended 30% into all time colors
 *   Rimvael:   GetAuroraActive() returns true during Night timezone
 *
 * NULLRIFT VISUAL OVERRIDE
 * ─────────────────────────
 * GetDesaturateMultiplier() returns [0.0, 1.0] where 0.0 = full color,
 * 1.0 = fully grey. Blueprint multiplies color outputs by (1 - DesaturateMultiplier)
 * or drives a post-process volume desaturation parameter.
 *
 * GDD reference: Phase 81
 */
UCLASS()
class VGAME_API UVDayNightVisualDriver : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // ─────────────────────────────────────────────────────────────────────
    // VISUAL DATA QUERIES — call from Blueprint Tick
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Sun position angle [0.0, 1.0] where 0.0 = midnight, 0.5 = noon.
     * Blueprint converts to degrees: Angle * 360.0 = rotation for directional light.
     * Kingdom overrides do NOT change this value — sun arc is always accurate.
     */
    UFUNCTION(BlueprintPure, Category = "DayNight")
    float GetSunAngle() const;

    /**
     * Sky / directional light color for the current time and active kingdom.
     *   Dawn:  #F4A460 (sandy brown warm)
     *   Noon:  #FFFAF0 (floral white, near-neutral)
     *   Dusk:  #FF6347 (tomato red-orange)
     *   Night: #191970 (midnight blue)
     * Kingdom overrides applied after:
     *   Lumaveth:  all times → #F0D878 (permanent golden hour)
     *   Embral:    red-orange tint blended 30%
     *   Noxvael:   color multiplied to near-black (0.1 scale)
     * Nullrift desaturation is applied last via GetDesaturateMultiplier().
     */
    UFUNCTION(BlueprintPure, Category = "DayNight")
    FLinearColor GetSunColor() const;

    /**
     * Ambient scene light intensity [0.1, 1.0].
     *   Night: 0.1 (DayNightAmbientIntensityNight constant)
     *   Day:   1.0 (DayNightAmbientIntensityNoon constant)
     *   Dawn/Dusk: interpolated between the two extremes
     * Noxvael override: always clamps to 0.05 regardless of time.
     */
    UFUNCTION(BlueprintPure, Category = "DayNight")
    float GetAmbientIntensity() const;

    /**
     * True when the moon should be visible (Night timezone only).
     * Blueprint shows or hides the moon mesh based on this flag.
     */
    UFUNCTION(BlueprintPure, Category = "DayNight")
    bool GetMoonVisible() const;

    /**
     * Star field intensity [0.0, 1.0].
     * 0.0 during Day, Dawn, and Dusk — ramps to 1.0 during Night timezone.
     * Blueprint drives a star particle system or sky sphere star parameter.
     */
    UFUNCTION(BlueprintPure, Category = "DayNight")
    float GetStarIntensity() const;

    /**
     * True during Night timezone in Rimvael kingdom zones.
     * Blueprint shows the aurora borealis mesh or particle system when true.
     */
    UFUNCTION(BlueprintPure, Category = "DayNight")
    bool GetAuroraActive() const;

    /**
     * Desaturation amount [0.0, 1.0] driven by the current zone's Nullrift level.
     * 0.0 = full color (no corruption), 1.0 = fully grey (maximum corruption).
     * Blueprint feeds this to a post-process volume's desaturation parameter.
     * Called independently from GetSunColor() so Blueprint can apply post-process
     * to the entire world separately from the sky sphere tint.
     */
    UFUNCTION(BlueprintPure, Category = "DayNight")
    float GetDesaturateMultiplier() const;

    /**
     * Convenience: all visual state in a single call to minimize Blueprint logic.
     * Use this if you prefer one call instead of six individual getters in Tick.
     */
    UFUNCTION(BlueprintPure, Category = "DayNight")
    void GetFullVisualState(float& OutSunAngle, FLinearColor& OutSunColor,
        float& OutAmbientIntensity, bool& OutMoonVisible,
        float& OutStarIntensity, float& OutDesaturateMultiplier) const;

    /**
     * Notify the driver that the party has entered a new zone.
     * Updates the cached kingdom and the Nullrift desaturation level.
     * Called from the HandleZoneTransitioned delegate handler automatically —
     * Blueprint can also call this directly for manual zone changes.
     */
    UFUNCTION(BlueprintCallable, Category = "DayNight")
    void NotifyZoneChanged(FName NewZoneID);

private:

    /** Cached current time-of-day [0.0, 1.0] from VTimeSubsystem. Dawn (0.25) default. */
    float CachedTimeOfDay = 0.25f;

    /** Cached current timezone enum for fast switch-based lookups. */
    EVTimeZone CachedTimeZone = EVTimeZone::Dawn;

    /** Current zone's kingdom — drives kingdom-specific color overrides. */
    EVKingdom CachedKingdom = EVKingdom::Selmyra;

    /** Current zone's Nullrift corruption level [0.0, 1.0] for desaturation. */
    float CachedNullriftLevel = 0.0f;

    /**
     * Delegate handler: called by VTimeSubsystem::OnTimezoneChanged.
     * Updates CachedTimeOfDay and CachedTimeZone.
     * Must have UFUNCTION() for AddDynamic to bind correctly.
     */
    UFUNCTION()
    void HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone);

    /**
     * Delegate handler: called by VGameEventDispatcher::OnZoneTransitioned.
     * Calls NotifyZoneChanged() to update kingdom and Nullrift level.
     */
    UFUNCTION()
    void HandleZoneTransitioned(FName NewZone, FName PrevZone);

    /**
     * Apply kingdom-specific color override on top of the base time color.
     * Modifies Color in-place. Called inside GetSunColor() before desaturation.
     */
    void ApplyKingdomColorOverride(FLinearColor& Color) const;

    /**
     * Lerp the color toward grey by CachedNullriftLevel.
     * At 0.0 no change; at 1.0 fully grey (0.5, 0.5, 0.5 per channel).
     * Called inside GetSunColor() after ApplyKingdomColorOverride().
     */
    void ApplyDesaturation(FLinearColor& Color) const;
};
