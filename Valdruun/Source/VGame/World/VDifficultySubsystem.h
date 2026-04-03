#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
#include "VDifficultySubsystem.generated.h"

// Broadcast when the player changes difficulty (e.g., at an inn).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDifficultyChanged, EVDifficulty, NewDifficulty);

/**
 * UVDifficultySubsystem
 *
 * A UGameInstanceSubsystem that lives for the entire game session and provides
 * all difficulty multipliers to every other system in Valdruun.
 *
 * WHY A SUBSYSTEM?
 * ─────────────────
 * Difficulty can change at runtime (any inn, any time — GDD § 4.1).
 * Every scaling system MUST query this at the moment it needs the value —
 * never store or cache the result at spawn time.
 *
 * HOW TO ACCESS
 * ──────────────
 * From any UObject with a valid World:
 *   UVDifficultySubsystem* DiffSys =
 *       GetGameInstance()->GetSubsystem<UVDifficultySubsystem>();
 *
 * HOW DIFFICULTY AFFECTS GAMEPLAY (GDD § 4.1)
 * ─────────────────────────────────────────────
 * Woven Path (Easy):  Enemy HP ×0.70 | Enemy ATK ×0.60 | Party HP ×1.30
 *                     Burst fill ×1.40 | −1 Null Shield | Nullrift ×0.50
 * The Unveiled (Normal): All multipliers at 1.0 (baseline)
 * The Nullborn (Hard):   Enemy HP ×1.40 | Enemy ATK ×1.50 | Party HP ×0.80
 *                        Burst fill ×0.75 | +1 Null Shield | Nullrift ×1.40
 *
 * CHAPTER SCALING
 * ────────────────
 * Enemy HP and ATK also scale with the current story chapter (1–10).
 * GetChapterScalingMultiplier() returns the multiplier for the given chapter.
 * This stacks on top of difficulty multipliers.
 *
 * GDD reference:       § 4.1 — Difficulty Settings
 * ARCHITECTURE.md ref: § 9 — VDifficultySubsystem
 */
UCLASS()
class VALDRUUN_API UVDifficultySubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem lifecycle
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called when the subsystem is first created (game startup or after loading).
     * Sets the starting difficulty to Normal (The Unveiled).
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;


    // ─────────────────────────────────────────────────────────────────────
    // DIFFICULTY — GET / SET
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the current active difficulty level.
     * Call this rather than caching the value — difficulty can change at runtime.
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    EVDifficulty GetCurrentDifficulty() const;

    /**
     * Change the active difficulty. Can be called from the inn rest menu at
     * any time without penalty (GDD § 4.1).
     * Broadcasts OnDifficultyChanged so all listening systems can react.
     *
     * @param NewDifficulty  The difficulty to switch to.
     */
    UFUNCTION(BlueprintCallable, Category = "Difficulty")
    void SetDifficulty(EVDifficulty NewDifficulty);

    /**
     * Delegate broadcast whenever SetDifficulty() is called successfully.
     * VBreakSystem, VBurstSystem, and spawn systems listen to this.
     */
    UPROPERTY(BlueprintAssignable, Category = "Difficulty")
    FOnDifficultyChanged OnDifficultyChanged;


    // ─────────────────────────────────────────────────────────────────────
    // DIFFICULTY MULTIPLIERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the multiplier applied to enemy MaxHP.
     * Easy: 0.70 | Normal: 1.00 | Hard: 1.40
     * Apply this when an enemy is spawned or its HP is initialized.
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    float GetEnemyHPMultiplier() const;

    /**
     * Returns the multiplier applied to enemy ATK stat.
     * Easy: 0.60 | Normal: 1.00 | Hard: 1.50
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    float GetEnemyATKMultiplier() const;

    /**
     * Returns the multiplier applied to party member MaxHP.
     * Easy: 1.30 | Normal: 1.00 | Hard: 0.80
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    float GetPartyHPMultiplier() const;

    /**
     * Returns the multiplier applied to all Burst Bar fill events.
     * Easy: 1.40 (fills faster) | Normal: 1.00 | Hard: 0.75 (fills slower)
     * VBurstSystem multiplies every AddBurstCharge() call by this value.
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    float GetBurstBarFillMultiplier() const;

    /**
     * Returns the modifier added to the number of Null Shield layers on spawn.
     * Easy: -1 (one fewer layer) | Normal: 0 | Hard: +1 (one extra layer)
     * Clamped to a minimum of 1 layer by VBreakSystem.
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    int32 GetNullShieldModifier() const;

    /**
     * Returns the multiplier applied to Nullrift stack accumulation rate.
     * Easy: 0.50 | Normal: 1.00 | Hard: 1.40
     * VLeyLineSubsystem multiplies zone Nullrift growth by this value.
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    float GetNullriftAccumulationMultiplier() const;

    /**
     * Returns the seconds added to the Burst Phase window on Hard difficulty.
     * Easy/Normal: 0.0 | Hard: -1.0 (window is one second shorter)
     * Added to the base duration in VBurstSystem::GetBurstPhaseDuration().
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    float GetBurstPhaseDurationModifier() const;

    /**
     * Returns the HP/MP restore percentage when camping (no inn) on the
     * current difficulty. Easy/Normal: 0.60 | Hard: 0.40
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    float GetCampRestorePercent() const;


    // ─────────────────────────────────────────────────────────────────────
    // CHAPTER SCALING
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns the stat scaling multiplier for enemies in the given chapter.
     * Chapter 1 = 1.00 (baseline), Chapter 10 = 2.60 (endgame).
     * Stacks multiplicatively on top of difficulty multipliers.
     *
     * Call this alongside GetEnemyHPMultiplier() and GetEnemyATKMultiplier()
     * when initializing an enemy:
     *   float FinalHP = BaseHP * GetEnemyHPMultiplier() * GetChapterScalingMultiplier(Chapter);
     *
     * @param Chapter  Story chapter number (1–10). Clamped to valid range.
     * @return         The scaling multiplier for that chapter.
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    float GetChapterScalingMultiplier(int32 Chapter) const;

    /**
     * Notify the subsystem of the current story chapter.
     * Called by VQuestManager when a chapter transition occurs.
     * Stores this so callers can use GetCurrentChapter() as a convenience.
     *
     * @param NewChapter  The chapter number just started (1–10).
     */
    UFUNCTION(BlueprintCallable, Category = "Difficulty")
    void SetCurrentChapter(int32 NewChapter);

    /**
     * Returns the current story chapter number. Defaults to 1 at game start.
     */
    UFUNCTION(BlueprintPure, Category = "Difficulty")
    int32 GetCurrentChapter() const;


private:

    /**
     * The currently active difficulty.
     * Always start on Normal (The Unveiled) as the game's default.
     * Changed via SetDifficulty() only.
     */
    UPROPERTY()
    EVDifficulty CurrentDifficulty = EVDifficulty::Unveiled;

    /**
     * Current story chapter (1–10).
     * Used by GetChapterScalingMultiplier() convenience getter.
     */
    UPROPERTY()
    int32 CurrentChapter = 1;
};
