// VZoneAmbientData.h
// DataAsset defining the ambient soundscape for one zone.
// Assign DA_ZoneAmbient_<ZoneID> assets to VZoneData::AmbientData.
//
// Phase 76 — Ambient Audio & World Audio Systems

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"                         // EVWeatherType
#include "World/VTimeSubsystem.h"           // EVTimeZone
#include "VGameConstants.h"                 // ValdruunConstants::AmbientCrossfadeSeconds
#include "VZoneAmbientData.generated.h"

/**
 * UVZoneAmbientData
 *
 * Per-zone ambient soundscape definition. One DataAsset per zone that
 * has ambient audio. Assign to UVZoneData::AmbientData.
 *
 * TIME-OF-DAY SLOTS
 * ──────────────────
 *   DayLoop   — used during Day and as fallback for Dawn/Dusk if those are null
 *   NightLoop — used during Night
 *   DawnLoop  — optional; if null, VAmbientAudioManager uses DayLoop during Dawn
 *   DuskLoop  — optional; if null, VAmbientAudioManager uses NightLoop during Dusk
 *
 * WEATHER OVERLAYS
 * ─────────────────
 *   WeatherOverrides — per-weather ambient track played ON TOP of (not replacing)
 *   the base time-of-day loop. e.g. a Rain sound plays simultaneously with the
 *   Day ambient loop. If a weather type has no override entry, no weather SFX plays.
 *
 * Naming convention: DA_ZoneAmbient_<ZoneID>
 * Content folder: Content/Data/Audio/Ambient/
 *
 * Phase 76 — Ambient Audio & World Audio Systems.
 */
UCLASS(BlueprintType)
class VGAME_API UVZoneAmbientData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────
    // TIME-OF-DAY LOOPS
    // ─────────────────────────────────────────────────────────────────

    /**
     * Ambient loop played during Day (8 AM–6 PM).
     * Also used as the fallback for Dawn and Dusk if those fields are null.
     * Required — if null, no ambient audio plays for this zone.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ambient|Time of Day")
    TObjectPtr<USoundBase> DayLoop;

    /**
     * Ambient loop played during Night (8 PM–6 AM).
     * If null: VAmbientAudioManager falls back to DayLoop at night.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ambient|Time of Day")
    TObjectPtr<USoundBase> NightLoop;

    /**
     * Optional ambient loop for Dawn (6–8 AM).
     * If null: VAmbientAudioManager uses DayLoop during Dawn.
     * Use this for zones where dawn has a distinct soundscape
     * (e.g. birdsong that fades as the day gets busier).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ambient|Time of Day")
    TObjectPtr<USoundBase> DawnLoop;

    /**
     * Optional ambient loop for Dusk (6–8 PM).
     * If null: VAmbientAudioManager uses NightLoop during Dusk.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ambient|Time of Day")
    TObjectPtr<USoundBase> DuskLoop;


    // ─────────────────────────────────────────────────────────────────
    // WEATHER OVERLAY
    // ─────────────────────────────────────────────────────────────────

    /**
     * Per-weather ambient SFX layers played additively over the time-of-day loop.
     * Example entries: Rain → rain_loop.wav, Storm → thunder_loop.wav.
     *
     * These are ADDITIVE — the base time-of-day loop still plays.
     * If a weather type has no entry here, no weather SFX plays for this zone.
     * Clear and Cloudy typically have no entry (no audio change from baseline).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ambient|Weather")
    TMap<EVWeatherType, TObjectPtr<USoundBase>> WeatherOverrides;

    /**
     * Volume of the weather SFX layer relative to the base ambient volume.
     * Range [0.0, 1.0]. Default 0.8 — weather is present but not dominant.
     * The base time-of-day loop plays at BaseVolume; weather plays at
     * BaseVolume * WeatherLayerVolume.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ambient|Weather",
        meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float WeatherLayerVolume = 0.8f;


    // ─────────────────────────────────────────────────────────────────
    // VOLUME
    // ─────────────────────────────────────────────────────────────────

    /**
     * Per-zone volume multiplier applied on top of the global ambient volume.
     * Range [0.0, 1.0]. Default 1.0 (use the global AmbientVolumeDefault).
     * Reduce for zones where ambient should be more subtle (e.g. interiors).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ambient|Volume",
        meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float ZoneVolumeMultiplier = 1.0f;

    /**
     * Optional crossfade override for this zone.
     * 0.0 = use the global AmbientCrossfadeSeconds constant (recommended).
     * Non-zero = use this specific duration for the transition into this zone.
     * Useful for zones that need an abrupt cut (0.1s) or extra-long blend (3.0s).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ambient|Volume",
        meta = (ClampMin = "0.0"))
    float CustomCrossfadeSeconds = 0.0f;


    // ─────────────────────────────────────────────────────────────────
    // HELPERS
    // ─────────────────────────────────────────────────────────────────

    /**
     * Returns the ambient loop that should play for the given time zone.
     * Applies the fallback chain: DawnLoop → DayLoop, DuskLoop → NightLoop.
     * Returns null if no suitable loop exists (e.g. both Day and Night are unset).
     *
     * @param TimeZone  The current EVTimeZone from VTimeSubsystem.
     * @return          The USoundBase loop to play, or nullptr.
     */
    UFUNCTION(BlueprintPure, Category = "Ambient")
    USoundBase* GetLoopForTimeZone(EVTimeZone TimeZone) const
    {
        switch (TimeZone)
        {
        case EVTimeZone::Dawn:
            // DawnLoop is optional — fall back to DayLoop if unset.
            return DawnLoop ? DawnLoop.Get() : DayLoop.Get();
        case EVTimeZone::Day:
            return DayLoop.Get();
        case EVTimeZone::Dusk:
            // DuskLoop is optional — fall back to NightLoop if unset.
            return DuskLoop ? DuskLoop.Get() : NightLoop.Get();
        case EVTimeZone::Night:
            return NightLoop.Get();
        default:
            return DayLoop.Get();
        }
    }

    /**
     * Returns the weather ambient overlay for the given weather type.
     * Returns null if this zone has no override for that weather type.
     * Callers should treat null as "no weather SFX for this weather."
     *
     * @param Weather  The current EVWeatherType from VWeatherSystem.
     * @return         The USoundBase overlay to play additively, or nullptr.
     */
    UFUNCTION(BlueprintPure, Category = "Ambient")
    USoundBase* GetWeatherOverride(EVWeatherType Weather) const
    {
        // TMap::Find returns nullptr if the key is absent — no override for this weather.
        const TObjectPtr<USoundBase>* Found = WeatherOverrides.Find(Weather);
        return Found ? Found->Get() : nullptr;
    }

    /**
     * Returns the crossfade duration to use when transitioning into this zone.
     * Returns CustomCrossfadeSeconds if set (> 0.0), otherwise the global constant.
     */
    UFUNCTION(BlueprintPure, Category = "Ambient")
    float GetEffectiveCrossfadeSeconds() const
    {
        // CustomCrossfadeSeconds == 0.0 means "use the global constant."
        return CustomCrossfadeSeconds > 0.0f
            ? CustomCrossfadeSeconds
            : ValdruunConstants::AmbientCrossfadeSeconds;
    }
};
