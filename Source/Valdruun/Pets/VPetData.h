#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"          // for EVPetType
#include "VPetData.generated.h"

// Forward declarations — full headers not needed in a data-only header.
class UPaperFlipbook;
class UNiagaraSystem;
class AVPetCompanionActor;


/**
 * UVPetData
 *
 * Data asset defining a single cosmetic pet companion.
 * Create one of these in the editor per pet:
 *   DA_Pet_Kenai   — Content/Pets/
 *   DA_Pet_Diesel  — Content/Pets/
 *
 * VPetFollowerSubsystem reads these assets to spawn and configure pet actors.
 * The actual in-world behaviour is implemented in AVPetCompanionActor.
 *
 * PETS ARE PURELY COSMETIC — no combat function, no approval rating, no stat effect.
 * They follow the protagonist through the overworld and react to Nullrift corruption.
 *
 * GDD reference:       § companion-pets (valdruun_companion_pets.md)
 * ARCHITECTURE.md ref: § Pets module
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVPetData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique identifier for this pet.
     * Must match the FName used in save data and quest flags.
     * e.g. FName("Kenai") or FName("Diesel").
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FName PetID;

    /**
     * Name shown to the player in menus (e.g. "Kenai", "Diesel").
     * Localized text — fill in the editor per localization guidelines.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /**
     * Flavor text shown in the pet selection menu.
     * Brief mythological note about what kind of creature the pet is
     * (e.g. "Nekomata — a three-tailed spirit cat from old Maren lore").
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FText MythologyDescription;

    /**
     * Cat or Dog — used by Blueprint subclasses to select the correct animation
     * set and idle sound bank (cats mew, dogs huff).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    EVPetType PetType = EVPetType::Cat;


    // ─────────────────────────────────────────────────────────────────────
    // SPRITE & VISUAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The overworld sprite flipbook for this pet.
     * Paper2D Flipbook — contains walk, idle, sit, and (optionally) carried animations.
     * Assigned in the editor after the art asset is created.
     * May be null if the Blueprint subclass handles the sprite another way.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UPaperFlipbook> OverworldFlipbook;

    /**
     * Additive emissive color for the eye-light particle (the small glowing dots).
     * Kenai: amber / gold (#E8A020) → FLinearColor(0.91f, 0.63f, 0.13f, 1.0f)
     * Diesel: ice-white (#A8D4F0)   → FLinearColor(0.66f, 0.83f, 0.94f, 1.0f)
     * Read by Blueprint to drive the eye-light Niagara emitter color.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    FLinearColor EyeLightColor = FLinearColor(0.91f, 0.63f, 0.13f, 1.0f);

    /**
     * Niagara system for the pet's unique visual effect.
     * Kenai: NS_KenaiTailWisps (three bioluminescent blue-green wisp emitters).
     * Diesel: NS_DieselSpectralMarkings (emissive shimmer on white body markings).
     * May be null — pets without particle effects are still valid.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    TObjectPtr<UNiagaraSystem> TrailParticleSystem;

    /**
     * Emissive multiplier for the pet's marking glow (drives dynamic material instance).
     * Kenai default:  0.0 (no body glow — tail wisps are a separate Niagara system).
     * Diesel default: 2.4 (ValdruunConstants::DieselSpectralGlowIntensity).
     * Blueprint's OnPetInitialized() applies this to the dynamic material.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    float MarkingGlowIntensity = 0.0f;

    /**
     * Whether this pet visually flickers when Nullrift corruption is at Stage 3+.
     * Kenai: true  — she is a spirit creature; the Nullrift disrupts her coherence.
     * Diesel: false — she absorbs Nullrift visually; her black body masks any effect.
     *
     * When true, AVPetCompanionActor applies a sine-wave alpha flicker using
     * ValdruunConstants::PetNullriftFlickerAmplitude (doubles at Stage 4).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
    bool bFlickersNearNullrift = false;


    // ─────────────────────────────────────────────────────────────────────
    // ACTOR CLASS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The Blueprint actor class to spawn for this pet in the world.
     * Assign BP_Pet_Kenai for Kenai, BP_Pet_Diesel for Diesel.
     * If null, VPetFollowerSubsystem falls back to AVPetCompanionActor directly
     * (no Blueprint visuals — only valid for editor testing).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Actor")
    TSubclassOf<AVPetCompanionActor> PetActorClass;


    // ─────────────────────────────────────────────────────────────────────
    // FOLLOW BEHAVIOR
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Additional world-space offset applied on top of the breadcrumb trail position.
     * The trail already provides the X (depth) offset; this fine-tunes each pet's
     * personal position relative to the trail target.
     *
     * Kenai default:  FVector(0, 40, 0)   — slightly to the right, close
     * Diesel default: FVector(0, -50, 0)  — slightly to the left, further back
     * Z should be 0 — vertical position is handled by the terrain.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Follow")
    FVector FollowOffset = FVector(0.0f, 0.0f, 0.0f);


    // ─────────────────────────────────────────────────────────────────────
    // UNLOCK
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The VQuestManager decision flag name that, when set to UnlockFlagValue,
     * marks this pet as unlocked.
     *
     * Kenai:  "Pet_Kenai_Unlocked"
     * Diesel: "Pet_Diesel_Unlocked"
     *
     * VPetFollowerSubsystem::UnlockPet() is called by level Blueprints immediately
     * after setting this flag via VQuestManager::SetFlag().
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unlock")
    FName UnlockFlagName;

    /**
     * The flag value required for the unlock.
     * Always 1 in practice, but stored explicitly for clarity and extensibility.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unlock")
    int32 UnlockFlagValue = 1;

    /**
     * The game chapter during which this pet first becomes available.
     * For slot-select UI display only — gating logic is done via UnlockFlagName.
     * Kenai: Chapter 1 (early Act 1 exploration).
     * Diesel: Chapter 6 (Vethkarr, post-Archon Valdris).
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unlock")
    int32 UnlockChapter = 1;
};
