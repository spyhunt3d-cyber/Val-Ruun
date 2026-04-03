#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"

// EVWeatherType is defined here — the display asset keys off it.
#include "VWeatherSystem.h"

// UParticleSystem — used for rain/snow/fog particle effects in the world.
// Niagara TODO: If transitioning to Niagara, swap UParticleSystem for
// UNiagaraSystem and update the World Particle Actor Blueprint accordingly.
#include "Particles/ParticleSystem.h"

#include "VWeatherDisplayData.generated.h"


/**
 * UVWeatherDisplayData
 *
 * A DataAsset that maps one EVWeatherType to all of its visual, audio,
 * and UI display properties.
 *
 * CREATE ONE ASSET PER WEATHER TYPE in the Content Browser:
 *   DA_Weather_Clear, DA_Weather_Rain, DA_Weather_Storm, etc.
 *
 * HOW IT IS USED
 * ───────────────
 * When VWeatherSystem changes the active weather in a zone, the
 * weather display actor (Blueprint) looks up the matching
 * UVWeatherDisplayData asset and:
 *   1. Activates the ParticleSystemAsset (rain drops, snowflakes, fog).
 *   2. Sets SkyMaterialParam on the sky material parameter collection.
 *   3. Applies the PostProcessAsset blend to the post-process volume.
 *   4. Tints ambient lighting via AmbientColorTint.
 *   5. Passes MusicFilterParam to the audio subsystem to muffle music.
 *
 * The combat weather indicator widget also reads CombatStatModifierText
 * to display the elemental modifier tooltip during battle.
 *
 * ALL FIELDS ARE FILLED IN THE UE5 EDITOR BY BRENDEN.
 * No C++ code reads these fields directly — this is purely a data container.
 *
 * GDD reference:       § 17 — Weather System
 * ARCHITECTURE.md ref: § 5 — VWeatherSystem
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVWeatherDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which weather type this data asset represents.
     * Must be unique per asset — two assets with the same WeatherType
     * will cause the weather display actor to pick the wrong one.
     * Example: EVWeatherType::Rain → assign to DA_Weather_Rain.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVWeatherType WeatherType = EVWeatherType::Clear;

    /**
     * Short human-readable label for this weather condition.
     * Shown in the combat weather indicator widget and the world map tooltip.
     * Keep under 20 characters so it fits the HUD badge.
     * Example: "Heavy Rain", "Blizzard", "Ashen Fog"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;


    // ─────────────────────────────────────────────────────────────────────
    // PARTICLE EFFECT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The particle system spawned in the world while this weather is active.
     * Attach the particle actor to the player and keep it active for the full duration.
     * Null for Clear and Cloudy weather (no particles needed).
     * Examples: P_Rain_Light, P_Snow_Heavy, P_DustStorm_Ashen
     *
     * Niagara TODO: Replace with UNiagaraSystem if transitioning off Legacy particles.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UParticleSystem> ParticleSystemAsset;


    // ─────────────────────────────────────────────────────────────────────
    // SKY MATERIAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The parameter name to set on the sky Material Parameter Collection
     * when this weather becomes active.
     * The sky Blueprint reads this name and calls SetScalarParameterValue()
     * with 1.0 on it (and 0.0 on all other weather parameters).
     * Example: "Weather_Rain", "Weather_Storm", "Weather_Clear"
     * Must match a parameter name in the sky MPC asset exactly.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
    FName SkyMaterialParam;


    // ─────────────────────────────────────────────────────────────────────
    // POST-PROCESS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * An optional Post-Process asset blended in when this weather is active.
     * Stored as UObject so the DataAsset does not force a hard dependency on
     * a specific PP class. The weather display Blueprint casts this to
     * UMaterialInterface and applies it to the global post-process volume.
     * Null for weathers with no post-process overlay (e.g., Clear).
     * Examples: PPM_RainWetLens, PPM_BlizzardFrost, PPM_StormDesaturation
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UObject> PostProcessAsset;

    /**
     * Overall color tint applied to ambient lighting while this weather is active.
     * Multiplied against the directional and sky light intensities in Blueprint.
     * Use subtle desaturation for storm/overcast and warm tints for fog.
     * Clear weather should be (1.0, 1.0, 1.0, 1.0) — no tint.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
    FLinearColor AmbientColorTint = FLinearColor::White;


    // ─────────────────────────────────────────────────────────────────────
    // AUDIO
    // ─────────────────────────────────────────────────────────────────────

    /**
     * How much to reduce the music bass frequencies during this weather (0.0–1.0).
     * 0.0 = no filter (clear skies, normal mix).
     * 1.0 = full bass reduction (e.g., heavy storm drowning out the score).
     * The audio subsystem uses this as the "WeatherFilter_BassReduction" parameter
     * on the music Audio Mix modifier. Intermediate values blend naturally.
     * Typical values: Clear=0.0, Rain=0.2, Storm=0.6, Blizzard=0.5, Fog=0.1
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio",
        meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float MusicFilterParam = 0.0f;


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT UI
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Short description of this weather's effect on combat stats.
     * Displayed in the weather indicator badge in the combat HUD.
     * Keep under 60 characters so it fits the tooltip without wrapping.
     * Examples:
     *   "Water +10% / Fire -10%"
     *   "Air +10% / Lightning +10%"
     *   "No combat modifiers"
     * Leave empty for Clear and Cloudy weather (no tooltip shown).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat UI",
        meta = (MultiLine = false))
    FText CombatStatModifierText;
};
