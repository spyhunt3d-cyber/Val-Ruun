#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
// EVMapIconType is defined in VMapIconData.h (canonical home — all icon types merged there).
#include "UI/VMapIconData.h"
#include "VMapDisplayData.generated.h"


// =============================================================================
// MAP DISPLAY DATA ASSET
// =============================================================================

/**
 * UVMapDisplayData
 *
 * A single global UDataAsset that holds all map-related visual assets:
 * location pin icons, region art textures, the Ley Line overlay, and the
 * Nullrift corruption overlay used by the world map and minimap widgets.
 *
 * DESIGN
 * ───────
 * One asset, assigned once in BP_VWorldMapWidget and BP_VMinimapWidget class defaults.
 * All icon and overlay lookups route through this asset at runtime so designers can
 * swap or update the art without touching Blueprint logic.
 *
 * ASSET NAMING
 * ─────────────
 * There is exactly ONE of these assets in the project: DA_MapDisplayData
 *
 * GDD reference: § 3.5 — World Map art, § 14 — Ley Beacon Network icons
 * Phase 38 Patch L — Map Visual Data
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVMapDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // LOCATION PIN ICONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * One icon texture per EVMapIconType, used by VWorldMapWidget and VMinimapWidget
     * to place location pins on the map.
     *
     * All pin textures should be square, ideally 32×32 or 64×64, with a transparent
     * background. Use the same size for all pin types so they scale consistently.
     *
     * Missing entries return nullptr from GetPinIcon(). Blueprint should fall back to
     * a generic circle icon for any nullptr result so pins always appear.
     *
     * Key = EVMapIconType cast to uint8 (TMap with uint8 keys is Blueprint-serializable;
     * TMap<EVMapIconType, ...> is not reliably supported in older UE5 versions).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map|Icons")
    TMap<uint8, TObjectPtr<UTexture2D>> LocationPinTextures;

    /**
     * Convenience getter — returns the pin icon for the given type, or nullptr if missing.
     * Blueprint widgets call this instead of accessing the TMap directly.
     *
     * @param IconType  The map icon category to look up.
     * @return          The icon texture, or nullptr if not assigned.
     */
    UFUNCTION(BlueprintPure, Category = "Map|Icons")
    UTexture2D* GetPinIcon(EVMapIconType IconType) const
    {
        // Cast the enum to uint8 to match the TMap key type.
        const TObjectPtr<UTexture2D>* Found = LocationPinTextures.Find(static_cast<uint8>(IconType));
        return Found ? Found->Get() : nullptr;
    }


    // ─────────────────────────────────────────────────────────────────────
    // REGION REVEAL ART
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Tiling parchment texture shown over revealed regions.
     * VWorldMapWidget applies this as a base layer on fully-revealed region overlays
     * so the map feels like hand-drawn Vethran cartography rather than a satellite image.
     * Recommended: 512×512 seamless parchment with transparency.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map|RegionArt")
    TObjectPtr<UTexture2D> RevealedRegionStyle;

    /**
     * Illustration texture shown over unrevealed/partially-revealed regions.
     * Should be a stylized "here be dragons" art piece — the GDD specifies each
     * kingdom's fog art should hint at the region's character without revealing specifics.
     * Recommended: 512×512 with soft alpha edges so it blends into revealed areas.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map|RegionArt")
    TObjectPtr<UTexture2D> UnrevealedRegionStyle;

    /**
     * The Seraphveil-locked icon overlaid on top of fogged Seraphveil-controlled regions.
     * Shown when bIsSeraphveilControlled=true on the UVMapRegionData, regardless of
     * whether the player has any other reveal for that region.
     * Should use a visually distinct design from other map overlays — recommended: a
     * stylized "sealed lock" in Seraphveil silver-and-void colors (#C0C0C0 / #1A1A2E).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map|RegionArt")
    TObjectPtr<UTexture2D> SeraphveilBlockedIcon;


    // ─────────────────────────────────────────────────────────────────────
    // PLAYER AND QUEST MARKERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Icon that marks the player's current position on the world map.
     * Recommended: 48×48, a distinct character silhouette or compass rose.
     * Should be visually prominent so the player can instantly locate themselves.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map|PlayerMarker")
    TObjectPtr<UTexture2D> PlayerPositionIcon;

    /**
     * Pulsing icon shown at the active quest's next objective location.
     * VWorldMapWidget animates this icon with a slow pulse (Blueprint-driven).
     * Recommended: 48×48, a glowing exclamation mark or quest journal motif.
     * Only one active quest marker shows on the map at a time.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map|PlayerMarker")
    TObjectPtr<UTexture2D> ActiveQuestMarkerIcon;


    // ─────────────────────────────────────────────────────────────────────
    // LEY LINE AND NULLRIFT OVERLAYS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Subtle full-map overlay texture showing the Ley Line network.
     * Drawn as a near-transparent layer on top of the fully-revealed world map.
     * The Ley Lines pulse faintly in the world map widget (Blueprint animation).
     *
     * Recommended: full-map resolution (2048×1024 for a wide map), showing the
     * network as thin glowing lines in the Vethran cyan color (#2FBFAF).
     * The VZoneManager::GetCurrentZoneNullriftLevel() can drive opacity here:
     * clean zones show the full network; corrupted zones dim their segment.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map|Overlays")
    TObjectPtr<UTexture2D> LeyLineTexture;

    /**
     * Silver corruption overlay drawn on zones with high Nullrift levels.
     * Tiled over individual zone map areas when NullriftLevel >= Stage2 (0.50+).
     * Opacity scales with the Nullrift level — Stage2=30% opacity, Stage3=60%,
     * Stage4(The Hush)=90% (near-full silver vein coverage).
     *
     * VWorldMapWidget reads VLeyLineSubsystem::GetZoneNullriftLevel() per zone
     * to set the overlay's material parameter at runtime.
     *
     * Recommended: 256×256 tiling silver-vein texture with soft transparency.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Map|Overlays")
    TObjectPtr<UTexture2D> NullriftOverlayTexture;
};
