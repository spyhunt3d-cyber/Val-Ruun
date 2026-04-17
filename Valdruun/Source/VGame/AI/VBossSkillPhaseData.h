// VBossSkillPhaseData.h
// Describes what happens when a boss transitions into a new combat phase.
//
// This is NOT the skill list for a phase — that lives in VEnemySkillSet's
// FVPhaseSkillOverride array. This asset captures the transition EVENT:
//   - Which status effect is applied to the party on entry
//   - The telegraph announcement text displayed in the HUD
//   - Whether the boss's Null Shields are reset to a new count
//   - The voice line ID for Blueprint to play via VAudioManager
//
// Create one DataAsset per boss phase transition:
//   DA_BossPhase_<BossID>_Phase<N>  (e.g. DA_BossPhase_Zerathel_Phase2)
//
// Assign these in order to AVBossCharacter::PhaseDataAssets TArray.
// Index 0 = the transition INTO phase 1 (not the initial phase).
// The array length must match TotalPhaseTransitions on the boss.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
#include "VBossSkillPhaseData.generated.h"

/**
 * UVBossSkillPhaseData
 *
 * Read-only data describing a boss phase-transition event.
 * VBossCharacter::UpdatePhaseSkills reads this asset after calling
 * ExecutePhaseTransition() to apply party status and announce the phase.
 */
UCLASS(BlueprintType)
class VGAME_API UVBossSkillPhaseData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // -------------------------------------------------------------------------
    // Transition Identity
    // -------------------------------------------------------------------------

    /** 1-based phase number this data represents (e.g. 2 = entering phase 2).
     *  Informational only — the boss uses array index order, not this value. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Identity")
    int32 PhaseNumber = 2;

    /**
     * If true, this phase transition only fires on a New Game Plus playthrough.
     * On a standard run, AVBossCharacter::ExecutePhaseTransition advances
     * CurrentPhaseIndex but applies none of the phase effects — the transition
     * is silently consumed, leaving the boss in its previous phase's behavior.
     *
     * Use this for NG+ Archon rematch phases (GDD — "NG+ exclusive: Archon Rematches").
     * Assign to a DataAsset named DA_BossPhase_<BossID>_NGPlusPhase.
     * Designer adds one extra phase transition entry to each Archon's PhaseTransitions
     * in their UVEnemyData asset, with a matching DA pointing to this DataAsset.
     *
     * GDD reference: § NG+ — Archon Rematches (additional phase per Archon)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Identity")
    bool bRequiresNGPlus = false;

    /** Short title shown in the boss HUD phase banner (e.g. "PHASE II — Enraged").
     *  Localised. Blueprint displays this via OnPhaseTransition BIE. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Identity")
    FText PhaseBannerText;

    /** Flavour quote or roar text displayed below the banner (optional).
     *  Empty = no subtitle. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Identity")
    FText PhaseSubtitleText;

    // -------------------------------------------------------------------------
    // Party Debuff on Entry
    // -------------------------------------------------------------------------

    /** Status effect applied to ALL active party members when this phase begins.
     *  EVStatusEffect::None = no debuff (safe default). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Effects")
    EVStatusEffect PartyStatusOnEntry = EVStatusEffect::None;

    /** Number of NullriftStacks to add to each party member on entry.
     *  0 = none. Only meaningful if the boss is Seraphveil-affiliated. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Effects", meta = (ClampMin = "0", ClampMax = "5"))
    int32 NullriftStacksOnEntry = 0;

    // -------------------------------------------------------------------------
    // Shield Reset
    // -------------------------------------------------------------------------

    /** Number of Null Shield layers restored to the boss when this phase starts.
     *  0 = no shield reset. The boss regains this many layers regardless of
     *  remaining shields. Used to create a "second wind" moment. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Shield", meta = (ClampMin = "0", ClampMax = "5"))
    int32 RestoredShieldLayers = 0;

    /** Element type assigned to the restored shields.
     *  EVElementType::None = same element as original shields. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Shield")
    EVElementType RestoredShieldElement = EVElementType::None;

    // -------------------------------------------------------------------------
    // AI Behaviour
    // -------------------------------------------------------------------------

    /** Behaviour mode adopted immediately on phase entry.
     *  Should match the BehaviorModeOnEnter on the corresponding FVPhaseSkillOverride
     *  in the boss's UVEnemySkillSet. Both are set by the designer. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|AI")
    EVAIBehaviorMode BehaviorModeOnEntry = EVAIBehaviorMode::Aggressive;

    // -------------------------------------------------------------------------
    // Audio / Presentation
    // -------------------------------------------------------------------------

    /** Voice line ID for the boss's phase transition roar/dialogue.
     *  Blueprint passes this to VAudioManager::PlayVoiceLine().
     *  NAME_None = no voice line. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Audio")
    FName VoiceLineID;

    /** Music cue change ID for VMusicCrossfadeManager.
     *  NAME_None = no music change (phase uses the current kingdom track). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Audio")
    FName MusicCueOnEntry;

    // -------------------------------------------------------------------------
    // Summon on Entry (optional — some bosses spawn adds at phase start)
    // -------------------------------------------------------------------------

    /** Enemy IDs to summon immediately on phase entry.
     *  Empty = no summons. Resolved by the battle manager the same way
     *  Summon skill SummonEnemyIDs are. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase|Summon")
    TArray<FName> SummonEnemyIDsOnEntry;
};
