#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "VMapIconData.generated.h"


/**
 * EVMapIconType
 *
 * Classifies every kind of point-of-interest shown on the minimap and compass.
 * One icon asset is assigned per type in UVMapIconData.
 *
 * GDD § 3.5 (Waystones), § 5.1 (Quests), § 8.1 (Guild Post)
 * Art direction doc § 4 (HUD philosophy — "stone and light", functional)
 */
UENUM(BlueprintType)
enum class EVMapIconType : uint8
{
    /**
     * The Inn / rest point in a settlement.
     * Shown always once the player has visited a city for the first time.
     */
    Inn         UMETA(DisplayName = "Inn"),

    /**
     * The Unveiled Guild Post board.
     * Shown in cities that have a recruitable Guild Post.
     */
    GuildPost   UMETA(DisplayName = "Guild Post"),

    /**
     * An activated Ley Beacon (Waystone).
     * Shown after UnlockBeacon() fires for this beacon ID.
     * Unactivated beacons are NOT shown on the minimap — discovery is earned.
     */
    LeyBeacon   UMETA(DisplayName = "Ley Beacon"),

    /**
     * The active quest's next objective target.
     * Only one QuestObjective marker is shown at a time — the current step.
     * Changes when the player completes the current objective.
     */
    QuestObjective  UMETA(DisplayName = "Quest Objective"),

    /**
     * An interactive chest (AVChestInteractable).
     * Shown only for nearby, unopened chests within MinimapMarkerRevealRadius.
     * Disappears once the chest is opened (IsOpened() == true).
     */
    Chest       UMETA(DisplayName = "Chest"),

    /**
     * A named NPC the player can speak to (AVNPCInteractable with a non-empty name).
     * Shown within MinimapNPCRevealRadius. Does not show generic ambient NPCs.
     */
    NPC         UMETA(DisplayName = "NPC"),

    /**
     * A visible, nearby enemy.
     * Shown only within MinimapEnemyRevealRadius.
     * Hidden when enemies are far away or when the player is in a safe zone.
     */
    Enemy       UMETA(DisplayName = "Enemy"),

    /**
     * A boss zone entrance or the current boss arena boundary.
     * Shown when the player is near a VDungeonZone with a boss encounter.
     * Displayed as a danger indicator on the minimap border, not as a pin.
     */
    BossZone    UMETA(DisplayName = "Boss Zone"),

    /**
     * The main entrance/exit gate of a city.
     * Shown at all times once the city has been visited.
     * Helps the player navigate back out of dense city interiors.
     */
    CityGate    UMETA(DisplayName = "City Gate"),

    /**
     * Null Anchor location. Shown when VNullAnchorManager reports Located or better.
     * Hidden (Unknown) anchors do not appear on the map.
     */
    NullAnchor      UMETA(DisplayName = "Null Anchor"),

    /**
     * Dungeon entrance. Only shown when a region is FullyRevealed.
     */
    Dungeon         UMETA(DisplayName = "Dungeon"),

    /**
     * Generic fast-travel point (non-Beacon). Includes story-granted warp points
     * and guild teleport nodes that bypass the beacon activation requirement.
     */
    FastTravelPoint UMETA(DisplayName = "Fast Travel Point"),

    /**
     * The protagonist's own position marker.
     * Always rendered at the center of the minimap.
     * Uses a distinct arrow-shaped icon showing facing direction.
     */
    Protagonist UMETA(DisplayName = "Protagonist"),

    /**
     * An active party companion's position in the overworld.
     * Shown slightly behind the protagonist along the breadcrumb trail.
     */
    Companion   UMETA(DisplayName = "Companion"),

    /**
     * A pet companion following the protagonist.
     * Small indicator near the protagonist marker.
     */
    Pet         UMETA(DisplayName = "Pet")
};


/**
 * FVMapIconEntry
 *
 * The full visual spec for one map icon type.
 * Stored in UVMapIconData::IconEntries, one entry per EVMapIconType value.
 */
USTRUCT(BlueprintType)
struct FVMapIconEntry
{
    GENERATED_BODY()

    /**
     * The icon texture displayed on the minimap and compass for this marker type.
     * All icons should be square, power-of-two textures (recommended: 32×32 or 64×64).
     * Rendered with the TintColor applied as a multiply-blend on top.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
    TObjectPtr<UTexture2D> IconTexture;

    /**
     * Base tint color applied to the icon texture.
     * Allows a single white/grey source texture to serve multiple icon types.
     *
     * Recommended tints (from art direction doc § 4 color system):
     *   Inn:           warm gold (#C4960A) — the standard UI accent
     *   GuildPost:     warm gold (#C4960A) — same as inn, but with a distinct shape
     *   LeyBeacon:     silver-white (#E0DEDE) — Nullrift/Vethran aesthetic
     *   QuestObjective:warm gold (#C4960A) — prominent, matches the accent system
     *   Chest:         amber (#B87A10) — wealth indicator
     *   NPC:           off-white (#E8E4D8) — neutral, readable
     *   Enemy:         ember red (#C83A1A) — danger
     *   BossZone:      ember red (#C83A1A) pulsing — extreme danger
     *   CityGate:      off-white (#E8E4D8) — informational
     *   Protagonist:   warm gold (#C4960A) — player always stands out
     *   Companion:     pale blue (#A8C8E0) — distinct from player
     *   Pet:           soft green (#70A870) — nature/companion feel
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
    FLinearColor TintColor = FLinearColor::White;

    /**
     * Display size of this icon relative to the minimap's base icon scale.
     * 1.0 = default size (MinimapIconBaseSize from VGameConstants).
     * Quest objective and player markers are typically 1.2–1.5.
     * Chest and NPC icons are typically 0.8.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon",
              meta = (ClampMin = "0.25", ClampMax = "3.0"))
    float SizeScale = 1.0f;

    /**
     * Z-order priority for this icon type on the minimap.
     * Higher values render on top. Quest objective and protagonist should
     * have the highest values to ensure they're never obscured.
     *
     * Recommended order:
     *   Protagonist = 100, QuestObjective = 90, Companion/Pet = 80,
     *   Enemy = 70, NPC = 60, LeyBeacon = 50, Inn/GuildPost = 40,
     *   Chest = 30, CityGate = 20, BossZone = 10
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon",
              meta = (ClampMin = "0", ClampMax = "100"))
    int32 RenderPriority = 50;

    /**
     * True if this icon type pulses (scale oscillates) when visible.
     * Use for QuestObjective and BossZone to draw the player's attention.
     * Pulse rate is controlled by MinimapIconPulseFrequency in VGameConstants.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
    bool bPulses = false;

    /**
     * True if the icon always shows regardless of distance from the protagonist.
     * Use for Inn, GuildPost, LeyBeacon, CityGate — persistent landmarks.
     * False = only shown within MinimapMarkerRevealRadius.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
    bool bAlwaysVisible = false;
};


/**
 * UVMapIconData
 *
 * A DataAsset that holds the full icon set for the minimap and compass.
 * Create one instance: DA_MapIconData, assigned in BP_VMinimapWidget and
 * BP_VCompassWidget class defaults.
 *
 * One FVMapIconEntry per EVMapIconType value. Missing entries log a warning
 * and render nothing — always fill all 13 entries before shipping.
 *
 * The per-kingdom tint colors for the minimap background are also stored here,
 * since they are visual constants that belong with the map art system.
 * Kingdom IDs match the VKingdomIDs namespace defined in VTypes.h.
 *
 * Art direction doc § 4 (HUD philosophy), § 6 (kingdom aesthetics)
 * Phase: 20 (Minimap and Compass)
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVMapIconData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // MAP ICONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * One FVMapIconEntry per EVMapIconType.
     * Key = EVMapIconType cast to uint8. Fill all 13 entries.
     *
     * VMinimapWidget and VCompassWidget call GetIconEntry() to retrieve
     * the correct visual spec for any marker.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icons")
    TMap<uint8, FVMapIconEntry> IconEntries;

    /**
     * Returns the icon entry for the given type, or a default (empty) entry if missing.
     * Logs a warning on first miss so the artist knows to fill in the DataAsset.
     *
     * @param IconType  The marker type to look up.
     * @return          The matching FVMapIconEntry, or a default entry.
     */
    UFUNCTION(BlueprintPure, Category = "Icons")
    FVMapIconEntry GetIconEntry(EVMapIconType IconType) const;


    // ─────────────────────────────────────────────────────────────────────
    // KINGDOM MINIMAP TINTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Per-kingdom tint color applied to the minimap background texture.
     * Key = Kingdom ID FName from VKingdomIDs namespace in VTypes.h:
     *   "Selmyra", "Rimvael", "Aethori", "MarenCourt",
     *   "Embral", "Durmghal", "Lumaveth", "Noxvael", "Ferakhul"
     *
     * Colors are derived from the Environmental Lighting table in the art direction doc § 3:
     *   Selmyra:    #C4AA70 — warm gold (4800K afternoon sun)
     *   Rimvael:    #7AB8D8 — ice blue (8000K cold)
     *   Aethori:    #C8D8E8 — pale silver-sky (6500K neutral)
     *   MarenCourt: #5090B8 — ocean blue-grey (6000K cool)
     *   Embral:     #C85028 — amber-red (2200K fire/lava)
     *   Durmghal:   #5080B0 — crystal blue (7000K cave light)
     *   Lumaveth:   #C0A830 — gold-green (3800K warm gold)
     *   Noxvael:    #3030A0 — ghost-light deep blue (1800K)
     *   Ferakhul:   #487040 — jungle green (5200K filtered)
     *
     * VMinimapWidget calls GetKingdomTint(CurrentKingdomID) each time the
     * player enters a new zone. The minimap background lerps to the new tint.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kingdom Tints")
    TMap<FName, FLinearColor> KingdomTints;

    /**
     * Returns the minimap background tint for the given kingdom.
     * Falls back to the default neutral color if the kingdom isn't in the map.
     *
     * @param KingdomID  The kingdom FName from VKingdomIDs namespace.
     * @return           The tint color for that kingdom's minimap.
     */
    UFUNCTION(BlueprintPure, Category = "Kingdom Tints")
    FLinearColor GetKingdomTint(FName KingdomID) const;

    /**
     * The default minimap tint used when the kingdom is unknown or not yet set.
     * Matches the primary UI panel color from art direction doc § 4: #0E1A2E.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kingdom Tints")
    FLinearColor DefaultTint = FLinearColor(0.055f, 0.102f, 0.180f, 1.0f); // #0E1A2E

    // ─────────────────────────────────────────────────────────────────────
    // BACKGROUND TEXTURES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The base minimap background texture.
     * This is a generic stone/slate circle texture that receives the kingdom tint.
     * The tint is applied as a multiply-blend in the material.
     * Replace with per-zone hand-painted maps in Phase 38 (World Map).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background")
    TObjectPtr<UTexture2D> MinimapBackgroundTexture;

    /**
     * Circular mask texture applied to the minimap to clip it to a round shape.
     * A simple black-and-white circle gradient (white = show, black = clip).
     * Used by the minimap material as an opacity mask.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background")
    TObjectPtr<UTexture2D> MinimapMaskTexture;

    /**
     * The compass bar background texture — a thin horizontal strip.
     * Sits at the top center of the HUD and scrolls as the player rotates.
     * The texture should tile horizontally (360° of compass directions).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background")
    TObjectPtr<UTexture2D> CompassBarTexture;

    /**
     * The compass north-marker texture. Centered needle/indicator for N.
     * Rendered stationary at the center of the compass bar; the bar scrolls under it.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background")
    TObjectPtr<UTexture2D> CompassNeedleTexture;
};
