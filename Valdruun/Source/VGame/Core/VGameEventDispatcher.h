#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"
// EVNullriftStage and EVAnchorState are used in handler signatures — must include their headers.
// All other subsystem classes are only used in the .cpp via method calls (forward-declare here).
#include "World/VLeyLineSubsystem.h"    // EVNullriftStage enum
#include "World/VNullAnchorData.h"      // EVAnchorState enum
#include "Companions/VCompanionData.h"  // EVApprovalTier enum
#include "Companions/VBanterManager.h"  // FVBanterLine struct (reused for reactions and observations)
#include "VGameEventDispatcher.generated.h"

// Forward declarations for subsystems only touched in the .cpp.
class UVCurrencyManager;
class UVQuestManager;
class UVCompanionManager;
class UVApprovalSystem;
class UVNullAnchorManager;
class UVZoneManager;
class UVZoneData;
class UVSevenfoldTracker;


// =============================================================================
// DELEGATE DECLARATIONS
//
// These 20 delegates are the unified event hub for Blueprint.
// All major gameplay events broadcast through here so Blueprint only needs
// one binding target rather than knowing each individual subsystem.
//
// Naming convention: FVOn + EventName  (all Valdruun multicast delegates use FV prefix)
// =============================================================================

// ─── Group 1: Combat ─────────────────────────────────────────────────────────

/** Fires when a new battle begins (before the first turn). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnCombatStarted, FName, FirstEnemyName, bool, bIsBossEncounter);

/** Fires when a battle ends — either by party victory, retreat, or game over. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnCombatEnded, bool, bVictory, int32, GoldEarned, int32, XPEarned);

/** Fires at the start of any character's turn (player or enemy). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnTurnBegan, FName, CharacterName, bool, bIsPlayerControlled);

/** Fires when a party member's Burst Bar hits 100 and the Burst Phase window opens. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnBurstPhaseStarted, FName, CharacterName);

/** Fires when the Burst Phase window closes (timer expired or all actions used). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnBurstPhaseEnded, FName, CharacterName);

/** Fires when any combatant is reduced to 0 HP. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnCharacterDied, FName, CharacterName, bool, bIsPartyMember);

// ─── Group 2: Progression ────────────────────────────────────────────────────

/** Fires when any party member gains a level. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnLevelUp, FName, CharacterName, int32, NewLevel);

/** Fires when any party member permanently unlocks a skill node. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnSkillUnlocked, FName, CharacterName, FName, NodeID);

/** Fires when a quest transitions to the Completed state. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnQuestCompleted, FName, QuestID);

/** Fires when a companion is successfully recruited to the roster. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnCompanionRecruited, FName, CompanionID);

/** Fires when a companion's approval tier changes (not every raw value change). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnApprovalChanged, FName, CompanionID, EVApprovalTier, OldTier, EVApprovalTier, NewTier);

// ─── Group 3: World ───────────────────────────────────────────────────────────

/** Fires after VZoneManager completes a zone transition. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnZoneTransitioned, FName, NewZoneID, FName, PreviousZoneID);

/** Fires when VChapterStateMachine advances and the announcement card begins. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnChapterAnnounced, int32, ChapterIndex);

/** Fires when a Null Anchor is fully destroyed (EVAnchorState::Destroyed). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnAnchorDestroyed, FName, AnchorID);

/** Fires when the Nullrift corruption level changes in any zone. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnNullriftLevelChanged, FName, ZoneID, float, NewLevel);

// ─── Group 4: Economy ────────────────────────────────────────────────────────

/** Fires on every gold gain or spend. Delta is positive for gains, negative for spends. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnGoldChanged, int32, NewTotal, int32, Delta);

/** Fires on every Unveiled Marks gain or spend. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnUnveiledMarksChanged, int32, NewTotal, int32, Delta);

/** Fires when any item is picked up from the world or granted via quest/reward. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVOnItemPickedUp, FName, ItemID, int32, Quantity);

// ─── Group 5: Miscellaneous ───────────────────────────────────────────────────

/** Fires when the protagonist's shadow fully resolves into their chosen appearance. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnShadowResolved, FName, ChosenCharacterName);

/** Fires when a Sevenfold Motif note triggers in any scene context. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnSevenfoldNoteTriggered, int32, NoteIndex);

/** Fires at the start of each new in-game day (VTimeSubsystem day counter increments). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnDayChanged, int32, NewDayNumber);

// ─── Group 6: Companion Relationships & Reactions (Phase 78) ──────────────────

/**
 * Fires when a companion pair's relationship tier changes (e.g. Distant -> Cordial).
 * SubjectCompanionID's relationship toward ObjectCompanionID crossed a tier threshold.
 * Blueprint binds to this to show a relationship milestone notification.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FVOnRelationshipTierChanged, FName, SubjectCompanionID, FName, ObjectCompanionID, EVRelationshipTier, NewTier);

/**
 * Fires when a party reaction line is ready to display.
 * Broadcast as FVBanterLine so the same VBanterWidget pipeline renders it.
 * VPartyReactionSystem calls BroadcastPartyReactionFired() after eligibility checks.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnPartyReactionFired, FVBanterLine, ReactionLine);

/**
 * Fires when a companion world-observation line is ready to display.
 * Broadcast as FVBanterLine so the same VBanterWidget pipeline renders it.
 * VCompanionObservationSystem calls BroadcastObservationFired() after eligibility checks.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnObservationFired, FVBanterLine, ObservationLine);


/**
 * UVGameEventDispatcher
 *
 * Central event hub for Blueprint bindings.
 *
 * WHAT IT DOES
 * ─────────────
 * This subsystem acts as a single broadcast target for all major gameplay events.
 * Without this, Blueprint actors would need to find and bind to each individual
 * C++ subsystem (VCurrencyManager, VQuestManager, VApprovalSystem, etc.) separately.
 * With this dispatcher, they bind to one place.
 *
 * HOW IT WORKS
 * ─────────────
 * 1. Re-broadcasting: In Initialize(), the dispatcher binds to existing subsystem
 *    delegates (e.g. VCurrencyManager::OnGoldChanged) and re-fires its own delegates.
 *    This keeps Blueprint decoupled from subsystem internals.
 *
 * 2. Direct triggers: VBlueprintEventLibrary's static functions call BroadcastXxx()
 *    methods on this dispatcher for events that don't have their own subsystem delegates
 *    (e.g. combat started, character died, chapter announced).
 *
 * 3. Traversal state: The dispatcher holds bIsTraversing and bIsUnderwater since no
 *    other subsystem owns overworld traversal state. These are transient — not saved.
 *    VBlueprintQueryLibrary reads them for IsTraversing() / IsUnderwater() queries.
 *
 * HOW TO USE IN BLUEPRINT
 * ────────────────────────
 * In any Blueprint actor or widget:
 *   GetGameInstance → GetSubsystem(VGameEventDispatcher) → bind to any delegate above.
 *
 * GDD reference: Phase 59 — Blueprint Event Hook Library
 */
UCLASS()
class VGAME_API UVGameEventDispatcher : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─── Subsystem lifecycle ─────────────────────────────────────────────────

    /**
     * Binds to all relevant subsystem delegates so re-broadcast begins immediately.
     * Called automatically by the GameInstance after all subsystems initialize.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Removes all delegate bindings before the game instance shuts down.
     * Prevents dangling delegate handles if subsystems outlive the dispatcher.
     */
    virtual void Deinitialize() override;


    // ─── Public Delegates ────────────────────────────────────────────────────
    // Blueprint binds to these. C++ can also bind with AddDynamic / AddUObject.

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Combat")
    FVOnCombatStarted OnCombatStarted;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Combat")
    FVOnCombatEnded OnCombatEnded;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Combat")
    FVOnTurnBegan OnTurnBegan;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Combat")
    FVOnBurstPhaseStarted OnBurstPhaseStarted;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Combat")
    FVOnBurstPhaseEnded OnBurstPhaseEnded;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Combat")
    FVOnCharacterDied OnCharacterDied;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Progression")
    FVOnLevelUp OnLevelUp;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Progression")
    FVOnSkillUnlocked OnSkillUnlocked;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Progression")
    FVOnQuestCompleted OnQuestCompleted;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Progression")
    FVOnCompanionRecruited OnCompanionRecruited;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Progression")
    FVOnApprovalChanged OnApprovalChanged;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|World")
    FVOnZoneTransitioned OnZoneTransitioned;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|World")
    FVOnChapterAnnounced OnChapterAnnounced;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|World")
    FVOnAnchorDestroyed OnAnchorDestroyed;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|World")
    FVOnNullriftLevelChanged OnNullriftLevelChanged;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Economy")
    FVOnGoldChanged OnGoldChanged;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Economy")
    FVOnUnveiledMarksChanged OnUnveiledMarksChanged;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Economy")
    FVOnItemPickedUp OnItemPickedUp;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Misc")
    FVOnShadowResolved OnShadowResolved;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Misc")
    FVOnSevenfoldNoteTriggered OnSevenfoldNoteTriggered;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Misc")
    FVOnDayChanged OnDayChanged;

    // Phase 78 — Companion Relationships & Reactions
    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Companions")
    FVOnRelationshipTierChanged OnRelationshipTierChanged;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Companions")
    FVOnPartyReactionFired OnPartyReactionFired;

    UPROPERTY(BlueprintAssignable, Category = "Valdruun|Events|Companions")
    FVOnObservationFired OnObservationFired;


    // ─── Traversal State ──────────────────────────────────────────────────────
    // No subsystem owns traversal state — the dispatcher holds it as transient
    // bool fields. Not serialized. Set by VBlueprintEventLibrary trigger functions.

    /**
     * True while the party is on an active traversal path (climbing, swimming, etc.).
     * Reset to false by TriggerTraversalCompleted or any zone transition.
     * Read by VBlueprintQueryLibrary::IsTraversing().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Valdruun|State|Traversal")
    bool bIsTraversing = false;

    /**
     * True while the party is submerged underwater.
     * A subset of bIsTraversing — both are true simultaneously during underwater segments.
     * Read by VBlueprintQueryLibrary::IsUnderwater().
     */
    UPROPERTY(BlueprintReadOnly, Category = "Valdruun|State|Traversal")
    bool bIsUnderwater = false;

    /** The traversal type currently active. Only meaningful when bIsTraversing is true. */
    UPROPERTY(BlueprintReadOnly, Category = "Valdruun|State|Traversal")
    EVTraversalPathType CurrentTraversalType = EVTraversalPathType::Standard;


    // ─── Broadcast Methods (called by VBlueprintEventLibrary) ─────────────────
    // These are not Blueprint-callable — only VBlueprintEventLibrary calls them.
    // Declared public so the static library functions can reach them without
    // needing to friend-declare the library class.

    /** Broadcasts OnCombatStarted and clears any traversal state. */
    void BroadcastCombatStarted(FName FirstEnemyName, bool bIsBossEncounter);

    /** Broadcasts OnCombatEnded. */
    void BroadcastCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned);

    /** Broadcasts OnTurnBegan. */
    void BroadcastTurnBegan(FName CharacterName, bool bIsPlayerControlled);

    /** Broadcasts OnBurstPhaseStarted. */
    void BroadcastBurstPhaseStarted(FName CharacterName);

    /** Broadcasts OnBurstPhaseEnded. */
    void BroadcastBurstPhaseEnded(FName CharacterName);

    /** Broadcasts OnCharacterDied. */
    void BroadcastCharacterDied(FName CharacterName, bool bIsPartyMember);

    /** Broadcasts OnLevelUp. */
    void BroadcastLevelUp(FName CharacterName, int32 NewLevel);

    /** Broadcasts OnSkillUnlocked. */
    void BroadcastSkillUnlocked(FName CharacterName, FName NodeID);

    /** Broadcasts OnChapterAnnounced. */
    void BroadcastChapterAnnounced(int32 ChapterIndex);

    /** Broadcasts OnItemPickedUp. */
    void BroadcastItemPickedUp(FName ItemID, int32 Quantity);

    /** Broadcasts OnShadowResolved. */
    void BroadcastShadowResolved(FName ChosenCharacterName);

    /** Broadcasts OnSevenfoldNoteTriggered. Calls VSevenfoldTracker::NotifyMotifAppearance internally. */
    void BroadcastSevenfoldNote(int32 NoteIndex);

    /** Broadcasts OnDayChanged. */
    void BroadcastDayChanged(int32 NewDayNumber);

    /** Sets bIsTraversing and CurrentTraversalType. Sets bIsUnderwater if PathType == Underwater. */
    void SetTraversalActive(FName ZoneID, EVTraversalPathType PathType);

    /** Clears bIsTraversing and bIsUnderwater. */
    void ClearTraversal(FName ZoneID);

    /**
     * Called by VTraversalManager when a traversal sequence begins.
     * Sets bIsTraversing state so VBlueprintQueryLibrary::IsTraversing() returns true.
     * @param PathType  The type of traversal that started.
     */
    void BroadcastTraversalStarted(EVTraversalPathType PathType);

    /**
     * Called by VTraversalManager when a traversal sequence ends (completed or cancelled).
     * Clears bIsTraversing state.
     */
    void BroadcastTraversalCompleted();

    // Phase 78 — Companion Relationships & Reactions

    /**
     * Broadcasts OnRelationshipTierChanged.
     * Called by VCompanionRelationshipManager when a value delta crosses a tier threshold.
     */
    void BroadcastRelationshipTierChanged(FName SubjectCompanionID, FName ObjectCompanionID, EVRelationshipTier NewTier);

    /**
     * Broadcasts OnPartyReactionFired.
     * Called by VPartyReactionSystem after the reaction line passes all eligibility gates.
     * The line is already resolved — Blueprint displays it directly via VBanterWidget.
     */
    void BroadcastPartyReactionFired(const FVBanterLine& ReactionLine);

    /**
     * Broadcasts OnObservationFired.
     * Called by VCompanionObservationSystem after the observation passes all eligibility gates.
     * The line is already resolved — Blueprint displays it directly via VBanterWidget.
     */
    void BroadcastObservationFired(const FVBanterLine& ObservationLine);


private:

    // ─── Re-broadcast handlers (bound in Initialize, removed in Deinitialize) ─

    /** Bound to VCurrencyManager::OnGoldChanged. Re-fires OnGoldChanged. */
    UFUNCTION()
    void HandleGoldChanged(int32 NewTotal, int32 Delta);

    /** Bound to VCurrencyManager::OnUnveiledMarksChanged. Re-fires OnUnveiledMarksChanged. */
    UFUNCTION()
    void HandleUnveiledMarksChanged(int32 NewTotal, int32 Delta);

    /** Bound to VQuestManager::OnQuestCompleted. Re-fires OnQuestCompleted. */
    UFUNCTION()
    void HandleQuestCompleted(FName QuestID);

    /** Bound to VCompanionManager::OnCompanionRecruited. Re-fires OnCompanionRecruited. */
    UFUNCTION()
    void HandleCompanionRecruited(FName CompanionID);

    /**
     * Bound to VApprovalSystem::OnApprovalTierChanged. Re-fires OnApprovalChanged.
     * Note: EVApprovalTier includes a FName CompanionID parameter — see VApprovalSystem.h.
     */
    UFUNCTION()
    void HandleApprovalTierChanged(FName CompanionID, EVApprovalTier OldTier, EVApprovalTier NewTier);

    /** Bound to VLeyLineSubsystem::OnNullriftLevelChanged. Re-fires OnNullriftLevelChanged.
     *  Actual delegate: (ZoneID, NewLevel, NewStage) — stage is discarded; we re-broadcast level only. */
    UFUNCTION()
    void HandleNullriftLevelChanged(FName ZoneID, float NewLevel, EVNullriftStage NewStage);

    /**
     * Bound to VNullAnchorManager::OnAnchorStateChanged.
     * Only re-fires OnAnchorDestroyed when NewState == EVAnchorState::Destroyed.
     */
    UFUNCTION()
    void HandleAnchorStateChanged(FName AnchorID, EVAnchorState NewState);

    /** Bound to VZoneManager::OnZoneTransitioned. Re-fires OnZoneTransitioned. */
    UFUNCTION()
    void HandleZoneTransitioned(FName PreviousZoneID, FName NewZoneID, UVZoneData* NewZoneData);
};
