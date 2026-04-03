#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"

// UTexture2D — campfire scene background artwork and the new-scene indicator icon.
#include "Engine/Texture2D.h"

// USoundBase — ambient sound loop played during the campfire scene.
#include "Sound/SoundBase.h"

#include "VCampfireDisplayData.generated.h"


/**
 * UVCampfireDisplayData
 *
 * A DataAsset that holds the visual and audio presentation properties for
 * one campfire scene shown in VCampfireSystem.
 *
 * CREATE ONE ASSET PER SCENE in the Content Browser:
 *   DA_Campfire_Keth_Scene01, DA_Campfire_Seriva_Scene02, etc.
 * The SceneID must match the SceneID in the corresponding FVCampfireScene
 * registered with UVCampfireSystem.
 *
 * HOW IT IS USED
 * ───────────────
 * When VCampfireSystem fires a scene via TriggerInnRest(), the campfire
 * dialogue widget looks up the matching UVCampfireDisplayData by SceneID and:
 *   1. Displays the BackgroundTexture as the full-screen scene backdrop.
 *   2. Applies the CampfireLightColor as the warm tint on the overlay vignette.
 *   3. Plays the AmbientSoundAsset as a looping background audio track.
 *   4. Shows the NewSceneIndicatorIcon on the scene list if this is the
 *      first time the player has seen this scene.
 *
 * The KingdomZone field tells Blueprint which campfire prop variant to load
 * (different kingdoms have different campfire aesthetics — Firstaria uses
 * a stone hearth, Scorchwall uses ember pots, Cloudfall uses sky-lanterns).
 *
 * SEPARATION OF CONCERNS
 * ───────────────────────
 * FVCampfireScene (existing, registered in UVCampfireSystem) holds runtime
 * logic — which companions are present, approval gate, prerequisite quest,
 * expiry quest. UVCampfireDisplayData holds VISUAL presentation only.
 * They link via the shared SceneID FName.
 *
 * ALL FIELDS ARE FILLED IN THE UE5 EDITOR BY BRENDEN.
 *
 * GDD reference:       § 13 — Campfire / Inn Scenes
 * ARCHITECTURE.md ref: § 7 — VCampfireSystem
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVCampfireDisplayData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY (links to FVCampfireScene)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Must match the SceneID on the corresponding FVCampfireScene registered
     * in UVCampfireSystem. This is the key the campfire widget uses to find
     * the correct display data for the currently playing scene.
     * Convention: "<CompanionID>_Scene<N>" — e.g., "Keth_Scene01", "Keth_Seriva_Pair02"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName SceneID;

    /**
     * The kingdom or geographic zone where this campfire scene takes place.
     * Used by the campfire prop Blueprint to select the correct environment
     * set dressing (hearth style, foliage, night sky variant).
     * Must match a known zone tag in VDungeonZone or a city tag from VCityIDs.
     * Examples: "Firstaria", "Scorchwall", "Cloudfall", "Tidegate", "Maulvast"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName KingdomZone;


    // ─────────────────────────────────────────────────────────────────────
    // BACKGROUND ART
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Full-screen illustration displayed as the backdrop for this campfire scene.
     * This is hand-painted 2D artwork unique to each scene — not a screenshot.
     * Recommended size: 1920×1080 px (full HD), no transparency needed.
     * The dialogue widget renders this behind all text and character sprites.
     * Ensure art style matches the kingdom's palette from the Art Direction doc.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background Art")
    TObjectPtr<UTexture2D> BackgroundTexture;


    // ─────────────────────────────────────────────────────────────────────
    // LIGHTING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The warm tint color of the campfire light overlay applied to the scene.
     * Used by the vignette overlay material as its EmissiveColor parameter.
     * Different kingdoms have different fire colors:
     *   Firstaria  — warm orange-amber  (1.0, 0.55, 0.1, 1.0)
     *   Scorchwall — bright ember-red   (1.0, 0.25, 0.05, 1.0)
     *   Cloudfall  — cool sky-blue      (0.3, 0.6, 1.0, 1.0) (lanterns, not fire)
     *   Maulvast   — deep bronze-gold   (0.8, 0.5, 0.05, 1.0)
     * Keep alpha at 1.0 — intensity is controlled by the material's scalar param.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting")
    FLinearColor CampfireLightColor = FLinearColor(1.0f, 0.55f, 0.1f, 1.0f);


    // ─────────────────────────────────────────────────────────────────────
    // AUDIO
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Ambient sound played on loop for the duration of this scene.
     * Should be a seamlessly looping audio asset.
     * The campfire dialogue widget plays this via a UAudioComponent and stops it
     * when the scene ends (no fade — the music system handles the cross-fade).
     * Examples: A_Campfire_Crackling_Loop, A_Rain_Soft_Loop, A_Wind_Cloudfall_Loop
     * Null is valid — some scenes use only music (no ambient SFX).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
    TObjectPtr<USoundBase> AmbientSoundAsset;


    // ─────────────────────────────────────────────────────────────────────
    // UI INDICATORS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Small icon overlaid on the scene's row in the campfire scene list to
     * indicate that this scene is new (not yet viewed by the player).
     * 32×32 px. Typically a small glowing dot or star shape.
     * The campfire list widget shows this overlay when the scene ID is NOT
     * present in UVCampfireSystem::PlayedScenes.
     * Assign a shared "New" icon — this does not need to be scene-specific.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI")
    TObjectPtr<UTexture2D> NewSceneIndicatorIcon;
};
