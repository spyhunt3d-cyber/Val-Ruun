#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "Characters/VBaseCharacter.h"
#include "VDownedStateSystem.generated.h"

// ─── Delegate Declarations ────────────────────────────────────────────────────

/** Fires when a companion's downed state changes (downed, revived, or died). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnCompanionDownedStateChanged, AVBaseCharacter*, Character);

// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVDownedEntry
 *
 * Tracks a single companion's downed state within one combat encounter.
 * Created when a companion's HP reaches zero. While downed, the companion
 * is still in the turn queue but cannot act — they are revivable by the
 * protagonist's Revive action or via ReviveDust items.
 */
USTRUCT(BlueprintType)
struct FVDownedEntry
{
    GENERATED_BODY()

    /** The downed companion. Weak pointer — won't prevent GC. */
    UPROPERTY(BlueprintReadOnly, Category = "Downed")
    TWeakObjectPtr<AVBaseCharacter> Character;

    /** Turn number when the character went down. Used to enforce the downed timer. */
    UPROPERTY(BlueprintReadOnly, Category = "Downed")
    int32 TurnDownedAt = 0;

    /** How many turns the character has been in the downed state this combat. */
    UPROPERTY(BlueprintReadOnly, Category = "Downed")
    int32 TurnsSpentDowned = 0;

    /** Whether a revive action is already in progress targeting this character. */
    UPROPERTY(BlueprintReadOnly, Category = "Downed")
    bool bReviveInProgress = false;

    FVDownedEntry() {}
    explicit FVDownedEntry(AVBaseCharacter* InCharacter, int32 InTurn)
        : TurnDownedAt(InTurn), TurnsSpentDowned(0), bReviveInProgress(false)
    {
        // Assign separately — TWeakObjectPtr doesn't support initialiser list in all contexts.
        Character = InCharacter;
    }
};


/**
 * UVDownedStateSystem
 *
 * Manages the downed (KO'd but revivable) state for party members in combat.
 * A companion who reaches 0 HP enters the Downed state rather than dying
 * immediately. The protagonist or another companion can revive them using
 * a Revive action or ReviveDust item. If the downed window expires (3 turns
 * by default), the character transitions to permanently Dead.
 *
 * Pattern: UObject owned by the Blueprint battle manager. Create once per
 * encounter with NewObject<UVDownedStateSystem>(BattleManager), call
 * InitializeCombatants() at combat start, Shutdown() at combat end.
 *
 * Note: Only companions can be downed. The protagonist reaching 0 HP
 * triggers a party wipe / game over — not the downed state.
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVDownedStateSystem : public UObject
{
    GENERATED_BODY()

public:

    // ─── Lifecycle ────────────────────────────────────────────────────────────

    /**
     * Call at the start of each combat encounter.
     * Caches all party members and resets internal state.
     *
     * @param PartyMembers  All active party members (protagonist + companions).
     * @param WorldContext  Any UObject with a valid World (used for log access).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Downed")
    void InitializeCombatants(const TArray<AVBaseCharacter*>& PartyMembers,
                              UObject* WorldContext);

    /**
     * Call at the end of combat. Clears all downed entries and cached pointers.
     * Must be called even if combat ends via flee, game over, or zone transition.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Downed")
    void Shutdown();

    // ─── Downed State Management ──────────────────────────────────────────────

    /**
     * Called by the battle manager when a companion's HP reaches 0.
     * Transitions the character to Downed and fires OnCompanionDowned.
     * Returns false if the character is the protagonist (cannot be downed).
     *
     * @param Character     The companion who reached 0 HP.
     * @param CurrentTurn   The current turn number in the encounter.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Downed")
    bool NotifyCharacterKnockedOut(AVBaseCharacter* Character, int32 CurrentTurn);

    /**
     * Attempts to revive a downed companion.
     * Restores HP based on who is doing the reviving:
     *   - Protagonist reviver: DownedReviveHPPercent (20% MaxHP)
     *   - Companion reviver: DownedCompanionReviveHP (25% MaxHP)
     * Returns false if the target is not currently downed or revive is invalid.
     *
     * @param Downed    The companion to revive.
     * @param Reviver   The character performing the revive action.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Downed")
    bool AttemptRevive(AVBaseCharacter* Downed, AVBaseCharacter* Reviver);

    /**
     * Called at the start of each new turn to advance downed timers.
     * Characters downed for MaxDownedTurns or more transition to Dead.
     *
     * @param CurrentTurn    The turn number that just started.
     * @param MaxDownedTurns How many turns a character can be downed. Default 3.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Downed")
    void TickDownedTimers(int32 CurrentTurn, int32 InMaxDownedTurns = 3);

    // ─── Queries ──────────────────────────────────────────────────────────────

    /** Returns true if this character is currently in the Downed state. */
    UFUNCTION(BlueprintPure, Category = "Combat|Downed")
    bool IsCharacterDowned(AVBaseCharacter* Character) const;

    /** Returns true if at least one party member is currently downed. */
    UFUNCTION(BlueprintPure, Category = "Combat|Downed")
    bool AnyPartyMemberDowned() const;

    /** Returns all characters currently in the Downed state. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Downed")
    TArray<AVBaseCharacter*> GetDownedCharacters() const;

    /**
     * Returns how many turns remain before a downed character transitions to Dead.
     * Returns -1 if the character is not currently downed.
     */
    UFUNCTION(BlueprintPure, Category = "Combat|Downed")
    int32 GetDownedTurnsRemaining(AVBaseCharacter* Character, int32 InMaxDownedTurns = 3) const;

    /** Returns the current combat state (Active / Downed / Revived / Dead) for a character. */
    UFUNCTION(BlueprintPure, Category = "Combat|Downed")
    EVCharacterCombatState GetCombatState(AVBaseCharacter* Character) const;

    // ─── Delegates ────────────────────────────────────────────────────────────

    /**
     * Fires when a companion enters the Downed state.
     * Blueprint: play KO animation, update party portraits, show revive prompt.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Downed")
    FVOnCompanionDownedStateChanged OnCompanionDowned;

    /**
     * Fires when a downed companion is successfully revived.
     * Blueprint: play revival animation, restore portrait to normal.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Downed")
    FVOnCompanionDownedStateChanged OnCompanionRevived;

    /**
     * Fires when a downed companion's timer expires and they die permanently.
     * Blueprint: play death VFX, remove from turn queue display.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Downed")
    FVOnCompanionDownedStateChanged OnCompanionDied;

private:

    /** All active downed entries this encounter. */
    TArray<FVDownedEntry> DownedEntries;

    /** Combat states for every party member tracked this encounter. */
    TMap<TWeakObjectPtr<AVBaseCharacter>, EVCharacterCombatState> CombatStates;

    /** World context for subsystem lookups (VCombatTextLog, etc.). */
    TWeakObjectPtr<UObject> CachedWorldContext;

    /**
     * Tracks whether the one-per-battle Easy auto-revive has been consumed.
     * GDD: "The Woven Path (Easy): 1× auto-revive per battle".
     * Reset to false by InitializeCombatants() at the start of each encounter.
     */
    bool bEasyAutoReviveUsed = false;

    /** Finds the mutable downed entry for a character, or nullptr. */
    FVDownedEntry* FindDownedEntry(AVBaseCharacter* Character);

    /** Const version of FindDownedEntry. */
    const FVDownedEntry* FindDownedEntryConst(AVBaseCharacter* Character) const;

    /**
     * Applies revive HP to a downed character.
     * Amount scales on whether the reviver is the protagonist or a companion.
     */
    void ApplyReviveHP(AVBaseCharacter* Downed, AVBaseCharacter* Reviver);

    /** Moves a downed character to the permanent Dead state and broadcasts OnCompanionDied. */
    void KillDownedCharacter(AVBaseCharacter* Character);
};
