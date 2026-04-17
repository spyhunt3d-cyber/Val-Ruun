#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "VTypes.h"
#include "VBaseCharacter.generated.h"

// Forward declarations for combat components.
// All components live in Source/VGame/Combat/ and are created
// in AVBaseCharacter's constructor via CreateDefaultSubobject.
class UVCombatComponent;
class UVStatusEffectManager;
class UVBreakSystem;
class UVBurstSystem;
class UVBuffStackManager;  // Phase 51 — Party Buff Stack Manager

// Phase 97: VClassBase data asset holds stat growth grades and mastery info.
// Forward-declared here; included in VBaseCharacter.cpp where it is used.
class UVClassBase;

/**
 * AVBaseCharacter
 *
 * The shared base class for every character in Valdruun:
 * the protagonist, all companions, and all enemies.
 *
 * Owns the character's stats (FVCharacterStats), handles all
 * HP/MP changes, manages leveling through the XP curve, and
 * holds the Phase 3 combat components as forward-declared pointers.
 *
 * Do NOT subclass this directly for enemies unless they need the
 * full leveling system. Minimal enemies can use a lighter data asset.
 *
 * See ARCHITECTURE.md § 3 (Character System) for the full spec.
 */
UCLASS(Abstract)
class VGAME_API AVBaseCharacter : public ACharacter
{
	GENERATED_BODY()

public:

	AVBaseCharacter();

protected:

	/** Called when the game starts — validates that BaseStats were set up correctly. */
	virtual void BeginPlay() override;

	/** Called every frame only when a subclass enables it (disabled by default). */
	virtual void Tick(float DeltaTime) override;


	// ─────────────────────────────────────────────────────────────────────
	// IDENTITY
	// ─────────────────────────────────────────────────────────────────────

public:

	/**
	 * The name shown in the HUD turn queue and in dialogue.
	 * Set this in the editor (or via Blueprint) for each character.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
	FText DisplayName;

	/**
	 * Which row this character currently occupies on the battlefield.
	 * Affects damage dealt and received — see VGameConstants.h for
	 * the per-row multipliers (MeleeDamageVanguard, DefenseBonusRearguard, etc.).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	EVBattleRow BattleRow = EVBattleRow::Vanguard;


	// ─────────────────────────────────────────────────────────────────────
	// STATS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * The character's raw base stats (HP, MP, ATK, DEF, SPD, MAG, RES, Level, XP).
	 *
	 * IMPORTANT: Never read BaseStats directly for gameplay math.
	 * Use GetStatWithModifiers() instead — it applies buffs, debuffs,
	 * equipment bonuses, status effect penalties, and difficulty scaling.
	 *
	 * BaseStats are only the "naked" numbers before any modifiers.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
	FVCharacterStats BaseStats;

	/**
	 * Temporary stat modifiers currently active on this character.
	 * Populated by UVSkillEffectBuff::Execute(); each entry has a BuffID
	 * to prevent duplicate stacking when the same skill is cast again.
	 * VCombatComponent decrements TurnsRemaining each turn and removes 0-count entries.
	 * GetStatWithModifiers() reads this array — Phase 51 will wire the multiplier logic.
	 *
	 * Phase 50 — Skill Effect Executor
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Stats")
	TArray<FVActiveBuff> ActiveBuffs;


	// ─────────────────────────────────────────────────────────────────────
	// PHASE 3 COMPONENTS (forward-declared — null until Phase 3)
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Manages ATB+ turn order, the three-action economy (Primary / Reaction / Quick),
	 * and coordinates all other combat subsystems (status effects, burst, break, momentum).
	 * Created in the constructor — never null on a properly initialized character.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UVCombatComponent> CombatComponent;

	/**
	 * Applies, ticks down, and removes all 14 status effects on this character
	 * (Bleed, Poison, Burn, Stun, Dizzy, Frozen, Blind, Slow, Paranoia,
	 *  NullriftStack, Stagger, Frenzy, Brunt, Echo).
	 * Created in the constructor — never null on a properly initialized character.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UVStatusEffectManager> StatusEffectManager;

	/**
	 * Manages Null Shield layers and the Stagger state.
	 * For player-controlled characters: shield array stays empty (no shields).
	 * For enemies: InitializeShields() populates the layer stack before battle.
	 * Created in the constructor — never null on a properly initialized character.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UVBreakSystem> BreakSystem;

	/**
	 * Manages the Burst Bar (0–100) and the Burst Phase window for this character.
	 * Bar fills from dealing/taking damage and perfect parries.
	 * Burst Phase is a real-time free-attack window (4–5 seconds).
	 * Created in the constructor — never null on a properly initialized character.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UVBurstSystem> BurstSystem;

	/**
	 * Tracks all active buff and debuff modifiers on this character.
	 * Separate from VStatusEffectManager (which handles behavior-altering statuses like
	 * Bleed, Stun, Frozen). This component handles STAT MODIFIERS: ATK buffs, DEF debuffs,
	 * Frenzy's paired ATK/DEF modifiers, racial bonuses, and enemy debuffs.
	 *
	 * GetStatWithModifiers() calls BuffStackManager->GetTotalStatModifier() and
	 * GetTotalFlatBonus() for each stat to fold active buffs into the live stats.
	 *
	 * Created in the constructor — never null on a properly initialized character.
	 * Phase 51 — Party Buff Stack Manager
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UVBuffStackManager> BuffStackManager;


	// ─────────────────────────────────────────────────────────────────────
	// CLASS DATA (Phase 97)
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * DataAsset defining the class this character belongs to.
	 * Assign in the editor (or from CompleteCharacterCreation for the protagonist).
	 *
	 * Used by:
	 *   • GetStatWithModifiers() — to apply the Level 20 Class Mastery bonus (+15% to
	 *     the class's primary stat identified by StatGrowthProfile grade).
	 *   • ApplyStatGrowth() in VProtagonist and VCompanion — to call
	 *     ClassDataAsset->ApplyStatGrowth(BaseStats) with the correct grade table.
	 *
	 * Null is safe: the mastery bonus and grade-based growth are simply skipped
	 * when ClassDataAsset is not assigned (e.g., generic enemies).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Class")
	TObjectPtr<UVClassBase> ClassDataAsset;


	// ─────────────────────────────────────────────────────────────────────
	// CORE COMBAT FUNCTIONS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Apply elemental damage to this character.
	 *
	 * This is the game's custom damage entry point — it is NOT overriding
	 * ACharacter::TakeDamage (which uses a different FDamageEvent signature).
	 * The engine's TakeDamage is left untouched; this function is how
	 * Valdruun's combat system deals damage.
	 *
	 * Applies Amount directly to CurrentHP (resistance/element logic goes
	 * in GetStatWithModifiers; callers are expected to pre-apply it).
	 * Calls Die() automatically when HP hits 0.
	 *
	 * @param Amount      Damage after resistances have already been applied by the caller.
	 * @param Element     The elemental type of this hit. EVElementType::None = physical.
	 * @param DamageInstigator  The AActor responsible (used for kill attribution and log).
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	virtual void TakeDamage(float Amount, EVElementType Element, AActor* DamageInstigator);

	// Bring the engine's TakeDamage overload into scope alongside our custom one.
	// Without this, -Woverloaded-virtual fires because our signature (float, EVElementType, AActor*)
	// differs from APawn's (float, FDamageEvent const&, AController*, AActor*).
	using APawn::TakeDamage;

	/**
	 * Restore HP. Caps at MaxHP. Logs a warning if called on a dead character
	 * (use a dedicated revive function for that, not Heal).
	 *
	 * @param Amount  Raw heal amount before any modifiers.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	virtual void Heal(float Amount);

	/**
	 * Spend MP. Returns false if the character cannot afford the cost —
	 * the caller should cancel the skill and show a "Not enough MP" message.
	 *
	 * @param Amount  MP to spend.
	 * @return        True if the MP was deducted successfully; false if insufficient.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	virtual bool UseMP(float Amount);

	/**
	 * Handle character death. Sets bIsDead, zeros HP, plays the death event,
	 * and notifies the combat queue to remove this character from the turn order.
	 * Safe to call multiple times — no-ops if already dead.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	virtual void Die();

	/**
	 * Returns true if this character is alive (HP > 0 and not flagged as dead).
	 * Use this everywhere instead of checking BaseStats.CurrentHP directly.
	 */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsAlive() const;

	/**
	 * Return effective stats with ALL modifiers applied:
	 * status effect penalties, equipment bonuses, row position modifiers,
	 * and live difficulty scaling from VDifficultySubsystem.
	 *
	 * ALWAYS use this for gameplay math, never BaseStats directly.
	 *
	 * Phase 3 note: Status effect and equipment modifiers are stubs until
	 * VStatusEffectManager and VInventoryComponent are implemented.
	 */
	UFUNCTION(BlueprintPure, Category = "Stats")
	virtual FVCharacterStats GetStatWithModifiers() const;


	// ─────────────────────────────────────────────────────────────────────
	// PROGRESSION
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Add XP and trigger LevelUp() automatically if a threshold is crossed.
	 * Handles multi-level gains (e.g., a large XP award that spans two levels).
	 *
	 * @param Amount  XP to add. Ignored if <= 0.
	 */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	virtual void AddXP(float Amount);

	/**
	 * Increment Level by 1, call ApplyStatGrowth(), grant Skill Points
	 * (2 base + 1 every 5 levels), update XPToNextLevel, and fire
	 * ApplyLandmarkBonus() for milestone levels (5, 10, 15, 20, 25, 30).
	 *
	 * Do not call this directly — call AddXP() instead, which calls this
	 * automatically when the XP threshold is met.
	 */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	virtual void LevelUp();

	/**
	 * Return the total cumulative XP needed to reach a given level from level 1.
	 * Used by AddXP() and LevelUp() to compute per-level XP thresholds.
	 *
	 * Based on the milestone values in GDD Technical § 5.1.
	 * Intermediate levels are linearly interpolated between milestones.
	 *
	 * @param Level  Target level. Clamped to [1, LevelCapNewGamePlus].
	 * @return       Cumulative XP required.
	 */
	UFUNCTION(BlueprintPure, Category = "Progression")
	static float GetCumulativeXPForLevel(int32 Level);


	// ─────────────────────────────────────────────────────────────────────
	// BLUEPRINT EVENTS
	// These are "hooks" Blueprints can implement to drive visuals/audio
	// without any C++ code. They're declared here, implemented in Blueprint.
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Called immediately after Die() fires.
	 * Implement in Blueprint to play the death animation, spawn VFX, etc.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Combat")
	void OnDied();

	/**
	 * Called at the end of LevelUp() after all stat changes are applied.
	 * Implement in Blueprint to play the level-up fanfare.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Progression")
	void OnLeveledUp(int32 NewLevel);

	/**
	 * Bring a dead character back to life with 0 current HP.
	 * Clears bIsDead so Heal() calls can restore HP afterward.
	 * After calling Revive(), always follow with Heal(Amount) to restore HP.
	 * VItemCombatUse (ReviveDust) uses this to respect the protected bIsDead field.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void Revive();

	/**
	 * Fully restore this character's HP and MP to their maximum values.
	 * Also clears bIsDead so downed characters are revived.
	 * Used by VInnRestSequenceWidget on inn rest — all party members are
	 * fully healed without consuming items or triggering combat logic.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void FullRestore();


protected:

	// ─────────────────────────────────────────────────────────────────────
	// PROTECTED OVERRIDABLE HOOKS
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * Apply class-specific stat growth for the newly reached level.
	 * Base implementation is a no-op — VProtagonist and VCompanion
	 * will override this to use the grade tables from GDD § 5.4
	 * (S/A/B/C/D growth grades per stat per class).
	 */
	virtual void ApplyStatGrowth();

	/**
	 * Fire any gameplay effects that unlock at milestone levels
	 * (Lv5 second weapon slot, Lv10 Burst extension, etc.).
	 * VProtagonist overrides this to handle protagonist-specific unlocks
	 * (half-race second passive at Lv15, Full Mastery at Lv30).
	 *
	 * @param NewLevel  The level that was just reached.
	 */
	virtual void ApplyLandmarkBonus(int32 NewLevel);


	// ─────────────────────────────────────────────────────────────────────
	// INTERNAL STATE
	// ─────────────────────────────────────────────────────────────────────

	/**
	 * True once Die() has been called. Guards against duplicate death triggers.
	 * Reset to false when a battle begins (via VCombatComponent in Phase 3).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bIsDead = false;
};
