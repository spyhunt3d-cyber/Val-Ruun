#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VTypes.h"
// Full include required — TObjectPtr<UVEnemySkillSet> appears in a UPROPERTY,
// and UE reflection needs the complete type definition (not just a forward declaration).
#include "VEnemySkillSet.h"
#include "VEnemyData.generated.h"

// Forward declaration — VLootTable is in Items/ and we only need a pointer here.
class UVLootTable;


// =============================================================================
// ENEMY TIER ENUM
// =============================================================================

/**
 * EVEnemyTier
 *
 * Enemy power rank from weakest (F) to final-boss class (EX).
 * Tier determines the enemy's stat budget, Null Shield count, and XP/gold range.
 *
 * F  = Weakling    — fodder enemies, no shields, minimal HP (Chapters 1–2)
 * E  = Common      — standard field enemies, up to 1 shield layer (Chapters 1–4)
 * D  = Strong      — tougher field enemies, 1–2 shield layers (Chapters 2–5)
 * C  = Elite       — miniboss-level field enemies, 2–3 shields (Chapters 3–6)
 * B  = Lieutenant  — named field enemies, 3 shields, status effects (Chapters 4–7)
 * A  = Champion    — mini-boss encounters, 3–4 shields (Chapters 5–8)
 * S  = Archon      — regional boss, 4–5 shields, phase system (one per kingdom)
 * SS = Null Archon — Nullrift-corrupted Archon, 5 shields, Riftborn aura
 * EX = Seraphveil  — true final boss; Archon of Null, multi-phase, unique mechanics
 */
UENUM(BlueprintType)
enum class EVEnemyTier : uint8
{
    F   UMETA(DisplayName = "F — Weakling"),
    E   UMETA(DisplayName = "E — Common"),
    D   UMETA(DisplayName = "D — Strong"),
    C   UMETA(DisplayName = "C — Elite"),
    B   UMETA(DisplayName = "B — Lieutenant"),
    A   UMETA(DisplayName = "A — Champion"),
    S   UMETA(DisplayName = "S — Archon"),
    SS  UMETA(DisplayName = "SS — Null Archon"),
    EX  UMETA(DisplayName = "EX — Seraphveil")
};


// =============================================================================
// BOSS PHASE DATA STRUCT
// =============================================================================

/**
 * FVBossPhaseData
 *
 * Defines one phase transition threshold for a boss character.
 * VBossCharacter reads PhaseTransitions from UVEnemyData and transitions
 * when CurrentHP falls below HPThresholdPercent.
 *
 * Phase 0 is always the opening state (no entry needed for it).
 * Each entry in PhaseTransitions defines the NEXT phase change.
 *
 * Example — 2-phase Archon (1 entry in PhaseTransitions):
 *   PhaseTransitions[0].HPThresholdPercent = 0.50 → Phase 2 begins at 50% HP
 *
 * Example — 3-phase Archon (2 entries in PhaseTransitions):
 *   PhaseTransitions[0].HPThresholdPercent = 0.66 → Phase 2 begins at 66% HP
 *   PhaseTransitions[1].HPThresholdPercent = 0.33 → Phase 3 begins at 33% HP
 *
 * Fill entries in descending HP order (highest threshold first).
 * VBossCharacter will warn and ignore entries beyond index 1 (max 3 phases total).
 */
USTRUCT(BlueprintType)
struct FVBossPhaseData
{
    GENERATED_BODY()

    /**
     * HP fraction (0.0–1.0) at which this phase transition fires.
     * Phase transition triggers the moment HP drops at or below this value.
     * Example: 0.50 = fires when the boss reaches exactly 50% HP or lower.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss Phase",
        meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float HPThresholdPercent = 0.5f;

    /**
     * Null Shield configuration that REPLACES the current shields on transition.
     * Usually the same or higher element count than the opening phase, giving the
     * player a fresh Break challenge mid-fight.
     *
     * Leave empty to leave shields as-is (already depleted shields stay depleted).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss Phase")
    TArray<EVElementType> NewShieldElements;

    /**
     * Status effect applied to ALL alive party members when this phase begins.
     * EVStatusEffect::None = no mass status on transition.
     *
     * Archon-tier bosses typically apply Brunt (makes the party feel the
     * new phase land as a threat). Seraphveil uses NullriftStack on transition.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss Phase")
    EVStatusEffect TransitionStatusEffect = EVStatusEffect::None;
};


// =============================================================================
// MAIN DATA ASSET
// =============================================================================

/**
 * UVEnemyData
 *
 * UDataAsset that fully defines one enemy type in Valdruun.
 * All enemy-specific values (stats, shields, rewards, AI behavior flags,
 * and boss phase configuration) live here rather than on the actor class.
 * This follows the data-driven design rule from CLAUDE.md.
 *
 * HOW TO CREATE IN THE EDITOR
 * ────────────────────────────
 * Content Browser → right-click → Miscellaneous → Data Asset → UVEnemyData.
 * Naming convention: DA_Enemy_<EnemyID>
 * Examples: DA_Enemy_IceShard, DA_Enemy_VerdantArchon, DA_Enemy_SeraphveilForm1
 *
 * HOW IT IS USED IN CODE
 * ──────────────────────
 * • VEnemyCharacter::InitializeFromData(Data)  — stats, shields, name
 * • VBossCharacter::InitializeFromData(Data)   — also reads PhaseTransitions
 * • VRiftbornCharacter::InitializeFromData()   — validates bIsRiftborn
 * • VEnemyAIController::HandleTurnBegun()      — reads AI behavior flags
 *
 * GDD reference:       § 3 — Enemy Design, § 3.1 — Enemy Tiers
 * ARCHITECTURE.md ref: § 5 — AI Module, VEnemyData
 */
UCLASS(BlueprintType)
class VGAME_API UVEnemyData : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // IDENTITY
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Unique machine-readable ID for this enemy type.
     * Used as a key in DataTables, quest kill-objective checks, and bestiary.
     * Examples: "IceShard", "VerdantArchon", "SeraphveilFinalForm"
     *
     * No spaces. Use PascalCase. Must be unique across all DA_Enemy_ assets.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName EnemyID;

    /**
     * Name shown in the HUD turn queue, bestiary, and enemy HP bars.
     * For Riftborn variants, prefix the display name with "Riftborn "
     * (e.g., "Riftborn Ice Shard") so players can distinguish them at a glance.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    /**
     * Enemy power tier (F=weakest → EX=final boss).
     * See EVEnemyTier for full descriptions of each tier's role and expected stats.
     * VBossCharacter requires Tier >= S. VRiftbornCharacter is typically C through SS.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVEnemyTier Tier = EVEnemyTier::E;

    /**
     * The primary element this enemy uses for its elemental skills.
     * The AI on Normal/Hard difficulty will pick this element for ElementalSkill actions.
     *
     * EVElementType::None = non-elemental (physical only). For F/E-tier simple enemies.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EVElementType PrimaryElement = EVElementType::None;

    /**
     * True if this enemy is a Riftborn — a creature warped by Nullrift corruption.
     * Riftborn enemies pulse a Nullrift aura that adds NullriftStack to the party
     * at the start of every Riftborn turn.
     *
     * Use AVRiftbornCharacter (not AVEnemyCharacter) as the actor class for Riftborn.
     * This flag is additional validation that the correct class is assigned.
     * VRiftbornCharacter::BeginPlay() logs an error if this is false on a Riftborn actor.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    bool bIsRiftborn = false;

    /**
     * Phase 82 — Which death visual/audio effect plays when this enemy is defeated.
     * Routed through VEnemyDeathSystem; Blueprint handles per-type VFX and SFX.
     * Set to RiftbornDissolve for all Riftborn, ArchonDestruction for all Archons.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|Death")
    EVEnemyDeathType DeathType = EVEnemyDeathType::StandardPhysical;


    // ─────────────────────────────────────────────────────────────────────
    // BASE STATS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Base HP before difficulty and chapter scaling are applied.
     *
     * VEnemyCharacter::InitializeFromData applies:
     *   FinalMaxHP = BaseHP * DifficultyHPMultiplier * ChapterScalingMultiplier
     *
     * Scale to Tier: F≈80, E≈120, D≈220, C≈400, B≈700, A≈1200, S≈3000, SS≈4500, EX≈8000
     * (These are Chapter 1 Normal baselines — adjust freely in the editor.)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1.0"))
    float BaseHP = 120.0f;

    /**
     * Base ATK (physical attack power) before difficulty and chapter scaling.
     *
     * FinalATK = BaseATK * DifficultyATKMultiplier * ChapterScalingMultiplier
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1.0"))
    float BaseATK = 20.0f;

    /**
     * Base DEF (physical damage reduction).
     * Not scaled by difficulty — difficulty increases enemy offense, not defense,
     * to avoid sponge fights that feel unfair on harder settings.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.0"))
    float BaseDEF = 10.0f;

    /**
     * Base SPD (speed) — determines turn order in the ATB+ turn queue.
     * Higher SPD enemies act before lower SPD party members.
     * Ties broken by the order characters were added to the TurnQueue.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1.0"))
    float BaseSPD = 10.0f;

    /**
     * Base MAG (elemental attack power) — used when the enemy uses ElementalSkill.
     * If PrimaryElement is None, this value is unused.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.0"))
    float BaseMAG = 10.0f;

    /**
     * Base RES (elemental/magical resistance).
     * Not scaled by difficulty (same reasoning as DEF).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.0"))
    float BaseRES = 8.0f;


    // ─────────────────────────────────────────────────────────────────────
    // NULL SHIELDS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The Null Shield layer configuration on Normal difficulty.
     * Each element in this array = one shield layer, broken by matching that element.
     * Index 0 is the OUTERMOST layer (broken first).
     *
     * VEnemyCharacter passes this to VBreakSystem::InitializeShields(), which
     * adjusts count for difficulty:
     *   Easy: removes the innermost layer (count - 1, minimum 1)
     *   Normal: unchanged
     *   Hard: adds one copy of the innermost layer (count + 1)
     *
     * Tier guidelines:
     *   F:  leave empty (no shields at all)
     *   E:  0–1 layers
     *   D:  1–2 layers
     *   C:  2–3 layers
     *   B:  3 layers
     *   A:  3–4 layers
     *   S:  4–5 layers (full 5 recommended for Archons)
     *   SS: 5 layers (always maximum)
     *   EX: 5 layers per phase
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shields")
    TArray<EVElementType> BaseShieldElements;


    // ─────────────────────────────────────────────────────────────────────
    // AI BEHAVIOR FLAGS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The status effect this enemy prefers to apply when the AI chooses StatusSkill.
     * On Normal difficulty: used if the target doesn't already have this effect.
     * On Hard difficulty: highest-priority action (checked before ElementalSkill).
     *
     * EVStatusEffect::None = this enemy has no preferred status action.
     * When None, the AI falls back to ElementalSkill or BasicAttack.
     *
     * B-tier and above enemies should have a preferred status for combat variety.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
    EVStatusEffect PreferredStatusEffect = EVStatusEffect::None;

    /**
     * The skill repertoire for this enemy. Assign DA_SkillSet_<EnemyID> here.
     * Null = legacy behaviour only (the AI uses EVAIActionType flags below).
     * When non-null, VEnemyAIDecisionTree takes over skill selection each turn
     * via the weighted-random pipeline and ExecuteAISkill BIE fires instead of
     * the legacy ExecuteAITurn BIE — both can coexist without breaking old Blueprints.
     *
     * PHASE 73 addition. Leave null for all existing enemies until their DataAssets
     * are created in the editor — they will continue using the legacy action path.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
    TObjectPtr<UVEnemySkillSet> SkillSet;

    /**
     * True if this enemy has a healing skill it can use on itself.
     * When true and HP falls at or below HealSelfHPThreshold, the AI on
     * Normal/Hard difficulty will choose HealSelf instead of an attack.
     *
     * Blueprint must implement the actual healing animation and HP restoration.
     * Typically reserved for C-tier and above (Elite+).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
    bool bCanHealSelf = false;

    /**
     * HP fraction (0.0–1.0) at or below which the AI will consider healing itself.
     * Only relevant when bCanHealSelf is true.
     * Example: 0.30 = AI considers HealSelf at 30% HP or lower.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI",
        meta = (EditCondition = "bCanHealSelf", ClampMin = "0.0", ClampMax = "1.0"))
    float HealSelfHPThreshold = 0.30f;


    // ─────────────────────────────────────────────────────────────────────
    // BOSS PHASES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Phase transition configuration for boss enemies (Tier S, SS, EX).
     * Non-boss enemies (F through A) leave this array empty.
     *
     * Fill entries in DESCENDING threshold order (highest HP percentage first):
     *   Index 0 → first phase change (e.g., 0.66 = Phase 2 at 66% HP)
     *   Index 1 → second phase change (e.g., 0.33 = Phase 3 at 33% HP)
     *
     * Maximum supported: 2 entries (3-phase boss). VBossCharacter logs a warning
     * and ignores any entries beyond index 1.
     *
     * When a threshold is crossed (HP drops at or below the value):
     *   • VBossCharacter::TakeDamage() calls CheckPhaseTransition().
     *   • Shields are reset to NewShieldElements (new Break challenge).
     *   • TransitionStatusEffect is applied to all alive party members.
     *   • The BlueprintImplementableEvent OnPhaseTransition(NewPhase) fires.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss Phases")
    TArray<FVBossPhaseData> PhaseTransitions;


    // ─────────────────────────────────────────────────────────────────────
    // DISPLAY (Patch F — Phase 22 Bestiary)
    //
    // Visual and text data used by the HUD, bestiary, battle UI, and
    // defeat screens. None of these fields affect combat logic — they are
    // purely presentation data. Assign in the editor after filling in stats.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Small portrait texture shown in the ATB+ turn queue strip.
     * Should be a tight crop of the enemy sprite at roughly 64×64 px.
     * Used by VHUD to display the enemy's turn icon alongside party members.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    TObjectPtr<UTexture2D> PortraitTexture;

    /**
     * Full bestiary illustration — the detailed art shown in the enemy's
     * bestiary entry after it is unlocked by first encounter.
     * Recommended size: 512×512 or 512×768 (portrait orientation).
     *
     * Before the entry is unlocked, VBestiaryWidget shows a silhouette
     * of this texture instead (via a desaturate + darken material param).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    TObjectPtr<UTexture2D> BestiaryIllustration;

    /**
     * What this creature looked like BEFORE Nullrift corruption — shown
     * as a secondary image in the bestiary entry for Riftborn enemies.
     * Only meaningful when bIsRiftborn is true. Leave null for normal enemies.
     *
     * Example: A Riftborn Ice Wolf's BeforeCorruptionTexture shows the
     * healthy wolf; the BestiaryIllustration shows the corrupted form.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display",
        meta = (EditCondition = "bIsRiftborn"))
    TObjectPtr<UTexture2D> BeforeCorruptionTexture;

    /**
     * Badge tint color for this enemy's tier badge in the bestiary grid.
     * Assign a distinct color per tier so the player can scan visually.
     * Suggested palette (fill in the editor):
     *   F = #7A7A7A (grey)    E = #9DB87A (muted green)
     *   D = #78A8C8 (blue)    C = #C8A84A (gold)
     *   B = #C87050 (orange)  A = #9870C8 (purple)
     *   S = #D45050 (red)     SS = #500050 (deep purple)
     *   EX = #C8A800 (bright gold)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    FLinearColor TierBadgeColor = FLinearColor(0.5f, 0.5f, 0.5f, 1.0f);

    /**
     * Icon texture for the primary element — shown next to the element name
     * in the turn queue tooltip and bestiary entry.
     * Should match the PrimaryElement field above.
     * Leave null for PrimaryElement == None (physical-only enemies).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display")
    TObjectPtr<UTexture2D> ElementIconTexture;

    /**
     * One to two sentences of in-world flavor text for the bestiary entry.
     * Written in third person, present tense, as if from a naturalist's field
     * notes. Example: "The Vethkarrn Ice Shard hovers on razor winds, carving
     * prey with crystallised breath. Sailors call it the 'sky-knife.'"
     *
     * Shown in full after the entry is unlocked. Hidden before unlock.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display|Bestiary")
    FText BestiaryLoreText;

    /**
     * Short location description shown under the zone name in the bestiary.
     * Example: "Found in glacial tundra north of Vethkarr."
     * Example: "Lurks in the flooded ruins of the Maren Coast."
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display|Bestiary")
    FText BestiaryLocationText;

    /**
     * For Riftborn enemies only: the name of the original creature type
     * before Nullrift corruption transformed it.
     * Shown as "Formerly: [OriginalCreatureType]" in the bestiary entry.
     * Example: "Dire Wolf", "Mountain Bear", "Selmyra Forest Sprite"
     *
     * Leave empty for non-Riftborn enemies. Only editable when bIsRiftborn is true.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Display|Bestiary",
        meta = (EditCondition = "bIsRiftborn"))
    FText OriginalCreatureType;


    // ─────────────────────────────────────────────────────────────────────
    // VISUAL EFFECTS (Patch F — Phase 22 Bestiary)
    //
    // Particle systems for combat visual feedback. Referenced by Blueprint
    // to spawn the correct VFX at the right moment. Leave null to use the
    // default system-wide fallback particles.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Particle effect played when this enemy dies.
     * Blueprint should spawn this at the enemy's world position and then
     * call Die() (or let Die() fire after the animation ends).
     * Null = use the default death burst defined in the Blueprint base class.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    TObjectPtr<UParticleSystem> DeathParticleSystem;

    /**
     * Particle effect played when this enemy takes damage (any hit).
     * Typically a small impact flash at the hit location.
     * Null = no per-enemy override; Blueprint base class handles generic hit.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    TObjectPtr<UParticleSystem> HitParticleSystem;

    /**
     * Particle effect played when this enemy is Staggered (all Null Shield
     * layers broken). Should be more dramatic than the normal hit effect —
     * the player just achieved a Break, which is a major combat milestone.
     * Null = use the default stagger burst defined in the Blueprint base class.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    TObjectPtr<UParticleSystem> StaggerParticleSystem;


    // ─────────────────────────────────────────────────────────────────────
    // REWARDS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * XP granted to the party on defeat.
     * Shared across all active party members; bench members receive half (0.5x)
     * via VCompanionManager::GrantXPToAll().
     *
     * Suggested baseline by tier (Normal difficulty, Chapter 1):
     *   F=50   E=100   D=200   C=500   B=1000
     *   A=2000  S=5000  SS=8000  EX=15000
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards", meta = (ClampMin = "0"))
    int32 XPReward = 100;

    /**
     * Gold (Vethri) granted to the party on defeat.
     * Added directly to the protagonist's inventory gold total.
     *
     * Suggested baseline by tier:
     *   F=5   E=15   D=30   C=80   B=150
     *   A=300  S=800  SS=1200  EX=3000
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards", meta = (ClampMin = "0"))
    int32 GoldReward = 20;

    /**
     * The loot table that defines what items (and bonus gold / Unveiled Marks)
     * this enemy drops on defeat.
     *
     * Null = enemy drops only the base GoldReward, no items.
     * Assign DA_Loot_<EnemyID> here in the editor.
     * VLootManager reads this on NotifyEnemyDefeated().
     *
     * Phase 27 — Loot System.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards")
    TObjectPtr<UVLootTable> LootTable;
};
