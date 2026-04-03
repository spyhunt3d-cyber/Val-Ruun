#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"               // EVKingdom, EVElementType
#include "Sound/SoundBase.h"      // USoundBase
#include "VKingdomDisplayData.generated.h"

/**
 * UVKingdomDisplayData
 *
 * A display-only UDataAsset that stores all visual, audio, and UI assets for
 * one of the nine kingdoms of Valdruun. One asset per kingdom (9 total).
 *
 * This asset holds NO runtime game logic — it is read by UI systems:
 *   • VZoneTransitionWidget  — loading screen art, kingdom name, accent colors
 *   • VWorldMapWidget        — map region tint, fog art, revealed map art
 *   • VMinimapWidget         — minimap color tint per kingdom
 *   • VZoneManager           — reads DominantElement for weather defaults
 *
 * Asset naming convention: DA_Kingdom_<KingdomName>
 *   Examples: DA_Kingdom_Selmyra, DA_Kingdom_Rimvael, DA_Kingdom_Embral
 *
 * GDD reference: § 1 — World Overview, § 2 — The Nine Kingdoms
 * Phase 36 Patch K — Kingdom & Zone Display Data
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVKingdomDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which of the 9 kingdoms this asset represents.
     * VZoneManager matches this against UVZoneData::Kingdom to find the
     * correct display data when transitioning into a zone.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Identity")
    EVKingdom Kingdom = EVKingdom::None;

    /**
     * The kingdom's display name shown on the zone transition card.
     * e.g. "Selmyra", "Rimvael", "The Maren Court".
     * Keep short — the transition card has limited horizontal space.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Identity")
    FText KingdomName;

    /**
     * A one-line subtitle shown beneath the kingdom name on the transition card.
     * Conveys the kingdom's identity at a glance without lore overload.
     * e.g. "The Human Heartland", "The Veiled Ice Kingdom", "The Sky Isles".
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Identity")
    FText KingdomSubtitle;

    /**
     * The formal title of the kingdom's ruling authority.
     * Used in Codex entries, dialogue flavor, and chapter announcement cards.
     * e.g. "High Consul of Selmyra", "The Tidewarden", "The Ember Throne".
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Identity")
    FText RulerTitle;


    // ─────────────────────────────────────────────────────────────────────
    // VISUAL ASSETS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The kingdom's heraldic crest or seal symbol.
     * Displayed as a small icon in the corner of the zone transition card
     * and as a marker in the world map legend.
     * Recommended size: 128×128 px, transparent background.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Visual")
    TObjectPtr<UTexture2D> CrestTexture;

    /**
     * Full-screen background art shown during zone transitions into this kingdom.
     * Drawn behind the kingdom name and zone name text while the screen is black.
     * Recommended size: 1920×1080 px.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Visual")
    TObjectPtr<UTexture2D> LoadingScreenArt;

    /**
     * Wide-banner background art for chapter announcement cards.
     * Used when VGameFlowManager fires a chapter transition while the party is
     * in (or heading to) this kingdom.
     * Recommended size: 1920×600 px, horizontal composition.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Visual")
    TObjectPtr<UTexture2D> ChapterAnnouncementBG;

    /**
     * Color tint applied to this kingdom's region on the minimap overlay.
     * Helps the player distinguish kingdoms at a glance without zooming in.
     * Art direction: use the kingdom's signature hue at 50–70% saturation
     * so it reads clearly but doesn't overwhelm the map icons.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Visual")
    FLinearColor MinimapColorTint = FLinearColor::White;


    // ─────────────────────────────────────────────────────────────────────
    // UI ACCENT COLORS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Primary UI accent color for this kingdom.
     * Used for: zone transition card title text, panel borders, glow effects,
     * and any UI that reflects the current kingdom's identity.
     * Should be vivid and legible against both dark and light backgrounds.
     * e.g. Rimvael = cool glacier blue (#A0C8E8), Embral = bright ember orange (#FF6A00).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Colors")
    FLinearColor PrimaryColor = FLinearColor::White;

    /**
     * Secondary UI accent color for this kingdom.
     * Used for subtitles, supporting text, and decorative flourishes on
     * zone transition and map screens. Should complement PrimaryColor.
     * e.g. Rimvael = pale white (#E8F4FF), Embral = dark amber (#8B3A00).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Colors")
    FLinearColor SecondaryColor = FLinearColor::Gray;


    // ─────────────────────────────────────────────────────────────────────
    // ELEMENT IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The dominant elemental type of this kingdom.
     * Drives the default weather pool for zones in this kingdom
     * (e.g. Rimvael defaults to Snow, Embral defaults to Clear/Sandstorm-equiv).
     * Also displayed as an element badge on the zone transition card.
     *
     * Mapping (GDD § 2):
     *   Selmyra = None, Rimvael = Ice, Aethori = Air, MarenCourt = Water,
     *   Embral = Fire, Durmghal = Earth, Lumaveth = Light, Noxvael = Shadow,
     *   Ferakhul = None.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Element")
    EVElementType DominantElement = EVElementType::None;

    /**
     * Small icon representing the kingdom's dominant element.
     * Displayed next to the element name in map tooltips and the Codex.
     * Recommended size: 64×64 px, transparent background.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Element")
    TObjectPtr<UTexture2D> ElementIconTexture;


    // ─────────────────────────────────────────────────────────────────────
    // MUSIC
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The main daytime ambient music for this kingdom.
     * VZoneManager calls VAudioManager::SetCurrentKingdom() on zone entry —
     * the actual adaptive layer system is managed there. This field is stored
     * here for quick lookup in Blueprint (e.g. previewing music in the map screen).
     * For runtime music playback, use VAudioManager — do NOT play this directly.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Music")
    TObjectPtr<USoundBase> AmbientMusicAsset;

    /**
     * Alternate ambient music track for nighttime in this kingdom.
     * If null, the daytime track plays at all hours.
     * Blueprint can check VTimeSubsystem::IsNight() and switch to this asset
     * when the player is in this kingdom at night.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Music")
    TObjectPtr<USoundBase> AmbientNightMusicAsset;

    /**
     * Special music variant for when the zone's Nullrift level is Stage 3 or 4.
     * Adds bass drones and dissonant undertones to signal heavy corruption.
     * If null, no music change occurs when Nullrift reaches Stage 3.
     * Blueprint should check UVLeyLineSubsystem::GetZoneNullriftStage() and
     * switch to this asset when Stage >= Stage3.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Music")
    TObjectPtr<USoundBase> NullriftWeatherMusicAsset;


    // ─────────────────────────────────────────────────────────────────────
    // MAP REGION ART
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Decorative art shown over map regions the player has NOT yet visited.
     * Appears as a stylized fog, kingdom symbol, or silhouette over the area.
     * VWorldMapWidget uses this to obscure undiscovered regions, preserving
     * exploration mystery.
     * Recommended size: matches the kingdom's map region bounds.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Map")
    TObjectPtr<UTexture2D> FogArtTexture;

    /**
     * Background art for map regions of this kingdom that the player has visited.
     * Drawn beneath zone grid lines and location pins in VWorldMapWidget.
     * Provides visual distinctiveness between kingdoms on the map screen.
     * Recommended size: matches the kingdom's map region bounds.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kingdom|Map")
    TObjectPtr<UTexture2D> RevealedMapTexture;
};
