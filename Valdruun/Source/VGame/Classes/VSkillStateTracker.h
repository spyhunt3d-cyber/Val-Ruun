#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VTypes.h"
#include "VSkillNode.h"
#include "VSkillStateTracker.generated.h"

// Forward declarations — full headers in the .cpp.
class AVBaseCharacter;
class UVCombatComponent;

/**
 * Why a skill is unavailable this turn.
 * VSkillSlotWidget reads GetUnavailableReason() to show the correct greyed-out
 * tooltip so the player always understands why a skill is locked.
 *
 * Phase 35.
 */
UENUM(BlueprintType)
enum class EVSkillUnavailableReason : uint8
{
    /** Skill is available — no reason needed. */
    Available           UMETA(DisplayName = "Available"),

    /** The node has not been unlocked with SP yet. */
    NotUnlocked         UMETA(DisplayName = "Not Unlocked"),

    /** The skill is a passive — it cannot be manually activated. */
    IsPassive           UMETA(DisplayName = "Passive Skill"),

    /** Skill is on cooldown — CurrentCooldown turns remain. */
    OnCooldown          UMETA(DisplayName = "On Cooldown"),

    /** Not enough MP to pay the cost (or no MP left for a Forbidden Technique). */
    InsufficientMP      UMETA(DisplayName = "Insufficient MP"),

    /** Character's level is below the skill's effective minimum level. */
    LevelRequirementNotMet UMETA(DisplayName = "Level Too Low"),

    /** The required action slot (Primary or Quick) has already been used this turn. */
    ActionSlotUsed      UMETA(DisplayName = "Action Slot Used"),

    /**
     * Forbidden Technique already used this battle.
     * The Forbidden Technique is a once-per-battle move — the MP drain is permanent
     * until restored at a rest point. It cannot be used again mid-battle.
     */
    ForbiddenAlreadyUsed UMETA(DisplayName = "Forbidden Technique Already Used This Battle")
};


/**
 * Per-skill runtime state tracked by UVSkillStateTracker.
 * One entry per skill node registered for the current battle.
 *
 * This is NOT the DataAsset — that is the raw definition.
 * This struct is the LIVE state for one character's one skill right now.
 */
USTRUCT(BlueprintType)
struct FVSkillTrackerEntry
{
    GENERATED_BODY()

    /**
     * The skill definition DataAsset.
     * Read-only reference — never modify the DataAsset at runtime.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill State")
    TObjectPtr<UVSkillNode> NodeData = nullptr;

    /**
     * True if the character has spent SP to unlock this node in their skill tree.
     * Unlocked = can be used in combat (subject to other conditions).
     * Locked = visible in the menu but cannot be selected.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill State")
    bool bUnlocked = false;

    /**
     * True if this skill can currently be selected and used this turn.
     * Refreshed by RefreshAvailability() at the start of every turn.
     *
     * False when any of these are true:
     *   • Not unlocked
     *   • Is a passive (ActionSlotType == Passive)
     *   • On cooldown (CurrentCooldown > 0)
     *   • Insufficient MP (or Forbidden already used)
     *   • Level requirement not met
     *   • Required action slot already spent
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill State")
    bool bAvailableThisTurn = false;

    /**
     * Turns remaining before this skill can be used again.
     * 0 = ready. Decremented by TickCooldowns() at the start of each turn.
     * Set to NodeData->CooldownTurns when the skill is used.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill State")
    int32 CurrentCooldown = 0;

    /**
     * Cached reason why the skill is unavailable.
     * EVSkillUnavailableReason::Available when bAvailableThisTurn = true.
     * Updated every time RefreshAvailability() runs.
     * VSkillSlotWidget reads this for the hover tooltip.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill State")
    EVSkillUnavailableReason UnavailableReason = EVSkillUnavailableReason::NotUnlocked;
};


/**
 * UVSkillStateTracker
 *
 * An ActorComponent attached to every AVBaseCharacter that participates in combat.
 * It is the single source of truth for WHICH SKILLS ARE AVAILABLE THIS TURN.
 *
 * WHY A COMPONENT?
 * ─────────────────
 * Each character in the party has independent skill cooldowns and Forbidden Technique
 * state. Putting this per-character on the actor (not in a subsystem) is the right
 * call — no character-keying needed, and state is automatically destroyed when the
 * actor is despawned.
 *
 * FLOW IN COMBAT
 * ───────────────
 * 1. Battle manager calls InitializeForBattle() before the first turn, passing:
 *      - All class skill nodes (from UVSkillTree::GetAllNodes())
 *      - The set of unlocked NodeIDs (from UVSkillTree::GetUnlockedNodeIDs())
 *      - All weapon skill nodes (from UVWeaponSkillTree::GetAllNodes())
 *      - Weapon unlocked NodeIDs
 *      - Character's current level
 *
 * 2. At the start of each character's turn:
 *      - TickCooldowns() decrements all non-zero cooldown counters
 *      - RefreshAvailability() updates bAvailableThisTurn on every entry
 *
 * 3. VInCombatSkillMenuWidget calls GetAvailableSkills() to populate the menu.
 *    VSkillSlotWidget calls IsSkillAvailable() and GetUnavailableReason() per slot.
 *
 * 4. After a skill is executed: NotifySkillUsed(NodeID) starts the cooldown,
 *    drains MP if needed, and sets bForbiddenTechniqueUsedThisBattle if applicable.
 *
 * 5. ResetForNewBattle() is called when combat ends (or at battle start) to
 *    wipe cooldowns and the Forbidden Technique flag.
 *
 * GDD reference:   § 5.3 — Skill Points / Combat skills
 * Phase 35
 */
UCLASS(ClassGroup = "Combat", meta = (BlueprintSpawnableComponent))
class VALDRUUN_API UVSkillStateTracker : public UActorComponent
{
    GENERATED_BODY()

public:

    UVSkillStateTracker();

protected:

    /**
     * Caches the owning AVBaseCharacter pointer for stat and MP queries.
     * Logs an error if the owner is not a VBaseCharacter.
     */
    virtual void BeginPlay() override;

public:

    // ─────────────────────────────────────────────────────────────────────
    // BATTLE SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Initialize the tracker for a new battle.
     * Call this ONCE before the character's first turn in a combat encounter.
     *
     * Replaces any previous battle's state entirely. It is safe to call on a
     * fresh tracker (no previous data) or a tracker that already has data from
     * the last fight — it always starts clean.
     *
     * @param ClassNodes       All class skill nodes (locked and unlocked).
     *                         Source: UVSkillTree::GetAllNodes()
     * @param UnlockedClassIDs NodeIDs the character has already unlocked.
     *                         Source: UVSkillTree::GetUnlockedNodeIDs()
     * @param WeaponNodes      All weapon skill nodes (locked and unlocked).
     *                         Source: UVWeaponSkillTree::GetAllNodes()
     * @param UnlockedWeaponIDs NodeIDs unlocked in the weapon tree.
     *                         Source: UVWeaponSkillTree::GetUnlockedNodeIDs()
     * @param CharacterLevel   The character's current level (for level gate checks).
     */
    UFUNCTION(BlueprintCallable, Category = "Skill State")
    void InitializeForBattle(
        const TArray<UVSkillNode*>& ClassNodes,
        const TArray<FName>& UnlockedClassIDs,
        const TArray<UVSkillNode*>& WeaponNodes,
        const TArray<FName>& UnlockedWeaponIDs,
        int32 CharacterLevel);

    /**
     * Clear all cooldowns, reset ForbiddenTechniqueUsedThisBattle, and empty
     * the tracked skill entries. Call at the end of combat (or at combat start
     * before InitializeForBattle) to guarantee a clean slate.
     *
     * VGameFlowManager should call this on all characters when transitioning
     * out of Combat flow state.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill State")
    void ResetForNewBattle();


    // ─────────────────────────────────────────────────────────────────────
    // PER-TURN UPDATES
    // Call both at the start of each character's turn, in this order:
    //   1. TickCooldowns() — decrements counters
    //   2. RefreshAvailability() — evaluates current availability
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Decrement CurrentCooldown on every tracked skill that is on cooldown.
     * Skills that reach 0 become eligible again in the next RefreshAvailability call.
     *
     * Call this at the START of the character's turn, before RefreshAvailability().
     * Calling it in the wrong order (after RefreshAvailability) means the cooldown
     * will appear as expired one turn late.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill State")
    void TickCooldowns();

    /**
     * Evaluate every tracked skill and update bAvailableThisTurn and UnavailableReason.
     *
     * A skill is available this turn when ALL of these are true:
     *   1. bUnlocked == true
     *   2. ActionSlotType != Passive
     *   3. CurrentCooldown == 0
     *   4. Character has enough MP (or, for Forbidden: MP > 0 AND not used this battle)
     *   5. Character's level >= GetEffectiveMinLevel()
     *   6. The required action slot (Primary or Quick) is still available
     *      (read from the owning character's VCombatComponent)
     *
     * Call this AFTER TickCooldowns() at the start of each turn.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill State")
    void RefreshAvailability();


    // ─────────────────────────────────────────────────────────────────────
    // SKILL USE NOTIFICATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Notify the tracker that a skill was just used this turn.
     *
     * This function:
     *   - Sets CurrentCooldown on the skill to NodeData->CooldownTurns
     *   - For Forbidden Techniques: sets bForbiddenTechniqueUsedThisBattle = true
     *     (the MP drain itself is handled by AVBaseCharacter::UseMP — NOT here)
     *   - Calls RefreshAvailability() immediately so the slot goes grey in the UI
     *
     * Do NOT call this if the skill failed (e.g. not enough MP). Only call after
     * the skill has successfully resolved.
     *
     * @param NodeID  The NodeID of the skill that was just used.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill State")
    void NotifySkillUsed(FName NodeID);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns all tracked skills where bAvailableThisTurn == true.
     * VInCombatSkillMenuWidget passes this result to OpenSkillMenu() so
     * the player only sees currently usable skills.
     *
     * @return  Array of UVSkillNode pointers for available skills.
     *          Ordered: class skills first, then weapon skills, in registration order.
     */
    UFUNCTION(BlueprintPure, Category = "Skill State")
    TArray<UVSkillNode*> GetAvailableSkills() const;

    /**
     * Returns ALL tracked skills (unlocked or not) for displaying the full
     * skill set in VSkillSlotWidget so the player can see locked/greyed-out entries.
     *
     * Passives are included in this list (they appear greyed with "Passive Skill" reason).
     *
     * @return  Full array of FVSkillTrackerEntry for every tracked skill.
     */
    UFUNCTION(BlueprintPure, Category = "Skill State")
    TArray<FVSkillTrackerEntry> GetAllTrackedSkills() const;

    /**
     * Returns the FVSkillTrackerEntry for a specific NodeID.
     * bValid in the return value is false if the NodeID is not tracked.
     *
     * Use this when you have a specific node ID (e.g. from a slot widget click)
     * and need the full state for it.
     *
     * @param NodeID  The NodeID to look up.
     * @param bFound  Set to true if the entry exists, false if not tracked.
     * @return        The FVSkillTrackerEntry. Check bFound before reading it.
     */
    UFUNCTION(BlueprintPure, Category = "Skill State")
    FVSkillTrackerEntry GetSkillEntry(FName NodeID, bool& bFound) const;

    /**
     * Quick check: is this specific skill available right now?
     * Equivalent to GetSkillEntry(NodeID).bAvailableThisTurn but faster
     * when you only need the bool.
     *
     * Returns false for untracked NodeIDs (no entry found).
     *
     * @param NodeID  The NodeID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Skill State")
    bool IsSkillAvailable(FName NodeID) const;

    /**
     * Returns the reason a skill is unavailable this turn.
     * Returns EVSkillUnavailableReason::Available if the skill is usable.
     * Returns EVSkillUnavailableReason::NotUnlocked for untracked NodeIDs.
     *
     * VSkillSlotWidget passes this string to the greyed-out hover tooltip.
     *
     * @param NodeID  The NodeID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Skill State")
    EVSkillUnavailableReason GetUnavailableReason(FName NodeID) const;

    /**
     * Returns the current cooldown remaining on a specific skill (0 = ready).
     * VSkillSlotWidget reads this to show the cooldown overlay number.
     *
     * Returns 0 for untracked NodeIDs.
     *
     * @param NodeID  The NodeID to check.
     */
    UFUNCTION(BlueprintPure, Category = "Skill State")
    int32 GetSkillCooldown(FName NodeID) const;

    /**
     * True if the Forbidden Technique has already been used this battle.
     * VSkillSlotWidget reads this to show a "Spent" indicator on the Forbidden slot.
     *
     * Once the character's MP is restored (inn rest, Spiritcaller restore skill),
     * this flag is NOT automatically cleared — the once-per-battle restriction
     * is absolute. Only ResetForNewBattle() clears it.
     */
    UFUNCTION(BlueprintPure, Category = "Skill State")
    bool IsForbiddenTechniqueUsedThisBattle() const;

    /**
     * Returns the character level that was passed to InitializeForBattle().
     * VSkillSlotWidget can read this to display "Requires Lv16" messages.
     */
    UFUNCTION(BlueprintPure, Category = "Skill State")
    int32 GetTrackedCharacterLevel() const;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All skills tracked for the current battle.
     * Keyed by NodeID (FName) for O(1) lookup in IsSkillAvailable() and
     * GetUnavailableReason().
     *
     * Cleared and rebuilt by InitializeForBattle(). Empty between battles.
     */
    UPROPERTY()
    TMap<FName, FVSkillTrackerEntry> TrackedSkills;

    /**
     * True once the Forbidden Technique has been used in this battle.
     * Blocks re-use regardless of current MP. Reset by ResetForNewBattle().
     */
    bool bForbiddenTechniqueUsedThisBattle = false;

    /**
     * The character level at the time of InitializeForBattle().
     * Held here so RefreshAvailability() can re-check level gates each turn
     * without fetching the actor again on every query.
     */
    int32 CachedCharacterLevel = 1;

    /**
     * Cached weak pointer to the owning AVBaseCharacter.
     * Set in BeginPlay(). Used to read CurrentMP in RefreshAvailability().
     * Never dereference without checking IsValid().
     */
    UPROPERTY()
    TWeakObjectPtr<AVBaseCharacter> OwnerCharacter;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build a FVSkillTrackerEntry for one skill node and add it to TrackedSkills.
     * Called by InitializeForBattle() for every class and weapon node.
     *
     * @param Node        The skill node DataAsset. Must not be null.
     * @param bIsUnlocked True if the character has unlocked this node with SP.
     */
    void RegisterNode(UVSkillNode* Node, bool bIsUnlocked);

    /**
     * Evaluate whether one skill entry should be available this turn.
     * Updates Entry.bAvailableThisTurn and Entry.UnavailableReason in place.
     *
     * Called for every entry in TrackedSkills by RefreshAvailability().
     *
     * @param Entry         The entry to evaluate, modified in place.
     * @param CurrentMP     The owning character's current MP (pre-fetched for perf).
     * @param CombatComp    The owning character's VCombatComponent (may be null).
     */
    void EvaluateEntry(FVSkillTrackerEntry& Entry,
                       float CurrentMP,
                       UVCombatComponent* CombatComp) const;
};
