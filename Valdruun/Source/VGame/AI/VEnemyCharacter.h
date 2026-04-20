#pragma once

#include "CoreMinimal.h"
#include "Characters/VBaseCharacter.h"
#include "VEnemyData.h"
#include "VEnemyCharacter.generated.h"

// Forward declarations for Phase 100 HP bar widget members.
// Full headers are included in VEnemyCharacter.cpp.
class UWidgetComponent;
class UVEnemyHPBarWidget;


/**
 * AVEnemyCharacter
 *
 * The base class for all enemy actors in Valdruun.
 * Inherits from AVBaseCharacter, which provides HP/MP, stats, combat components,
 * XP gain, and death handling. AVEnemyCharacter adds enemy-specific initialization
 * from a UVEnemyData asset and difficulty-scaled stat setup.
 *
 * SUBCLASSES
 * ───────────
 * AVBossCharacter      — adds the boss phase system (HP threshold transitions)
 * AVRiftbornCharacter  — adds the Nullrift aura (NullriftStack pulse each turn)
 *
 * HOW TO PLACE AN ENEMY IN A LEVEL
 * ──────────────────────────────────
 * 1. Create a UVEnemyData asset (DA_Enemy_<Name>) with stats and shields filled in.
 * 2. Place an AVEnemyCharacter (or a Blueprint subclass BP_Enemy_<Name>) in the level.
 * 3. Assign the data asset to the EnemyDataAsset property in the Details panel.
 * 4. InitializeFromData() runs automatically in BeginPlay — no manual setup needed.
 * 5. The battle manager sets the TurnQueue and calls BeginTurn() to start combat.
 *
 * WHAT HAPPENS IN InitializeFromData()
 * ──────────────────────────────────────
 * 1. DisplayName and base stats (HP, ATK, DEF, SPD, MAG, RES) are copied from Data.
 * 2. HP and ATK are scaled by the live difficulty and chapter multipliers:
 *      FinalMaxHP  = BaseHP  * DifficultyHPMultiplier  * ChapterMultiplier
 *      FinalBaseATK = BaseATK * DifficultyATKMultiplier * ChapterMultiplier
 * 3. CurrentHP is set to FinalMaxHP (enemy starts at full health).
 * 4. VBreakSystem::InitializeShields() is called with the shield element array
 *    from the data asset, which applies the difficulty modifier (+/-1 layer).
 *
 * DEATH BEHAVIOR
 * ───────────────
 * Die() is overridden to grant XP and gold to the party before calling Super::Die().
 * XP is granted via VCompanionManager::GrantXPToAll() (bench members get 0.5x).
 *
 * GDD reference:       § 3 — Enemy Design, § 3.1 — Enemy Tiers
 * ARCHITECTURE.md ref: § 5 — AI Module, AVEnemyCharacter
 */
UCLASS()
class VGAME_API AVEnemyCharacter : public AVBaseCharacter
{
    GENERATED_BODY()

public:

    AVEnemyCharacter();

protected:

    /**
     * Calls InitializeFromData(EnemyDataAsset) after the world is ready.
     * Logs an error if EnemyDataAsset is not assigned in the editor.
     */
    virtual void BeginPlay() override;


public:

    // ─────────────────────────────────────────────────────────────────────
    // DATA ASSET
    // ─────────────────────────────────────────────────────────────────────

    /**
     * The data asset defining this enemy's stats, element, shields, and rewards.
     *
     * REQUIRED — AVEnemyCharacter cannot initialize properly without this.
     * Assign in the editor Details panel, or in a Blueprint class default.
     *
     * Naming convention: DA_Enemy_<EnemyID>
     * Example: DA_Enemy_IceShard, DA_Enemy_VerdantArchon
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
    TObjectPtr<UVEnemyData> EnemyDataAsset;


    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Load all stats and shields from the given data asset and apply
     * difficulty and chapter scaling. Called automatically from BeginPlay().
     *
     * Can also be called manually by the battle manager if enemies are
     * pooled and reused across multiple encounters in the same session.
     *
     * Steps:
     *   1. Copy DisplayName from Data.
     *   2. Copy base stats (HP, ATK, DEF, SPD, MAG, RES) into BaseStats.
     *   3. Read live difficulty and chapter from VDifficultySubsystem.
     *   4. Apply HP scaling:  BaseStats.MaxHP = BaseHP * HPMult * ChapterMult
     *   5. Apply ATK scaling: BaseStats.ATK   = BaseATK * ATKMult * ChapterMult
     *   6. Set CurrentHP = MaxHP (full health at spawn).
     *   7. Call BreakSystem->InitializeShields(Data->BaseShieldElements, Difficulty).
     *   8. Call OnEnemyInitialized(Data) for Blueprint entrance hooks.
     *
     * @param Data  Enemy data asset. Must not be null — logs Error and returns early if null.
     */
    UFUNCTION(BlueprintCallable, Category = "Enemy")
    virtual void InitializeFromData(UVEnemyData* Data);


    // ─────────────────────────────────────────────────────────────────────
    // COMBAT OVERRIDES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Override Die() to grant XP and gold to the party before calling Super::Die().
     *
     * XP grant:   VCompanionManager::GrantXPToAll(XPReward)
     *             Active party members get full XP; bench members get 0.5x.
     * Gold grant: Added to the inventory (Phase 6 VInventoryComponent).
     *             If inventory is not yet available, logs the amount and skips.
     */
    virtual void Die() override;


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the data asset assigned to this enemy.
     * VEnemyAIController reads this to access PreferredStatusEffect,
     * PrimaryElement, bCanHealSelf, and HealSelfHPThreshold.
     *
     * Returns nullptr if no data asset has been assigned (configuration error).
     */
    UFUNCTION(BlueprintPure, Category = "Enemy")
    UVEnemyData* GetEnemyData() const;

    /**
     * Returns the current HP as a fraction of MaxHP (0.0–1.0).
     * Used by VEnemyAIController for HealSelf threshold checks and
     * by VBossCharacter for phase transition checks.
     *
     * Returns 0.0 if MaxHP is 0 (degenerate data — InitializeFromData will
     * have logged an error in this case).
     */
    UFUNCTION(BlueprintPure, Category = "Enemy")
    float GetHPPercent() const;


    // ─────────────────────────────────────────────────────────────────────
    // HP BAR WIDGET (Phase 100)
    //
    // A UWidgetComponent (EWidgetSpace::Screen) is attached in the constructor.
    // Assign HPBarWidgetClass (TSubclassOf<UVEnemyHPBarWidget>) in the editor
    // on each enemy Blueprint. The component hosts WBP_EnemyHPBar and auto-
    // projects it above the sprite. Boss enemies should leave HPBarWidgetClass
    // null — their HP is shown on the screen-space VBossHPBarWidget instead.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Widget component that hosts WBP_EnemyHPBar in Screen space above the sprite.
     * Created in the constructor; visible once HPBarWidgetClass is assigned.
     * Width × Height = EnemyHPBarDrawWidth × EnemyHPBarDrawHeight (VGameConstants).
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI")
    TObjectPtr<UWidgetComponent> HPBarWidgetComponent;

    /**
     * Widget class to spawn inside HPBarWidgetComponent.
     * Assign WBP_EnemyHPBar (subclass of UVEnemyHPBarWidget) in the Details panel
     * of each enemy Blueprint. Leave null on boss enemies — VBossHPBarWidget handles those.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI")
    TSubclassOf<UVEnemyHPBarWidget> HPBarWidgetClass;

    /**
     * Cached reference to the UVEnemyHPBarWidget instance inside HPBarWidgetComponent.
     * Resolved in BeginPlay() after SetWidgetClass(). Null until then.
     * Never cache this externally — use RefreshHPBar() / Notify methods instead.
     */
    UPROPERTY(BlueprintReadOnly, Category = "UI")
    TObjectPtr<UVEnemyHPBarWidget> HPBarWidget;

    /**
     * Push the current HP to the HP bar widget.
     * Called by VBattleManager::NotifyActionResolved() after any damage or heal.
     * Reads BaseStats.CurrentHP and BaseStats.MaxHP directly — no parameters needed.
     * No-op if HPBarWidget is null (HPBarWidgetClass not assigned in editor).
     */
    UFUNCTION(BlueprintCallable, Category = "UI")
    void RefreshHPBar();

    /**
     * Notify the HP bar widget that one Null Shield layer was broken.
     * Called by VBattleManager::NotifyBreakCompleted() for non-boss enemies.
     * No-op if HPBarWidget is null.
     *
     * @param RemainingLayers  Shield layers still active (0 = all broken = stagger).
     */
    UFUNCTION(BlueprintCallable, Category = "UI")
    void NotifyHPBarShieldBroken(int32 RemainingLayers);

    /**
     * Notify the HP bar widget to show or clear the stagger flash overlay.
     * Called by VBattleManager::NotifyBreakCompleted() when all shields are gone (true)
     * and by the stagger-end path (false) when stagger window expires.
     * No-op if HPBarWidget is null.
     *
     * @param bIsStaggered  True while the stagger window is active.
     */
    UFUNCTION(BlueprintCallable, Category = "UI")
    void NotifyHPBarStaggered(bool bIsStaggered);

    /**
     * Returns current HP (BaseStats.CurrentHP).
     * Used by VBossHPBarWidget and VEnemyHPBarWidget for initial display.
     * Also accessible to VBattleManager without exposing BaseStats directly.
     */
    UFUNCTION(BlueprintPure, Category = "Enemy")
    float GetCurrentHP() const;

    /**
     * Returns max HP (BaseStats.MaxHP) after difficulty and chapter scaling.
     * Used alongside GetCurrentHP() to compute the normalized bar fill percent.
     */
    UFUNCTION(BlueprintPure, Category = "Enemy")
    float GetMaxHP() const;

    /**
     * Returns the current number of unbroken Null Shield layers (ShieldLayers.Num()).
     * Provides external read access to BreakSystem without exposing the component.
     * Returns 0 if BreakSystem is null or the enemy has no shields.
     */
    UFUNCTION(BlueprintPure, Category = "Enemy")
    int32 GetCurrentShieldLayerCount() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called at the end of InitializeFromData() after all stats and shields
     * have been applied. Implement in Blueprint to play an entrance animation,
     * spawn a summoning VFX, set up sprite visibility, etc.
     *
     * @param Data  The data asset that was just applied. Never null at this point.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
    void OnEnemyInitialized(UVEnemyData* Data);


    // ─────────────────────────────────────────────────────────────────────
    // INTENT TELEGRAPH (Phase 98)
    //
    // VEnemyAIController calls SetPendingIntent() immediately after SelectSkill()
    // resolves. VTurnOrderWidget reads GetPendingIntentType() each turn to show
    // the correct icon on this enemy's portrait in the queue.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Records the enemy's planned action for this turn as an intent icon.
     * Called by VEnemyAIController immediately after SelectSkill() returns.
     * Maps EVEnemySkillType + ElementType → EVActionIntentType.
     *
     * Null-safe: passing nullptr resets the intent to Unknown (no icon shown).
     *
     * @param SelectedSkill  The skill the decision tree chose for this turn.
     */
    void SetPendingIntent(UVEnemySkillData* SelectedSkill);

    /**
     * Returns the intent type set by the most recent SetPendingIntent() call.
     * VTurnOrderWidget calls this inside RefreshIntentIcons() to update portraits.
     * Starts as Unknown; persists between turns so the portrait shows the last
     * known action even while other combatants are taking their turns.
     */
    UFUNCTION(BlueprintPure, Category = "Enemy")
    EVActionIntentType GetPendingIntentType() const { return PendingIntentType; }

    /**
     * Direct-type overload for callers that have already mapped to EVActionIntentType
     * and don't have a UVEnemySkillData* (e.g. the legacy AI path in VEnemyAIController).
     *
     * Prefer SetPendingIntent(UVEnemySkillData*) for decision-tree callers so
     * the SkillType → IntentType mapping stays in one place.
     *
     * @param Intent  The intent type to display on the portrait icon.
     */
    void SetPendingIntentType(EVActionIntentType Intent) { PendingIntentType = Intent; }


private:

    /**
     * The action type this enemy telegraphed for its current (or most recent) turn.
     * Set by SetPendingIntent(); read by VTurnOrderWidget::RefreshIntentIcons().
     * Default Unknown = no icon displayed.
     */
    UPROPERTY()
    EVActionIntentType PendingIntentType = EVActionIntentType::Unknown;


    // ─────────────────────────────────────────────────────────────────────
    // BESTIARY INTEGRATION (Phase 22)
    //
    // Called internally after initialization and on death to keep the
    // bestiary manager in sync. Not callable from Blueprint — the bestiary
    // manager is the single point of contact for unlock and defeat tracking.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Notifies VBestiaryManager that an enemy of this type was encountered.
     * Called from BeginPlay() after InitializeFromData() succeeds.
     * The manager handles de-duplication — only fires the unlock event once
     * per EnemyID per playthrough, even though this is called every spawn.
     *
     * Safe to call if VBestiaryManager is not present (logs a Verbose note).
     */
    void NotifyBestiaryEncountered();

    /**
     * Notifies VBestiaryManager that an enemy of this type was defeated.
     * Called from Die() before Super::Die().
     * Increments the defeat count for this EnemyID in the manager.
     *
     * Safe to call if VBestiaryManager is not present (logs a Verbose note).
     */
    void NotifyBestiaryDefeated();
};
