// VPartyReactionSystem.h
// Manages companion party reaction lines - comments one companion makes
// about another companion's in-combat or party actions.
//
// Differs from VBanterManager in that reactions are specifically about
// one companion observing another (e.g. Cassin reacting when Vael lands
// a killing blow). They also feed into VCompanionRelationshipManager to
// accumulate relationship value changes.
//
// Architecture mirrors VBanterManager (6-gate eligibility filter, global
// cooldown, per-companion cooldown, staleness selection) with an additional
// relationship tier gate.
//
// Phase 78 - Companion Relationships & Party Reactions

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"          // EVPartyReactionTrigger, EVRelationshipTier
#include "Companions/VBanterManager.h"   // FVBanterLine (reused for broadcast)
#include "VPartyReactionSystem.generated.h"

// Forward declarations
class UVPartyReactionData;
class UVCompanionRelationshipManager;

/**
 * UVPartyReactionSystem
 *
 * UGameInstanceSubsystem that fires companion party reaction lines in response
 * to in-combat and party events. Reaction lines are broadcast as FVBanterLine
 * via VGameEventDispatcher::OnPartyReactionFired so Blueprint can display them
 * through the existing VBanterWidget pipeline.
 *
 * IMPORTANT - Cooldown model:
 *   - Global cooldown (PartyReactionGlobalCooldownSeconds = 20s): minimum time
 *     between ANY two reaction lines firing.
 *   - Per-companion cooldown (PartyReactionPerCompanionCooldownSeconds = 45s):
 *     minimum time before the same companion can react again.
 *   These stack: a companion can only react if BOTH cooldowns have elapsed.
 *
 * IMPORTANT - Relationship delta timing:
 *   The relationship value change (RelationshipValueDelta) is applied AFTER
 *   the line passes all eligibility gates and fires. It is not a prerequisite.
 *   This means the relationship grows from genuine moments, not from grinding.
 *
 * Blueprint setup (Phase 78):
 *   1. At startup, call RegisterAllReactionLines() with all DA_PartyReaction_* assets.
 *   2. Bind VGameEventDispatcher::OnPartyReactionFired to show the line in VBanterWidget.
 *   3. VSaveManager does NOT need to save reaction state - cooldowns are session-only.
 */
UCLASS()
class VGAME_API UVPartyReactionSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ── Subsystem lifecycle ───────────────────────────────────────────────────

    /**
     * Binds to VGameEventDispatcher combat and party events.
     * Called automatically after all GameInstanceSubsystems are initialized.
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Removes delegate bindings and clears all runtime state. */
    virtual void Deinitialize() override;


    // ── Registration ─────────────────────────────────────────────────────────

    /**
     * Registers all party reaction DataAssets for use by the system.
     * Must be called at startup (GameMode BeginPlay) before any gameplay events fire.
     * Assets with TriggerEvent == None or SpeakerID == NAME_None are skipped.
     *
     * @param InReactionLines  All DA_PartyReaction_* assets to register.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|PartyReactions")
    void RegisterAllReactionLines(const TArray<UVPartyReactionData*>& InReactionLines);


    // ── Manual Trigger ────────────────────────────────────────────────────────

    /**
     * Manually triggers a reaction check for the given event.
     * Blueprint can call this for events the system doesn't auto-detect
     * (e.g. a specific scripted moment in a story scene).
     *
     * @param Trigger     The event type.
     * @param SubjectID   The companion who performed the action (the "about" companion).
     * @param ContextID   Optional context for narrowing (e.g. BossID, ZoneID).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|PartyReactions")
    void TriggerReactionCheck(EVPartyReactionTrigger Trigger, FName SubjectID, FName ContextID);


private:

    // ── Dispatcher event handlers ─────────────────────────────────────────────

    /** Bound to VGameEventDispatcher::OnCharacterDied. */
    UFUNCTION()
    void HandleCharacterDied(FName CharacterName, bool bIsPartyMember);

    /** Bound to VGameEventDispatcher::OnBurstPhaseStarted. */
    UFUNCTION()
    void HandleBurstPhaseStarted(FName CharacterName);

    /** Bound to VGameEventDispatcher::OnCombatEnded. */
    UFUNCTION()
    void HandleCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned);

    /** Bound to VGameEventDispatcher::OnLevelUp. */
    UFUNCTION()
    void HandleLevelUp(FName CharacterName, int32 NewLevel);


    // ── Line selection ────────────────────────────────────────────────────────

    /**
     * Core selection pipeline. Runs the 5-gate eligibility filter and staleness
     * selection algorithm, then fires the chosen line.
     *
     * @param Trigger    The trigger event type.
     * @param SubjectID  The companion who performed the action.
     * @param ContextID  Optional context narrowing.
     */
    void SelectAndFireReaction(EVPartyReactionTrigger Trigger, FName SubjectID, FName ContextID);

    /**
     * Builds the pool of eligible reaction lines for the given parameters.
     * Applies all 5 eligibility gates:
     *   1. Speaker is in active party (VCompanionManager::IsCompanionActive)
     *   2. AboutCompanionID matches SubjectID (or is NAME_None wildcard)
     *   3. Context filter matches (or is NAME_None)
     *   4. Approval tier gate (VApprovalSystem::IsAtLeastTier)
     *   5. Relationship tier gate (VCompanionRelationshipManager::IsAtLeastTier)
     *   6. Quest flag gate (VQuestManager::GetFlag)
     * Does NOT apply cooldown gates here - those are checked before calling SelectAndFireReaction.
     */
    TArray<UVPartyReactionData*> GetEligibleLines(EVPartyReactionTrigger Trigger, FName SubjectID, FName ContextID);

    /**
     * Chooses the speaker from the eligible pool using the staleness algorithm:
     * picks the speaker whose CompanionLastReactionTime is oldest, then picks
     * a random line from that speaker's eligible subset.
     * Returns nullptr if the pool is empty.
     */
    UVPartyReactionData* SelectByStalenesss(const TArray<UVPartyReactionData*>& EligibleLines);

    /**
     * Constructs an FVBanterLine from the selected reaction DataAsset and
     * broadcasts it via VGameEventDispatcher::BroadcastPartyReactionFired().
     * Also applies the RelationshipValueDelta and updates cooldown timestamps.
     */
    void FireReactionLine(UVPartyReactionData* SelectedLine, FName SubjectID);


    // ── State ─────────────────────────────────────────────────────────────────

    /**
     * All registered reaction lines, indexed by TriggerEvent.
     * Populated by RegisterAllReactionLines() at startup.
     */
    TMap<EVPartyReactionTrigger, TArray<TObjectPtr<UVPartyReactionData>>> ReactionRegistry;

    /**
     * Timestamp (FPlatformTime::Seconds) of the last reaction line that fired globally.
     * Enforces PartyReactionGlobalCooldownSeconds between any two reaction lines.
     */
    double LastGlobalReactionTime = 0.0;

    /**
     * Per-companion timestamp of their last reaction line.
     * Enforces PartyReactionPerCompanionCooldownSeconds per speaker.
     * Key: CompanionID FName.
     */
    TMap<FName, double> CompanionLastReactionTime;
};
