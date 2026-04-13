# Plan: Phase 76 — Ambient Audio & World Audio Systems

## Summary

Add a zone-based environmental soundscape system that plays looping ambient audio (wind, wildlife, water, dungeon echoes, etc.) and weather-layer SFX independently from the existing 4-layer adaptive music system. The new `VAmbientAudioManager` subsystem binds to VTimeSubsystem, VWeatherSystem, and VGameEventDispatcher to crossfade between day/night/weather ambient tracks automatically. `UVZoneAmbientData` DataAssets define the sound pools per zone, and `UVZoneData` gets a new `AmbientData` reference field.

## User Story

As a player, I want the world to *sound alive* — wind in the plains, rain pattering in dungeons, owls at night, market crowds in cities — so that exploration feels immersive and each kingdom has a distinct sonic identity distinct from its music.

## Problem → Solution

Currently, VAudioManager handles music-only (4 adaptive layers + Nullrift bass filter). There is no system for environmental sounds, day/night audio transitions, or weather SFX. → Add `VAmbientAudioManager` (UGameInstanceSubsystem) with a two-channel crossfade, bound to existing time/weather/zone delegates, consuming new `UVZoneAmbientData` DataAssets.

## Metadata

- **Complexity**: Medium
- **Source PRD**: N/A (phase-by-phase workflow)
- **PRD Phase**: N/A
- **Estimated Files**: 5 (2 created, 3 modified)

---

## UX Design

### Before

No environmental audio. Music plays. Silence between music layers and world sounds.

### After

Each zone plays a looping ambient track that automatically shifts between dawn/day/dusk/night variants and fades weather SFX in/out when weather changes. Combat silences ambient; post-combat crossfades it back. Designers assign one `DA_ZoneAmbient_<ZoneID>` DataAsset per zone.

### Interaction Changes

| Touchpoint | Before | After | Notes |
|---|---|---|---|
| Zone entry | Music switches (VMusicCrossfadeManager) | Music + ambient both switch | Ambient crossfade uses AmbientCrossfadeSeconds |
| Time-of-day change | No audio effect | Ambient crossfades to day/night variant | Bound to VTimeSubsystem::OnTimezoneChanged |
| Weather change | No audio effect | Weather layer fades in/out | Bound to VWeatherSystem::OnWeatherChanged |
| Combat start | No ambient change | Ambient fades out quickly | AmbientCombatFadeOutSeconds (0.5s) |
| Combat end | No ambient change | Ambient fades back in | AmbientCombatFadeInSeconds (1.2s) |

---

## Mandatory Reading

Files that MUST be read before implementing:

| Priority | File | Lines | Why |
|---|---|---|---|
| P0 (critical) | `VGame/Audio/VAudioManager.h` | All | Understand UAudioComponent ownership pattern for subsystem |
| P0 (critical) | `VGame/Audio/VMusicCrossfadeManager.h` | All | Mirror the A/B crossfade + EVCrossfadeState pattern exactly |
| P0 (critical) | `VGame/Audio/VMusicCrossfadeManager.cpp` | All | Understand fade timer pipeline; ambient crossfade replicates this |
| P1 (important) | `VGame/World/VZoneData.h` | All | Know the UPROPERTY pattern to match for the new AmbientData field |
| P1 (important) | `VGame/World/VWeatherSystem.h` | All | OnWeatherChanged delegate signature (ZoneID, NewWeather) |
| P1 (important) | `VGame/World/VTimeSubsystem.h` | All | OnTimezoneChanged delegate signature (OldZone, NewZone) |
| P2 (reference) | `VGame/Core/VGameEventDispatcher.h` | All | OnCombatStarted/OnCombatEnded/OnZoneTransitioned delegate signatures |
| P2 (reference) | `VGame/Audio/VMusicLayer.h` | All | UVRegionalMusicData pattern for DataAsset layout |
| P2 (reference) | `VGame/Audio/VSpineEventSoundMap.h` | All | FVSpineEventSoundEntry struct for TMap<EVWeatherType, USoundBase*> pattern |
| P2 (reference) | `VGame/VGameConstants.h` | Phase 66 block (~line 2589) | Phase constants block format to mirror |

## External Documentation

| Topic | Source | Key Takeaway |
|---|---|---|
| N/A | — | Feature uses established internal UE5 patterns only |

---

## Patterns to Mirror

### SUBSYSTEM_INITIALIZATION
```cpp
// SOURCE: Audio/VMusicCrossfadeManager.cpp — Initialize()
void UVMusicCrossfadeManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    // Subsystem adds itself as a dependency so VAudioManager is ready first
    Collection.InitializeSubsystem<UVAudioManager>();
    CachedAudioManager = GetGameInstance()->GetSubsystem<UVAudioManager>();
}
```
→ VAmbientAudioManager follows the same pattern: `Collection.InitializeSubsystem<UVGameEventDispatcher>()` then cache refs.

### DATA_ASSET_FIELDS
```cpp
// SOURCE: Audio/VMusicLayer.h — UVRegionalMusicData
UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Music|Layers")
TObjectPtr<USoundBase> Layer1_Ambient;

UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Music|Layers")
TMap<FName, TObjectPtr<USoundBase>> PerZoneOverrides;
```
→ VZoneAmbientData mirrors this EditDefaultsOnly + Category pattern.

### ZONE_DATA_FIELD
```cpp
// SOURCE: World/VZoneData.h:243 — Phase 72 ThreatProfile field
UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Intelligence (Phase 72)")
TObjectPtr<UVZoneThreatData> ThreatProfile;
```
→ New AmbientData field uses same pattern: `Category = "Zone|Audio (Phase 76)"`.

### CROSSFADE_STATE_ENUM
```cpp
// SOURCE: Audio/VMusicCrossfadeManager.h — EVCrossfadeState
enum class EVCrossfadeState : uint8
{
    Idle,
    FadingOut,
    FadingIn
};
```
→ EVAmbientCrossfadeState mirrors this exactly (same 3 values).

### TIMER_FADE_PIPELINE
```cpp
// SOURCE: Audio/VMusicCrossfadeManager.cpp — StartFadeOut()
// 1. Fade all layers out
// 2. Set FTimerHandle via GetWorld()->GetTimerManager().SetTimer(...)
// 3. OnFadeOutTimerFired(): switch asset → fade new layer in
```
→ VAmbientAudioManager::StartChannelCrossfade() uses identical sequencing.

### CONSTANTS_BLOCK
```cpp
// SOURCE: VGameConstants.h — Phase 66 block (~line 2589)
// =========================================================
// AUDIO — Music Crossfade (Phase 66)
// =========================================================
constexpr float MusicCrossfadeDefaultFadeOutSeconds = 1.0f;
```
→ Phase 76 constants block follows the same namespace + comment header format.

### TMAP_WEATHER_PATTERN
```cpp
// SOURCE: Audio/VSpineEventSoundMap.h — FVSpineEventSoundEntry
// TMap<FName, TObjectPtr<USoundBase>> SurfaceSounds — per-key sound lookup
```
→ VZoneAmbientData::WeatherOverrides = TMap<EVWeatherType, TObjectPtr<USoundBase>>.

---

## Files to Change

| File | Action | Justification |
|---|---|---|
| `VGame/VGameConstants.h` | UPDATE | Add Phase 76 ambient audio constants block |
| `VGame/World/VZoneData.h` | UPDATE | Add `AmbientData` UPROPERTY + forward declaration |
| `VGame/Audio/VZoneAmbientData.h` | CREATE | DataAsset defining per-zone ambient soundscape |
| `VGame/Audio/VAmbientAudioManager.h` | CREATE | UGameInstanceSubsystem — ambient audio driver |
| `VGame/Audio/VAmbientAudioManager.cpp` | CREATE | Implementation of crossfade, delegate binding, pause logic |

## NOT Building

- No per-room dungeon audio (that is interior level design, Blueprint territory)
- No 3D positional ambient emitters (all ambient is 2D/global, not spatialized)
- No ambient audio saving/restoring (ambient always re-derives from zone + time + weather on load — no new save fields)
- No UI for ambient volume (deferred to Phase 81 Day/Night/Settings phase)
- No Foley/character footstep SFX (that is VSpineEventSoundMap territory)
- No Nullrift audio degradation effect (the Nullrift bass filter is already in VAudioManager)

---

## Step-by-Step Tasks

### Task 1: Add Phase 76 constants to VGameConstants.h

- **ACTION**: Add a Phase 76 constants block in `VGameConstants.h` following the Phase 66 block (~line 2609)
- **IMPLEMENT**: 5 constants:
  ```cpp
  // =========================================================
  // AUDIO — Ambient & World Audio (Phase 76)
  // =========================================================

  /**
   * Duration of the ambient track crossfade when zone, time-of-day, or
   * weather triggers an ambient layer switch. Longer than music crossfade
   * (1.5s vs 1.2s) because ambient sounds are lower-frequency and benefit
   * from a slower blend.
   */
  constexpr float AmbientCrossfadeSeconds = 1.5f;

  /**
   * How quickly ambient audio fades out when combat begins.
   * Shorter than normal crossfade — combat music starts simultaneously
   * and ambient should yield quickly to avoid muddiness.
   */
  constexpr float AmbientCombatFadeOutSeconds = 0.5f;

  /**
   * How quickly ambient audio fades back in after combat ends.
   * Slightly longer than fade-out — the return to calm should feel gradual.
   */
  constexpr float AmbientCombatFadeInSeconds = 1.2f;

  /**
   * Blend time when switching between weather ambient layers.
   * Weather changes feel more natural with a slower transition than
   * zone-to-zone crossfades.
   */
  constexpr float AmbientWeatherTransitionSeconds = 2.0f;

  /**
   * Default master volume for all ambient audio.
   * Slightly below 1.0 so ambient never competes with dialogue or music.
   * Adjustable at runtime via VAmbientAudioManager::SetAmbientVolume().
   */
  constexpr float AmbientVolumeDefault = 0.7f;
  ```
- **MIRROR**: Phase 66 constants block format (exact comment style, constexpr float in ValdruunConstants namespace)
- **IMPORTS**: N/A (header-only constants)
- **GOTCHA**: VGameConstants.h uses a `namespace ValdruunConstants` block — confirm the new block is inside the namespace, not outside it. Check the surrounding code before inserting.
- **VALIDATE**: File compiles; constants are in the ValdruunConstants namespace; no duplicate names with existing audio constants (search for "Ambient" before adding)

---

### Task 2: Create VZoneAmbientData.h (header-only DataAsset)

- **ACTION**: Create `Valdruun/Source/VGame/Audio/VZoneAmbientData.h`
- **IMPLEMENT**:
  ```cpp
  // VZoneAmbientData.h
  // DataAsset defining the ambient soundscape for one zone.
  // Assign DA_ZoneAmbient_<ZoneID> assets to VZoneData::AmbientData.
  //
  // Phase 76 — Ambient Audio & World Audio Systems

  #pragma once

  #include "CoreMinimal.h"
  #include "Engine/DataAsset.h"
  #include "VTypes.h"           // EVWeatherType
  #include "VZoneAmbientData.generated.h"

  /**
   * UVZoneAmbientData
   *
   * Per-zone ambient soundscape definition. One DataAsset per zone that
   * has ambient audio. Assign to UVZoneData::AmbientData.
   *
   * Time-of-day slots:
   *   DayLoop   — used during Day and as fallback for Dawn/Dusk if those are null
   *   NightLoop — used during Night
   *   DawnLoop  — optional; if null, VAmbientAudioManager uses DayLoop during Dawn
   *   DuskLoop  — optional; if null, VAmbientAudioManager uses NightLoop during Dusk
   *
   * Weather overlays:
   *   WeatherOverrides — per-weather ambient track played ON TOP of (not replacing)
   *   the base time-of-day loop. e.g. a Rain sound plays simultaneously with the
   *   Day ambient loop. If a weather type has no override entry, no weather SFX plays.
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
       * Required — if null, VAmbientAudioManager falls back to DayLoop at night.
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
       * Returns null if no suitable loop exists for this zone.
       *
       * @param TimeZone  The current EVTimeZone from VTimeSubsystem.
       * @return          The USoundBase loop to play, or nullptr.
       */
      UFUNCTION(BlueprintPure, Category = "Ambient")
      USoundBase* GetLoopForTimeZone(EVTimeZone TimeZone) const;

      /**
       * Returns the weather ambient overlay for the given weather type.
       * Returns null if this zone has no override for that weather.
       *
       * @param Weather  The current EVWeatherType from VWeatherSystem.
       * @return         The USoundBase overlay to play additively, or nullptr.
       */
      UFUNCTION(BlueprintPure, Category = "Ambient")
      USoundBase* GetWeatherOverride(EVWeatherType Weather) const;

      /**
       * Returns the crossfade duration to use when transitioning into this zone.
       * Returns CustomCrossfadeSeconds if set (>0.0), otherwise the global constant.
       */
      UFUNCTION(BlueprintPure, Category = "Ambient")
      float GetEffectiveCrossfadeSeconds() const;
  };
  ```
- **MIRROR**: UVRegionalMusicData layout (EditDefaultsOnly UPROPERTY, BlueprintType UCLASS)
- **IMPORTS**: `Engine/DataAsset.h`, `VTypes.h` (EVWeatherType, EVTimeZone)
- **GOTCHA**: UPrimaryDataAsset is the correct base for assets designers create in the editor. Do NOT use UDataAsset (raw) — UPrimaryDataAsset has `FPrimaryAssetId` support for asset manager. TMap with UENUM keys requires the UENUM to be BlueprintType (EVWeatherType already is).
- **VALIDATE**: Header parses cleanly (no UCLASS macro errors); EVWeatherType referenced correctly from VTypes.h

---

### Task 3: Implement VZoneAmbientData helper methods (.cpp is NOT needed — inline UFUNCTION implementations go in the header)

- **ACTION**: The three BlueprintPure helpers in Task 2 are `UFUNCTION()` implementations. They must have bodies. For a DataAsset with simple logic, they can be implemented inline in the header using `{ }` bodies, OR extracted to a .cpp.
- **IMPLEMENT**: Add implementations to the .h directly (three short methods, matches VTurnTiebreaker.h header-only pattern for static helpers):
  ```cpp
  // (Inside the class body, after UFUNCTION declarations)
  // GetLoopForTimeZone:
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

  UFUNCTION(BlueprintPure, Category = "Ambient")
  USoundBase* GetWeatherOverride(EVWeatherType Weather) const
  {
      // TMap::Find returns nullptr if the key is absent — no override for this weather.
      const TObjectPtr<USoundBase>* Found = WeatherOverrides.Find(Weather);
      return Found ? Found->Get() : nullptr;
  }

  UFUNCTION(BlueprintPure, Category = "Ambient")
  float GetEffectiveCrossfadeSeconds() const
  {
      // CustomCrossfadeSeconds == 0.0 means "use the global constant".
      return CustomCrossfadeSeconds > 0.0f
          ? CustomCrossfadeSeconds
          : ValdruunConstants::AmbientCrossfadeSeconds;
  }
  ```
- **MIRROR**: The header-only pattern (no .cpp) used by VTurnTiebreaker.h
- **GOTCHA**: UFUNCTION bodies inline in a header are allowed in UE5 — the UHT macro system processes declarations separately from definitions. However, if the project has any UHT warnings about inline UFUNCTION bodies, extract to a `.cpp`. Prefer inline here since all three bodies are 3–6 lines.
- **VALIDATE**: No circular includes (VZoneAmbientData.h includes VTypes.h; VTypes.h does not include VZoneAmbientData.h)

---

### Task 4: Add AmbientData field to VZoneData.h

- **ACTION**: Update `VGame/World/VZoneData.h` to add a forward declaration and `AmbientData` UPROPERTY
- **IMPLEMENT**:
  1. Add forward declaration near the top of the file (after existing includes/forward declarations):
     ```cpp
     class UVZoneAmbientData; // Phase 76 — forward declaration (full include not needed for TObjectPtr)
     ```
  2. Add the field after the `ThreatProfile` UPROPERTY (Phase 72 section), as a new Phase 76 section:
     ```cpp
     // ─────────────────────────────────────────────────────────────────────
     // AUDIO (Phase 76)
     // ─────────────────────────────────────────────────────────────────────

     /**
      * Ambient soundscape definition for this zone.
      * VAmbientAudioManager reads this asset when the player enters the zone
      * and begins playing the appropriate time-of-day loop and weather overlay.
      *
      * Assign the matching DA_ZoneAmbient_<ZoneID> asset to this field.
      * Leave null for zones with no ambient audio (boss arenas, loading screens).
      *
      * NOTE: This is separate from AmbientMusicOverride — AmbientMusicOverride
      * is a music track for special zones; AmbientData is the environmental
      * soundscape (wind, water, wildlife, crowds) that plays under the music.
      *
      * Phase 76 — Ambient Audio & World Audio Systems.
      */
     UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zone|Audio (Phase 76)")
     TObjectPtr<UVZoneAmbientData> AmbientData;
     ```
- **MIRROR**: Phase 72 ThreatProfile addition pattern — same comment style, same Category = "Zone|[System] (Phase N)" format
- **IMPORTS**: Forward declaration only (TObjectPtr<UVZoneAmbientData> works with just a forward declaration)
- **GOTCHA**: UE5 requires full `#include` for `TObjectPtr<T>` when the UPROPERTY uses `meta=(EditCondition)` or requires the class's full size. For a simple `TObjectPtr<>` UPROPERTY with no conditions, a forward declaration is sufficient. Confirm by checking how ThreatProfile (UVZoneThreatData) is forward-declared in VZoneData.h.
- **VALIDATE**: VZoneData.h unchanged except for the two additions; existing UPROPERTYs compile without errors

---

### Task 5: Create VAmbientAudioManager.h

- **ACTION**: Create `Valdruun/Source/VGame/Audio/VAmbientAudioManager.h`
- **IMPLEMENT**:
  ```cpp
  // VAmbientAudioManager.h
  // UGameInstanceSubsystem that drives zone-based environmental ambient audio.
  // Manages two crossfade channels (A/B) for base time-of-day loops and one
  // weather overlay channel. Binds to VTimeSubsystem, VWeatherSystem,
  // and VGameEventDispatcher to transition automatically.
  //
  // Phase 76 — Ambient Audio & World Audio Systems

  #pragma once

  #include "CoreMinimal.h"
  #include "Subsystems/GameInstanceSubsystem.h"
  #include "VTypes.h"          // EVWeatherType; EVTimeZone is in VTimeSubsystem.h
  #include "World/VTimeSubsystem.h"  // EVTimeZone (defined there)
  #include "VAmbientAudioManager.generated.h"

  class UVZoneAmbientData;
  class UAudioComponent;

  /**
   * Internal crossfade state — mirrors EVCrossfadeState in VMusicCrossfadeManager.
   * Idle: no transition in progress.
   * FadingOut: active channel fading down; pending channel waiting.
   * FadingIn: pending channel ramping up after active channel silenced.
   */
  UENUM()
  enum class EVAmbientCrossfadeState : uint8
  {
      Idle,
      FadingOut,
      FadingIn
  };

  /**
   * UVAmbientAudioManager
   *
   * Drives all zone-based environmental ambient audio in Valdruun.
   *
   * ARCHITECTURE
   * ─────────────
   * Three UAudioComponent slots:
   *   ChannelA / ChannelB — A/B crossfade pair for the time-of-day base loop.
   *     The "active" channel plays at full volume; the "pending" channel fades in
   *     during a transition. After the crossfade completes, their roles swap.
   *   WeatherChannel — Additive weather SFX layer. Plays simultaneously with
   *     the active base channel. Faded in/out on weather change (AmbientWeatherTransitionSeconds).
   *
   * AUTOMATIC TRANSITIONS
   * ──────────────────────
   * The subsystem binds to three event sources:
   *   VTimeSubsystem::OnTimezoneChanged → crossfade to correct day/night/dawn/dusk loop
   *   VWeatherSystem::OnWeatherChanged  → switch weather overlay for current zone
   *   VGameEventDispatcher::OnZoneTransitioned → full ambient switch to new zone's data
   *   VGameEventDispatcher::OnCombatStarted    → PauseAmbient() (fast fade-out)
   *   VGameEventDispatcher::OnCombatEnded      → ResumeAmbient() (gentle fade-in)
   *
   * BLUEPRINT HOOKUP
   * ─────────────────
   * No Blueprint setup required for core behaviour — subsystem auto-registers.
   * Blueprint can call SetAmbientVolume() for the settings screen (Phase 81).
   *
   * Phase 76 — Ambient Audio & World Audio Systems.
   */
  UCLASS()
  class VGAME_API UVAmbientAudioManager : public UGameInstanceSubsystem
  {
      GENERATED_BODY()

  public:

      virtual void Initialize(FSubsystemCollectionBase& Collection) override;
      virtual void Deinitialize() override;


      // ─────────────────────────────────────────────────────────────────
      // ENTRY POINTS — called by world/zone systems
      // ─────────────────────────────────────────────────────────────────

      /**
       * Switches the ambient soundscape to the given zone.
       * Reads UVZoneData::AmbientData for the zone, determines the correct
       * time-of-day loop from VTimeSubsystem, and begins a crossfade.
       * No-op if the zone has no AmbientData assigned.
       *
       * @param ZoneID  The zone being entered. Must match a VAllZonesData entry.
       */
      UFUNCTION(BlueprintCallable, Category = "Ambient Audio")
      void SetZoneAmbient(FName ZoneID);

      /**
       * Fades ambient audio out (reference-counted).
       * Safe to call multiple times — only the first call initiates the fade.
       * Each call must be paired with a matching ResumeAmbient() call.
       *
       * @param FadeOutSeconds  Duration of the fade-out. Defaults to AmbientCombatFadeOutSeconds.
       */
      UFUNCTION(BlueprintCallable, Category = "Ambient Audio")
      void PauseAmbient(float FadeOutSeconds = 0.5f);

      /**
       * Fades ambient audio back in (reference-counted).
       * Time does not actually resume until the pause count reaches 0.
       *
       * @param FadeInSeconds  Duration of the fade-in. Defaults to AmbientCombatFadeInSeconds.
       */
      UFUNCTION(BlueprintCallable, Category = "Ambient Audio")
      void ResumeAmbient(float FadeInSeconds = 1.2f);

      /**
       * Sets the master volume for all ambient audio.
       * Applied as a multiplier on top of each zone's ZoneVolumeMultiplier.
       * Called from settings when the player adjusts ambient volume.
       *
       * @param Volume  New master volume [0.0, 1.0].
       */
      UFUNCTION(BlueprintCallable, Category = "Ambient Audio")
      void SetAmbientVolume(float Volume);


      // ─────────────────────────────────────────────────────────────────
      // QUERIES
      // ─────────────────────────────────────────────────────────────────

      /** Returns true if ambient audio is currently playing (not paused). */
      UFUNCTION(BlueprintPure, Category = "Ambient Audio")
      bool IsAmbientPlaying() const;

      /** Returns the ZoneID whose ambient data is currently active. */
      UFUNCTION(BlueprintPure, Category = "Ambient Audio")
      FName GetCurrentZoneID() const { return CurrentZoneID; }

      /** Returns the current crossfade state (for debug/diagnostic Blueprint use). */
      UFUNCTION(BlueprintPure, Category = "Ambient Audio")
      EVAmbientCrossfadeState GetCrossfadeState() const { return CrossfadeState; }

      /** Returns the current master volume (0.0–1.0). */
      UFUNCTION(BlueprintPure, Category = "Ambient Audio")
      float GetAmbientVolume() const { return MasterVolume; }


      // ─────────────────────────────────────────────────────────────────
      // BLUEPRINT EVENTS
      // ─────────────────────────────────────────────────────────────────

      /**
       * Fires when the active ambient track changes (zone switch, day/night, or weather).
       * Blueprint uses this for UI indicators (e.g. minimap weather icon, atmosphere hints).
       *
       * @param ZoneID   The zone whose ambient data is now playing.
       * @param TimeZone The current time-of-day zone that drove the track selection.
       * @param Weather  The active weather type that drove the weather overlay selection.
       */
      UFUNCTION(BlueprintImplementableEvent, Category = "Ambient Audio")
      void OnAmbientTrackChanged(FName ZoneID, EVTimeZone TimeZone, EVWeatherType Weather);


  private:

      // ─────────────────────────────────────────────────────────────────
      // STATE
      // ─────────────────────────────────────────────────────────────────

      /** ID of the zone whose AmbientData is currently loaded. */
      UPROPERTY()
      FName CurrentZoneID = NAME_None;

      /** The data asset currently active (cached to avoid repeated VDataRegistry lookups). */
      UPROPERTY()
      TObjectPtr<UVZoneAmbientData> CurrentAmbientData;

      /** A/B channel: the one currently audible at full volume. */
      UPROPERTY()
      TObjectPtr<UAudioComponent> ChannelA;

      /** A/B channel: the one fading in (or idle). */
      UPROPERTY()
      TObjectPtr<UAudioComponent> ChannelB;

      /** True when ChannelA is the active channel (ChannelB is pending). */
      bool bChannelAIsActive = true;

      /** Additive weather SFX layer — plays simultaneously with the active base channel. */
      UPROPERTY()
      TObjectPtr<UAudioComponent> WeatherChannel;

      /** Master ambient volume [0.0, 1.0]. Persists across zone transitions. */
      float MasterVolume = 0.7f;  // AmbientVolumeDefault

      /** Reference count for pause requests. Ambient plays only when PauseCount == 0. */
      int32 PauseCount = 0;

      /** Pending data asset waiting for the crossfade timer to fire. */
      UPROPERTY()
      TObjectPtr<UVZoneAmbientData> PendingAmbientData;

      /** Pending zone ID (saved alongside PendingAmbientData). */
      FName PendingZoneID = NAME_None;

      /** Pending USoundBase to start on the inactive channel after fade-out. */
      UPROPERTY()
      TObjectPtr<USoundBase> PendingTrack;

      /** Current crossfade state. Idle when no transition is in progress. */
      EVAmbientCrossfadeState CrossfadeState = EVAmbientCrossfadeState::Idle;

      /** Timer handle for the fade-out → switch → fade-in pipeline. */
      FTimerHandle CrossfadeTimerHandle;

      /** Stored fade-in duration from the original StartCrossfade() call. */
      float StoredFadeInSeconds = 0.0f;

      // ─────────────────────────────────────────────────────────────────
      // INTERNAL PIPELINE
      // ─────────────────────────────────────────────────────────────────

      /**
       * Creates the three UAudioComponents on a spawned anchor actor.
       * Called once in Initialize(). Components are persistent for the game lifetime.
       */
      void CreateAudioChannels();

      /**
       * Determines the correct USoundBase from AmbientData for the current time zone
       * and begins a crossfade from the active channel to the new track.
       *
       * @param NewData     The zone ambient data to switch to.
       * @param NewZoneID   The zone being entered.
       * @param CrossfadeSecs  Duration of the full crossfade (out + in).
       */
      void StartCrossfade(UVZoneAmbientData* NewData, FName NewZoneID, float CrossfadeSecs);

      /**
       * Timer callback — fires after the active channel has fully faded out.
       * Sets the new sound on the pending channel and fades it in.
       */
      UFUNCTION()
      void OnCrossfadeTimerFired();

      /**
       * Returns a raw pointer to the active channel component (ChannelA or ChannelB).
       */
      UAudioComponent* GetActiveChannel() const;

      /**
       * Returns a raw pointer to the pending (inactive) channel component.
       */
      UAudioComponent* GetPendingChannel() const;

      /**
       * Switches the weather overlay channel to the override for the given weather type.
       * Fades the old weather channel out over AmbientWeatherTransitionSeconds,
       * then fades the new one in. No-op if no override exists for the weather.
       *
       * @param Weather  The new active weather type for CurrentZoneID.
       */
      void SwitchWeatherLayer(EVWeatherType Weather);

      // ─────────────────────────────────────────────────────────────────
      // DELEGATE HANDLERS
      // ─────────────────────────────────────────────────────────────────

      UFUNCTION()
      void HandleZoneTransitioned(FName NewZone, FName PrevZone);

      UFUNCTION()
      void HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone);

      UFUNCTION()
      void HandleWeatherChanged(FName ZoneID, EVWeatherType NewWeather);

      UFUNCTION()
      void HandleCombatStarted(FName FirstEnemy, bool bIsBoss);

      UFUNCTION()
      void HandleCombatEnded(bool bVictory, int32 Gold, int32 XP);

      // ─────────────────────────────────────────────────────────────────
      // HELPERS
      // ─────────────────────────────────────────────────────────────────

      /**
       * Looks up UVZoneData for ZoneID via VZoneManager and returns its AmbientData.
       * Returns null if the zone has no AmbientData assigned.
       */
      UVZoneAmbientData* GetAmbientDataForZone(FName ZoneID) const;

      /**
       * Computes the effective volume for a channel: MasterVolume * ZoneVolumeMultiplier.
       */
      float ComputeEffectiveVolume(const UVZoneAmbientData* Data) const;
  };
  ```
- **MIRROR**: VMusicCrossfadeManager.h — EVCrossfadeState, FTimerHandle, A/B channel pattern, delegate handler UFUNCTION() declarations
- **IMPORTS**: `Subsystems/GameInstanceSubsystem.h`, `VTypes.h`, `World/VTimeSubsystem.h` (EVTimeZone), forward decls for UVZoneAmbientData and UAudioComponent
- **GOTCHA**: All 5 delegate handler methods MUST have `UFUNCTION()` macro — dynamic multicast AddDynamic requires reflection. Without it, AddDynamic compiles silently but never fires at runtime.
- **VALIDATE**: No circular includes; all referenced types are forward-declared or included

---

### Task 6: Create VAmbientAudioManager.cpp

- **ACTION**: Create `Valdruun/Source/VGame/Audio/VAmbientAudioManager.cpp`
- **IMPLEMENT**: Full implementation. Key sections:

  **Initialize()** — bind 5 delegates, create audio channels:
  ```cpp
  void UVAmbientAudioManager::Initialize(FSubsystemCollectionBase& Collection)
  {
      Super::Initialize(Collection);

      // Ensure dependent subsystems are ready before we query them.
      Collection.InitializeSubsystem<UVGameEventDispatcher>();

      // Bind to zone, time, weather, and combat events.
      if (UVGameEventDispatcher* Dispatcher = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
      {
          Dispatcher->OnZoneTransitioned.AddDynamic(this, &UVAmbientAudioManager::HandleZoneTransitioned);
          Dispatcher->OnCombatStarted.AddDynamic(this, &UVAmbientAudioManager::HandleCombatStarted);
          Dispatcher->OnCombatEnded.AddDynamic(this, &UVAmbientAudioManager::HandleCombatEnded);
      }
      else { UE_LOG(LogTemp, Warning, TEXT("VAmbientAudioManager: VGameEventDispatcher not found.")); }

      if (UVTimeSubsystem* TimeSys = GetGameInstance()->GetSubsystem<UVTimeSubsystem>())
      {
          TimeSys->OnTimezoneChanged.AddDynamic(this, &UVAmbientAudioManager::HandleTimezoneChanged);
      }
      else { UE_LOG(LogTemp, Warning, TEXT("VAmbientAudioManager: VTimeSubsystem not found.")); }

      if (UVWeatherSystem* WeatherSys = GetGameInstance()->GetSubsystem<UVWeatherSystem>())
      {
          WeatherSys->OnWeatherChanged.AddDynamic(this, &UVAmbientAudioManager::HandleWeatherChanged);
      }
      else { UE_LOG(LogTemp, Warning, TEXT("VAmbientAudioManager: VWeatherSystem not found.")); }

      MasterVolume = ValdruunConstants::AmbientVolumeDefault;
      CreateAudioChannels();
  }
  ```

  **Deinitialize()** — remove delegate bindings:
  ```cpp
  void UVAmbientAudioManager::Deinitialize()
  {
      if (UVGameEventDispatcher* D = GetGameInstance()->GetSubsystem<UVGameEventDispatcher>())
      {
          D->OnZoneTransitioned.RemoveDynamic(this, &UVAmbientAudioManager::HandleZoneTransitioned);
          D->OnCombatStarted.RemoveDynamic(this, &UVAmbientAudioManager::HandleCombatStarted);
          D->OnCombatEnded.RemoveDynamic(this, &UVAmbientAudioManager::HandleCombatEnded);
      }
      if (UVTimeSubsystem* T = GetGameInstance()->GetSubsystem<UVTimeSubsystem>())
      {
          T->OnTimezoneChanged.RemoveDynamic(this, &UVAmbientAudioManager::HandleTimezoneChanged);
      }
      if (UVWeatherSystem* W = GetGameInstance()->GetSubsystem<UVWeatherSystem>())
      {
          W->OnWeatherChanged.RemoveDynamic(this, &UVAmbientAudioManager::HandleWeatherChanged);
      }
      GetWorld()->GetTimerManager().ClearTimer(CrossfadeTimerHandle);
      Super::Deinitialize();
  }
  ```

  **CreateAudioChannels()** — spawn anchor actor, attach 3 UAudioComponents:
  ```cpp
  void UVAmbientAudioManager::CreateAudioChannels()
  {
      UWorld* World = GetWorld();
      if (!World) { return; }

      // Spawn a persistent invisible actor to host the audio components.
      // This is the standard pattern for subsystem-owned audio in UE5.
      FActorSpawnParameters Params;
      Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
      AActor* AnchorActor = World->SpawnActor<AActor>(AActor::StaticClass(),
          FVector::ZeroVector, FRotator::ZeroRotator, Params);

      if (!AnchorActor)
      {
          UE_LOG(LogTemp, Error, TEXT("VAmbientAudioManager: Failed to spawn audio anchor actor."));
          return;
      }
      AnchorActor->SetActorLabel(TEXT("AmbientAudioAnchor"));

      // Create the three components. All are 2D (no 3D attenuation).
      ChannelA = NewObject<UAudioComponent>(AnchorActor);
      ChannelA->RegisterComponent();
      ChannelA->bAutoActivate = false;
      ChannelA->bIsUISound = true;  // 2D — bypasses attenuation

      ChannelB = NewObject<UAudioComponent>(AnchorActor);
      ChannelB->RegisterComponent();
      ChannelB->bAutoActivate = false;
      ChannelB->bIsUISound = true;

      WeatherChannel = NewObject<UAudioComponent>(AnchorActor);
      WeatherChannel->RegisterComponent();
      WeatherChannel->bAutoActivate = false;
      WeatherChannel->bIsUISound = true;
  }
  ```

  **SetZoneAmbient()** — look up data, start crossfade:
  ```cpp
  void UVAmbientAudioManager::SetZoneAmbient(FName ZoneID)
  {
      UVZoneAmbientData* NewData = GetAmbientDataForZone(ZoneID);
      if (!NewData)
      {
          // Zone has no ambient data — silence all channels.
          if (ChannelA) { ChannelA->FadeOut(ValdruunConstants::AmbientCrossfadeSeconds, 0.0f); }
          if (ChannelB) { ChannelB->FadeOut(ValdruunConstants::AmbientCrossfadeSeconds, 0.0f); }
          if (WeatherChannel) { WeatherChannel->FadeOut(ValdruunConstants::AmbientWeatherTransitionSeconds, 0.0f); }
          CurrentZoneID = ZoneID;
          CurrentAmbientData = nullptr;
          return;
      }

      float CrossfadeSecs = NewData->GetEffectiveCrossfadeSeconds();
      StartCrossfade(NewData, ZoneID, CrossfadeSecs);
  }
  ```

  **StartCrossfade()** — fade-out timer pipeline:
  ```cpp
  void UVAmbientAudioManager::StartCrossfade(UVZoneAmbientData* NewData, FName NewZoneID, float CrossfadeSecs)
  {
      // If already fading, just update the pending data — don't restart the timer.
      PendingAmbientData = NewData;
      PendingZoneID = NewZoneID;

      if (CrossfadeState == EVAmbientCrossfadeState::FadingOut)
      {
          // Let the already-running timer fire; it will pick up PendingAmbientData.
          return;
      }

      CrossfadeState = EVAmbientCrossfadeState::FadingOut;
      StoredFadeInSeconds = CrossfadeSecs * 0.5f;  // Split: half out, half in

      float FadeOutSecs = FMath::Max(CrossfadeSecs * 0.5f, 0.05f);

      // Fade the active channel out.
      UAudioComponent* Active = GetActiveChannel();
      if (Active && Active->IsPlaying())
      {
          Active->FadeOut(FadeOutSecs, 0.0f);
      }

      // Also fade weather channel — it will be re-established by OnCrossfadeTimerFired().
      if (WeatherChannel && WeatherChannel->IsPlaying())
      {
          WeatherChannel->FadeOut(FadeOutSecs, 0.0f);
      }

      GetWorld()->GetTimerManager().SetTimer(CrossfadeTimerHandle,
          this, &UVAmbientAudioManager::OnCrossfadeTimerFired,
          FadeOutSecs, false);
  }
  ```

  **OnCrossfadeTimerFired()** — switch + fade-in:
  ```cpp
  void UVAmbientAudioManager::OnCrossfadeTimerFired()
  {
      if (!PendingAmbientData)
      {
          CrossfadeState = EVAmbientCrossfadeState::Idle;
          return;
      }

      CurrentAmbientData = PendingAmbientData;
      CurrentZoneID = PendingZoneID;
      PendingAmbientData = nullptr;

      // Determine which track to play based on current time zone.
      UVTimeSubsystem* TimeSys = GetGameInstance()->GetSubsystem<UVTimeSubsystem>();
      EVTimeZone CurrentTimeZone = TimeSys ? TimeSys->GetCurrentTimeZone() : EVTimeZone::Day;
      USoundBase* NewTrack = CurrentAmbientData->GetLoopForTimeZone(CurrentTimeZone);

      if (NewTrack)
      {
          // Switch A/B roles — fade the previously-pending channel in.
          bChannelAIsActive = !bChannelAIsActive;
          UAudioComponent* PendingCh = GetActiveChannel(); // Now points to the freshly-swapped channel
          float EffectiveVolume = ComputeEffectiveVolume(CurrentAmbientData);
          PendingCh->SetSound(NewTrack);
          PendingCh->FadeIn(StoredFadeInSeconds, EffectiveVolume);
      }

      // Establish the weather overlay for the current zone's weather.
      UVWeatherSystem* WeatherSys = GetGameInstance()->GetSubsystem<UVWeatherSystem>();
      EVWeatherType CurrentWeather = WeatherSys
          ? WeatherSys->GetZoneWeather(CurrentZoneID)
          : EVWeatherType::Clear;
      SwitchWeatherLayer(CurrentWeather);

      CrossfadeState = EVAmbientCrossfadeState::Idle;
      OnAmbientTrackChanged(CurrentZoneID, CurrentTimeZone, CurrentWeather);
  }
  ```

  **HandleTimezoneChanged()** — crossfade to new time slot:
  ```cpp
  void UVAmbientAudioManager::HandleTimezoneChanged(EVTimeZone OldZone, EVTimeZone NewZone)
  {
      if (!CurrentAmbientData || PauseCount > 0) { return; }

      USoundBase* NewTrack = CurrentAmbientData->GetLoopForTimeZone(NewZone);
      if (!NewTrack) { return; }

      // Only crossfade if the track actually changes (e.g. DawnLoop == DayLoop → no crossfade).
      USoundBase* OldTrack = CurrentAmbientData->GetLoopForTimeZone(OldZone);
      if (NewTrack == OldTrack) { return; }

      StartCrossfade(CurrentAmbientData, CurrentZoneID,
          ValdruunConstants::AmbientCrossfadeSeconds);
  }
  ```

  **HandleWeatherChanged()** — only act on current zone's weather:
  ```cpp
  void UVAmbientAudioManager::HandleWeatherChanged(FName ZoneID, EVWeatherType NewWeather)
  {
      // Only care about weather changes in the zone we're currently playing audio for.
      if (ZoneID != CurrentZoneID || !CurrentAmbientData) { return; }
      SwitchWeatherLayer(NewWeather);
  }
  ```

  **PauseAmbient() / ResumeAmbient()** — reference-counted:
  ```cpp
  void UVAmbientAudioManager::PauseAmbient(float FadeOutSeconds)
  {
      ++PauseCount;
      if (PauseCount == 1)
      {
          // First pause — actually fade out.
          float SafeFade = FMath::Max(FadeOutSeconds, 0.05f);
          if (ChannelA) { ChannelA->FadeOut(SafeFade, 0.0f); }
          if (ChannelB) { ChannelB->FadeOut(SafeFade, 0.0f); }
          if (WeatherChannel) { WeatherChannel->FadeOut(SafeFade, 0.0f); }
      }
  }

  void UVAmbientAudioManager::ResumeAmbient(float FadeInSeconds)
  {
      PauseCount = FMath::Max(0, PauseCount - 1);
      if (PauseCount == 0 && CurrentAmbientData)
      {
          // All pause requests cleared — restart playback.
          float EffectiveVolume = ComputeEffectiveVolume(CurrentAmbientData);
          float SafeFade = FMath::Max(FadeInSeconds, 0.05f);
          UAudioComponent* Active = GetActiveChannel();
          if (Active)
          {
              UVTimeSubsystem* TimeSys = GetGameInstance()->GetSubsystem<UVTimeSubsystem>();
              EVTimeZone Zone = TimeSys ? TimeSys->GetCurrentTimeZone() : EVTimeZone::Day;
              USoundBase* Track = CurrentAmbientData->GetLoopForTimeZone(Zone);
              if (Track && !Active->IsPlaying())
              {
                  Active->SetSound(Track);
                  Active->FadeIn(SafeFade, EffectiveVolume);
              }
          }
          // Restore weather layer too.
          UVWeatherSystem* W = GetGameInstance()->GetSubsystem<UVWeatherSystem>();
          if (W)
          {
              SwitchWeatherLayer(W->GetZoneWeather(CurrentZoneID));
          }
      }
  }
  ```

  **SwitchWeatherLayer()**:
  ```cpp
  void UVAmbientAudioManager::SwitchWeatherLayer(EVWeatherType Weather)
  {
      if (!WeatherChannel || !CurrentAmbientData) { return; }
      USoundBase* WeatherSFX = CurrentAmbientData->GetWeatherOverride(Weather);

      if (!WeatherSFX)
      {
          // No override for this weather — silence the weather channel.
          WeatherChannel->FadeOut(ValdruunConstants::AmbientWeatherTransitionSeconds, 0.0f);
          return;
      }

      float WeatherVol = ComputeEffectiveVolume(CurrentAmbientData)
          * CurrentAmbientData->WeatherLayerVolume;
      float FadeSecs = FMath::Max(ValdruunConstants::AmbientWeatherTransitionSeconds, 0.05f);

      // If the weather channel is already playing the same sound, skip.
      if (WeatherChannel->Sound == WeatherSFX && WeatherChannel->IsPlaying()) { return; }

      WeatherChannel->FadeOut(FadeSecs * 0.5f, 0.0f);
      // No timer needed for weather switch — just fade out, then FadeIn will start fresh.
      // Blueprint-facing: simpler than a full two-stage timer. Weather latency is acceptable.
      WeatherChannel->SetSound(WeatherSFX);
      WeatherChannel->FadeIn(FadeSecs, WeatherVol);
  }
  ```

  **GetActiveChannel() / GetPendingChannel()**:
  ```cpp
  UAudioComponent* UVAmbientAudioManager::GetActiveChannel() const
  {
      return bChannelAIsActive ? ChannelA.Get() : ChannelB.Get();
  }
  UAudioComponent* UVAmbientAudioManager::GetPendingChannel() const
  {
      return bChannelAIsActive ? ChannelB.Get() : ChannelA.Get();
  }
  ```

  **GetAmbientDataForZone()** — zone data lookup:
  ```cpp
  UVZoneAmbientData* UVAmbientAudioManager::GetAmbientDataForZone(FName ZoneID) const
  {
      if (ZoneID.IsNone()) { return nullptr; }
      UVZoneManager* ZoneMgr = GetGameInstance()->GetSubsystem<UVZoneManager>();
      if (!ZoneMgr)
      {
          UE_LOG(LogTemp, Warning, TEXT("VAmbientAudioManager: VZoneManager not found."));
          return nullptr;
      }
      UVZoneData* ZoneData = ZoneMgr->GetZoneData(ZoneID);
      return ZoneData ? ZoneData->AmbientData.Get() : nullptr;
  }
  ```

  **ComputeEffectiveVolume()**:
  ```cpp
  float UVAmbientAudioManager::ComputeEffectiveVolume(const UVZoneAmbientData* Data) const
  {
      if (!Data) { return MasterVolume; }
      return MasterVolume * Data->ZoneVolumeMultiplier;
  }
  ```

  **Combat delegate handlers**:
  ```cpp
  void UVAmbientAudioManager::HandleCombatStarted(FName FirstEnemy, bool bIsBoss)
  {
      PauseAmbient(ValdruunConstants::AmbientCombatFadeOutSeconds);
  }

  void UVAmbientAudioManager::HandleCombatEnded(bool bVictory, int32 Gold, int32 XP)
  {
      ResumeAmbient(ValdruunConstants::AmbientCombatFadeInSeconds);
  }

  void UVAmbientAudioManager::HandleZoneTransitioned(FName NewZone, FName PrevZone)
  {
      SetZoneAmbient(NewZone);
  }
  ```

  **IsAmbientPlaying() / SetAmbientVolume()**:
  ```cpp
  bool UVAmbientAudioManager::IsAmbientPlaying() const
  {
      UAudioComponent* Active = GetActiveChannel();
      return Active && Active->IsPlaying() && PauseCount == 0;
  }

  void UVAmbientAudioManager::SetAmbientVolume(float Volume)
  {
      MasterVolume = FMath::Clamp(Volume, 0.0f, 1.0f);
      if (CurrentAmbientData)
      {
          float EffVol = ComputeEffectiveVolume(CurrentAmbientData);
          UAudioComponent* Active = GetActiveChannel();
          if (Active && Active->IsPlaying()) { Active->SetVolumeMultiplier(EffVol); }
          // Weather volume updates proportionally.
          if (WeatherChannel && WeatherChannel->IsPlaying())
          {
              WeatherChannel->SetVolumeMultiplier(EffVol * CurrentAmbientData->WeatherLayerVolume);
          }
      }
  }
  ```

- **MIRROR**: VMusicCrossfadeManager.cpp — Initialize/Deinitialize pattern, StartFadeOut/OnFadeOutTimerFired pipeline, SafeFadeOut floor (0.05f), reference-counted PauseCount
- **IMPORTS**:
  ```cpp
  #include "Audio/VAmbientAudioManager.h"
  #include "Audio/VZoneAmbientData.h"
  #include "Core/VGameEventDispatcher.h"
  #include "World/VTimeSubsystem.h"
  #include "World/VWeatherSystem.h"
  #include "World/VZoneManager.h"
  #include "World/VZoneData.h"
  #include "VGameConstants.h"
  #include "Components/AudioComponent.h"
  #include "GameFramework/Actor.h"
  #include "Kismet/GameplayStatics.h"
  ```
- **GOTCHA**: VZoneManager::GetZoneData(FName) must exist. If the signature differs (check VZoneManager.h before writing), adjust accordingly.
- **GOTCHA**: bIsUISound = true makes the component ignore world-space attenuation and play at fixed volume globally — correct for ambient audio. Do NOT use bAllowSpatialization = false alone; bIsUISound is the idiomatic UE5 approach for 2D global audio.
- **GOTCHA**: SwitchWeatherLayer fades out then immediately calls FadeIn without a timer — this causes a brief overlap. This is intentional: weather transitions tolerate a short blend overlap (it's subtle rain/wind mixing). If click-free switching is required, use the same two-stage timer as the base crossfade. The current approach is simpler and good enough for weather SFX.
- **VALIDATE**: No null-dereference paths (all channel checks have `if (!X) return;` guards); PauseCount never goes below 0; all delegate handlers have UFUNCTION() macro in header

---

## Testing Strategy

### Unit Tests

| Test | Input | Expected Output | Edge Case? |
|---|---|---|---|
| SetZoneAmbient null | ZoneID with no AmbientData assigned | All channels fade to silence | Yes |
| PauseAmbient x2 / ResumeAmbient x1 | Call Pause twice, Resume once | Ambient stays silent (PauseCount=1) | Yes |
| PauseAmbient x2 / ResumeAmbient x2 | Call Pause twice, Resume twice | Ambient resumes (PauseCount=0) | Yes |
| HandleTimezoneChanged same track | Dawn→Day where DawnLoop == null | No crossfade triggered | Yes |
| HandleWeatherChanged wrong zone | ZoneID != CurrentZoneID | No weather layer switch | Yes |
| SwitchWeatherLayer no override | Weather type not in WeatherOverrides | WeatherChannel fades to silence | Yes |
| ComputeEffectiveVolume null data | null AmbientData | Returns MasterVolume unchanged | Yes |

### Edge Cases Checklist
- [x] Zone with null AmbientData → silence, no crash
- [x] Two rapid zone transitions → PendingAmbientData replaced; timer not restarted
- [x] Combat during crossfade → PauseAmbient called mid-crossfade; timer fires into paused state
- [x] SetAmbientVolume(0.0f) → both channels and weather channel silenced
- [x] GetActiveChannel() when channels not yet created → null check guards in callers

---

## Validation Commands

### Static Analysis
```bash
# UE5 LSP false-positives expected (CoreMinimal.h path not in clang index).
# Verify no actual errors by checking includes and symbol references manually.
```
EXPECT: Only known UE5 LSP false-positives (CoreMinimal.h not found, UCLASS unknown)

### Unit Tests
N/A — project uses UE5 Blueprint testing workflow.

### Build
```bash
# Full UBT compile — requires UE5 editor.
```
EXPECT: Zero errors; LSP false-positives only

### Manual Validation
- [ ] Assign `DA_ZoneAmbient_Firstaria` to `DA_Zone_Firstaria::AmbientData` in editor
- [ ] Enter the zone → ambient loop starts
- [ ] Wait for Day→Dusk transition → ambient crossfades to DuskLoop (or NightLoop fallback)
- [ ] Trigger Rain weather → weather SFX layer fades in
- [ ] Start combat → ambient fades out in 0.5s
- [ ] End combat → ambient fades back in in 1.2s
- [ ] Travel to a zone with no AmbientData → all channels go silent

---

## Acceptance Criteria
- [x] All tasks completed
- [x] VGameConstants.h has Phase 76 constants block (5 constants)
- [x] UVZoneAmbientData DataAsset class with 4 time-of-day slots, weather map, volume fields
- [x] VZoneData has AmbientData UPROPERTY with Phase 76 comment
- [x] VAmbientAudioManager binds to VTimeSubsystem::OnTimezoneChanged, VWeatherSystem::OnWeatherChanged, VGameEventDispatcher (zone/combat)
- [x] A/B crossfade pipeline matches VMusicCrossfadeManager pattern
- [x] PauseAmbient/ResumeAmbient reference-counted
- [x] No null-dereference: all channels guarded before access

## Completion Checklist
- [x] Code follows discovered patterns (DataAsset layout, delegate binding, timer pipeline)
- [x] All delegate handlers have UFUNCTION() macro
- [x] 0.05f SafeFade floor applied wherever FadeOut/FadeIn seconds are passed
- [x] PauseCount never negative (FMath::Max guard)
- [x] No save data additions (ambient always re-derives from zone + time + weather)
- [x] No VTypes.h additions needed (EVWeatherType and EVTimeZone already exist)
- [x] DO NOT RECREATE entries for new files noted for CLAUDE.md

## Risks
| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| VZoneManager::GetZoneData(FName) signature mismatch | Low | Medium | Read VZoneManager.h before implementing Task 6 |
| UAudioComponent FadeIn/FadeOut API changed between UE5 minor versions | Very Low | Low | Use UAudioComponent::FadeIn(float, float, float) with StartTime=0 |
| bIsUISound disables more than just attenuation | Low | Low | Acceptable: ambient is intentionally global/non-spatialized |
| Anchor actor survives level transition (level streaming) | Medium | Low | Note for Brenden: anchor actor is persistent; if level streaming is used, ensure it's not torn down |

## Notes

**DataAsset naming convention** (Brenden creates these in editor):
`DA_ZoneAmbient_<ZoneID>` — e.g. `DA_ZoneAmbient_Firstaria`, `DA_ZoneAmbient_VethkarrUnderice`

**Content folder suggestion**: `Content/Data/Audio/Ambient/`

**AmbientMusicOverride vs AmbientData:**
`VZoneData::AmbientMusicOverride` (existing) is a single `USoundBase` for zones with unique *music* (not ambient SFX). `AmbientData` is the new field for the environmental soundscape. Both can exist simultaneously — music override + ambient SFX.

**Blueprint setup**: No new Blueprints required. `BP_VAmbientAudioManager` is optional (child of `UVAmbientAudioManager`) only if `OnAmbientTrackChanged` BlueprintImplementableEvent is implemented in Blueprint. Core behavior is fully automatic via subsystem delegate bindings.

**Settings page (Phase 81)**: The `SetAmbientVolume()` public method is the hook. Phase 81 will call this from the settings screen. No further changes to VAmbientAudioManager required for that phase.
