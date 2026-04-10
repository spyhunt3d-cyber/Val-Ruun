#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Particles/ParticleSystem.h"
#include "VTypes.h"     // EVStatusEffect
#include "VStatusEffectDisplayData.generated.h"

/**
 * UVStatusEffectDisplayData
 *
 * UDataAsset — one asset per status effect (14 total, one for each
 * EVStatusEffect value except None).
 *
 * Authoring: Create one asset per effect in Content/UI/StatusEffects/.
 * Convention: DA_Status_Bleed, DA_Status_Poison, … DA_Status_Echo.
 *
 * USAGE
 * ─────
 * VStatusTooltipWidget reads DisplayName and ShortDescription.
 * VActiveBuffPanelWidget reads Icon and IconColor.
 * VStatusEffectManager calls ApplicationParticle when applying an effect.
 * VNullriftStacks: use NullriftStackTextures[Stacks-1] for the aura icon.
 *
 * NullriftStack (IsNullrift = true) has special treatment throughout the UI:
 *   • StackCounterVisible = true — a number overlay shows current stack count.
 *   • NullriftStackTextures[0..4] replace Icon as stacks increase (5 images
 *     showing progressive corruption, from faint silver-white to full Null aura).
 *   • The aura icon pulses at the same frequency as VResonanceDiscComponent's
 *     proximity pulse when near a Null Anchor (art direction § 4).
 *
 * Phase 55 — Patch M
 */
UCLASS(BlueprintType)
class VGAME_API UVStatusEffectDisplayData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Which status effect this asset describes.
     * Must be unique across all VStatusEffectDisplayData assets.
     * EVStatusEffect::None is not a valid value — use it to mean "unset".
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVStatusEffect StatusEffect = EVStatusEffect::None;

    /**
     * Localized display name shown in the tooltip header and buff panel.
     * Short — max 16 characters.
     * Examples: "Bleeding", "Null Corruption", "Paranoia"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /**
     * One-line localized description of what the effect does.
     * Shown in the tooltip body (VStatusTooltipWidget) and bestiary.
     * Max 80 characters — must fit on one line at minimum resolution.
     * Examples: "Deals 5% max HP per turn for 3 turns."
     *           "Each stack reduces all stats by 20%."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText ShortDescription;


    // ─────────────────────────────────────────────────────────────────────
    // ICON
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Primary icon texture for this status effect.
     * Size: 64×64 px at 1x.
     * For NullriftStack, this is the Stage 1 (1-stack) icon.
     * Blueprint falls back to this when NullriftStackTextures is empty.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
    TObjectPtr<UTexture2D> Icon;

    /**
     * Tint color applied to the icon when rendered in the buff/debuff panel.
     * Use (1,1,1,1) white for full-color icons.
     * Debuffs: use the element color from AVHUD::GetElementColor for elemental effects.
     * NullriftStack: silver-white (0.894, 0.878, 0.878, 1.0) per art direction § 4.
     * Buffs (Frenzy): warm gold accent (0.588, 0.345, 0.002, 1.0).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
    FLinearColor IconColor = FLinearColor::White;


    // ─────────────────────────────────────────────────────────────────────
    // CLASSIFICATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * True if this effect is harmful to the character it is applied to.
     * All 14 registered effects except Frenzy are debuffs.
     * Note: Frenzy has mixed effect (ATK up, DEF down) — set IsDebuff = false,
     *       IsBuff = true to match tooltip border coloring.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
    bool IsDebuff = true;

    /**
     * True if this effect provides a net benefit (ATK or SPD increase).
     * Currently only Frenzy. Not mutually exclusive with IsDebuff in edge cases.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
    bool IsBuff = false;

    /**
     * True only for the NullriftStack effect.
     * When true, special treatment applies:
     *   • StackCounterVisible is forced true.
     *   • NullriftStackTextures are used instead of Icon as stacks increase.
     *   • The icon pulses in sync with the Resonance Disc proximity system.
     * Must be false for all other effects.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
    bool IsNullrift = false;

    /**
     * If true, a number badge is overlaid on the icon to show the current count.
     * Set true for NullriftStack (shows stack count 1–5).
     * False for all other effects (they do not stack).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Classification")
    bool StackCounterVisible = false;


    // ─────────────────────────────────────────────────────────────────────
    // PARTICLES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Particle effect played on the affected character when this status is applied.
     * Plays once, then stops. Duration should be under 1 second.
     * Examples: a red slash flash for Bleed; a frost burst for Frozen.
     * Leave null for effects with no application VFX (e.g. Dizzy relies on
     * the character sprite animation alone).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
    TObjectPtr<UParticleSystem> ApplicationParticle;

    /**
     * Particle effect that loops on the character while the effect is active.
     * Plays continuously until the effect expires or is removed.
     * Examples: dripping green mist for Poison; flickering embers for Burn;
     *           slow silver motes for NullriftStack.
     * Leave null for instantaneous effects with no visual lingering (e.g. Stun).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
    TObjectPtr<UParticleSystem> ActiveLoopParticle;

    /**
     * Particle effect played when the status expires naturally (turn counter hits 0).
     * Plays once. Can be null for silent expiry.
     * Examples: a small puff of grey smoke for Slow expiry;
     *           a dissipating crackle for Frozen breaking via physical hit.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Particles")
    TObjectPtr<UParticleSystem> ExpirationParticle;


    // ─────────────────────────────────────────────────────────────────────
    // NULLRIFT STACK TEXTURES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Progressive aura icon textures for NullriftStack, indexed 0–4.
     * Index 0 = 1 stack (faint corruption), Index 4 = 5 stacks (full Null aura).
     *
     * Each image should show visually increasing Null corruption severity:
     *   0: faint silver-white flicker at the character's edges
     *   1: partial desaturation of the sprite + silver veining
     *   2: heavy veining + visible dark motes
     *   3: near-full desaturation + pulsing aura ring
     *   4: full Null aura, black-and-silver, eyes of the Seraphveil visible
     *
     * Only used when IsNullrift = true. Must contain exactly 5 elements or be empty
     * (empty = fall back to Icon at all stack counts).
     * Size: 64×64 px at 1x, same spec as Icon.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NullriftStack",
              meta = (EditCondition = "IsNullrift"))
    TArray<TObjectPtr<UTexture2D>> NullriftStackTextures;
};
