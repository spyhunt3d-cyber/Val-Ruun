#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"    // EVRaceType
#include "VGenericPortraitLibrary.generated.h"


// =============================================================================
// PORTRAIT POOL WRAPPER
// =============================================================================

/**
 * FVPortraitPool
 *
 * Wrapper struct so TMap<uint8, FVPortraitPool> is valid for UPROPERTY.
 * UHT does not allow TArray as a direct TMap value type.
 */
USTRUCT(BlueprintType)
struct FVPortraitPool
{
    GENERATED_BODY()

    /** Portrait textures for this race. Fill 4–8 entries per race. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
    TArray<TObjectPtr<UTexture2D>> Portraits;
};


// =============================================================================
// GENERIC PORTRAIT LIBRARY (Patch I)
// =============================================================================

/**
 * UVGenericPortraitLibrary
 *
 * A single shared DataAsset that holds portrait texture pools for each race.
 * Generic (ambient) NPCs who lack a UVNPCDisplayData pick a portrait from this
 * pool using a deterministic hash of their NPCID so the same NPC always has the
 * same face between sessions.
 *
 * DESIGN INTENT
 * ─────────────
 * Valdruun has hundreds of ambient NPCs (market vendors, guards, farmers).
 * Giving every one a dedicated portrait asset would be hundreds of assets.
 * Instead, each race gets a pool of 4–8 generic portrait textures. The pool
 * is large enough to prevent obvious repetition within one city district.
 *
 * HASH SELECTION
 * ─────────────
 * PickPortraitForNPC(NPCID, Race):
 *   1. Compute uint32 hash from NPCID string (GetTypeHash).
 *   2. Take index = hash % PortraitsByRace[Race].Num().
 *   3. Return that texture.
 * This is deterministic — same NPC always gets the same portrait with no
 * persistent state required.
 *
 * BLUEPRINT SETUP
 * ───────────────
 * Create one DA_GenericPortraitLibrary asset.
 * Assign it to VNPCManager::GenericPortraitLibrary in the Blueprint subclass.
 * Fill PortraitsByRace with 4–8 textures per race slot.
 *
 * Asset naming: DA_GenericPortraitLibrary (one global singleton asset)
 * Patch I — NPC Portrait Data
 * Phase 26 — NPC System
 */
UCLASS(BlueprintType)
class VALDRUUN_API UVGenericPortraitLibrary : public UDataAsset
{
    GENERATED_BODY()

public:

    /**
     * Portrait texture pools keyed by race.
     * Each race should have 4–8 textures for variety.
     * Key = EVRaceType cast to uint8.
     *
     * Assign in the editor via the DA_GenericPortraitLibrary asset.
     * 256×256 px recommended for generic portraits (lower res than named NPCs).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
    TMap<uint8, FVPortraitPool> PortraitsByRace;

    /**
     * Fallback portrait used when a race has no pool entries assigned yet.
     * Prevents null returns during development. Should be a neutral silhouette.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portraits")
    TObjectPtr<UTexture2D> FallbackPortrait;


    // ─────────────────────────────────────────────────────────────────────
    // PORTRAIT SELECTION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Select a deterministic portrait for the given NPC.
     * The same NPCID + Race combination always returns the same texture,
     * so generic NPCs have a stable face without persisting anything to disk.
     *
     * Returns FallbackPortrait if the race has no pool entries.
     * Logs a Verbose message on fallback (expected during asset development).
     *
     * @param NPCID  The unique NPC identifier. Drives the hash seed.
     * @param Race   Which race pool to sample from.
     */
    UFUNCTION(BlueprintPure, Category = "Portraits")
    UTexture2D* PickPortraitForNPC(FName NPCID, EVRaceType Race) const
    {
        const uint8 RaceKey = static_cast<uint8>(Race);
        const FVPortraitPool* Pool = PortraitsByRace.Find(RaceKey);

        if (!Pool || Pool->Portraits.IsEmpty())
        {
            UE_LOG(LogTemp, Verbose,
                TEXT("UVGenericPortraitLibrary::PickPortraitForNPC — "
                     "no portrait pool for race %d. Returning fallback."),
                static_cast<int32>(Race));

            return FallbackPortrait.Get();
        }

        // Deterministic hash: same NPC always maps to the same pool index.
        const uint32 Hash = GetTypeHash(NPCID);
        const int32  Index = static_cast<int32>(Hash % static_cast<uint32>(Pool->Portraits.Num()));

        return Pool->Portraits[Index].Get();
    }
};
