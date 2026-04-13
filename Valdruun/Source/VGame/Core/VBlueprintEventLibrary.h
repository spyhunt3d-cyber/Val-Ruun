#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "VTypes.h"
#include "Audio/VSevenfoldTracker.h"   // EVMotifScene
#include "VBlueprintEventLibrary.generated.h"


/**
 * UVBlueprintEventLibrary
 *
 * Static Blueprint-callable functions that trigger gameplay events.
 *
 * WHAT IT DOES
 * ─────────────
 * These are one-line "trigger" calls for Blueprint. Each function:
 *   1. Calls into the appropriate C++ subsystem or character (the real action).
 *   2. Broadcasts through UVGameEventDispatcher so any Blueprint listener hears it.
 *
 * WHY STATIC
 * ──────────
 * UBlueprintFunctionLibrary methods are static so they can be called from anywhere
 * in Blueprint without a reference to a specific object. The WorldContextObject
 * parameter gives the function access to the game world (and thus all subsystems).
 * UE5 handles this automatically — Blueprint doesn't need to pass WorldContextObject.
 *
 * FUNCTION GROUPS
 * ────────────────
 * Group 1 — Combat (6 functions)
 * Group 2 — Progression (6 functions)
 * Group 3 — World (6 functions)
 * Group 4 — Economy (3 functions)
 * Group 5 — Miscellaneous (6 functions)
 *
 * GDD reference: Phase 59 — Blueprint Event Hook Library
 */
UCLASS()
class VGAME_API UVBlueprintEventLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:

    // =========================================================================
    // GROUP 1 — COMBAT
    // These are called by the battle manager Blueprint (or Battle subsystem C++)
    // at the start and end of encounters and significant combat events.
    // =========================================================================

    // ── Phase 82 additions ──────────────────────────────────────────────────
    // Combat Systems Completion: typed enemy death effects.

    /**
     * Fires the correct typed death effect for a killed enemy.
     * The battle manager calls this immediately after VEnemyDeathSystem::NotifyEnemyKilled()
     * resolves the EVEnemyDeathType, passing it here so Blueprint listeners can
     * spawn the matching VFX sequence (dissolve / collapse / shatter / boss destruction).
     *
     * @param DeadEnemyName  FName identifier of the killed enemy (for log cross-referencing).
     * @param DeathType      The typed death effect resolved from UVEnemyData::DeathType.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerDeathEffect(const UObject* WorldContextObject,
                                   FName DeadEnemyName, EVEnemyDeathType DeathType);

    // ────────────────────────────────────────────────────────────────────────

    /**
     * Notify all listeners that a new battle has begun.
     * Call this immediately before the first ATB turn begins.
     *
     * @param FirstEnemyName    Display name of the lead enemy (boss name for boss fights).
     * @param bIsBossEncounter  True if this is an Archon or World Boss encounter.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerCombatStarted(const UObject* WorldContextObject,
                                     FName FirstEnemyName, bool bIsBossEncounter);

    /**
     * Notify all listeners that a battle has ended.
     * Call this after the combat rewards screen acknowledges the result.
     *
     * @param bVictory      True if the party won; false on retreat or game over.
     * @param GoldEarned    Gold awarded (0 on retreat/game over).
     * @param XPEarned      XP awarded to each active party member (0 on retreat/game over).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerCombatEnded(const UObject* WorldContextObject,
                                   bool bVictory, int32 GoldEarned, int32 XPEarned);

    /**
     * Notify all listeners that a character's turn has begun.
     * Called by VCombatComponent at the start of each turn.
     *
     * @param CharacterName         Actor display name.
     * @param bIsPlayerControlled   True for party members; false for enemies.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerTurnBegan(const UObject* WorldContextObject,
                                 FName CharacterName, bool bIsPlayerControlled);

    /**
     * Notify all listeners that a Burst Phase window has opened for a character.
     * Called by VBurstSystem when the Burst Bar hits 100.
     *
     * @param CharacterName  The party member whose Burst Bar filled.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerBurstPhaseStarted(const UObject* WorldContextObject, FName CharacterName);

    /**
     * Notify all listeners that a Burst Phase window has closed.
     * Called by VBurstSystem when the window timer expires or all burst actions are used.
     *
     * @param CharacterName  The party member whose Burst Phase ended.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerBurstPhaseEnded(const UObject* WorldContextObject, FName CharacterName);

    /**
     * Notify all listeners that a combatant has been reduced to 0 HP.
     * Called by VBaseCharacter::TakeDamage when CurrentHP hits 0.
     *
     * @param CharacterName    Actor display name.
     * @param bIsPartyMember   True if this is a party member (triggers game-over checks).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Combat",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerCharacterDied(const UObject* WorldContextObject,
                                     FName CharacterName, bool bIsPartyMember);


    // =========================================================================
    // GROUP 2 — PROGRESSION
    // Called by VExperienceManager, VSkillTree, VQuestManager, etc.
    // =========================================================================

    /**
     * Notify all listeners that a party member has gained a level.
     * Called by VExperienceManager after applying stat growth via VClassBase.
     *
     * @param CharacterName  Display name of the character who levelled up.
     * @param NewLevel       The new level value (2–30 standard, 2–50 NG+).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Progression",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerLevelUp(const UObject* WorldContextObject, FName CharacterName, int32 NewLevel);

    /**
     * Notify all listeners that a skill node has been permanently unlocked.
     * Called by VSkillTree::TryUnlockNode after a successful SP spend.
     *
     * @param CharacterName  Display name of the character who unlocked the node.
     * @param NodeID         FName ID of the skill node (e.g. "Ruinedge_T1_Cleave").
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Progression",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerSkillUnlocked(const UObject* WorldContextObject,
                                     FName CharacterName, FName NodeID);

    /**
     * Notify all listeners that a quest has been completed.
     * This is a pass-through — VQuestManager::CompleteQuest already fires
     * its own delegate; this function re-broadcasts through the dispatcher hub.
     * Call this AFTER VQuestManager::CompleteQuest so rewards are already applied.
     *
     * @param QuestID  FName ID of the completed quest (e.g. VQuestIDs::Prologue_TheRope).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Progression",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerQuestCompleted(const UObject* WorldContextObject, FName QuestID);

    /**
     * Notify all listeners that a companion has been recruited.
     * VCompanionManager::RecruitCompanion also broadcasts its own delegate —
     * this function exists so Blueprint-side recruitment paths (dialogue scripts)
     * have a clear single call to make.
     * Internally calls VCompanionManager::RecruitCompanion.
     *
     * @param CompanionID  FName ID from VCompanionIDs namespace (e.g. VCompanionIDs::Keth).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Progression",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerCompanionRecruited(const UObject* WorldContextObject, FName CompanionID);

    /**
     * Modify a companion's approval value and notify all listeners.
     * Internally calls VApprovalSystem::ModifyApproval.
     * VApprovalSystem will fire OnApprovalTierChanged (and thus the dispatcher's
     * OnApprovalChanged) if the tier changes as a result.
     *
     * @param CompanionID  FName ID of the companion.
     * @param Delta        Positive to increase approval, negative to decrease.
     *                     Clamped to the [0, 100] range by VApprovalSystem.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Progression",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerApprovalChanged(const UObject* WorldContextObject,
                                       FName CompanionID, int32 Delta);

    /**
     * Trigger shadow resolve: plays the Material Parameter Collection transition
     * on AVProtagonist, then notifies all listeners via the dispatcher.
     * Calls AVProtagonist::ResolveFromShadow() internally.
     *
     * @param ChosenCharacterName  The name the player entered at character creation.
     *                             Passed through to OnShadowResolved for UI display.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Progression",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerShadowResolved(const UObject* WorldContextObject, FName ChosenCharacterName);


    // =========================================================================
    // GROUP 3 — WORLD
    // Called by zone transitions, chapter state machine, and Nullrift events.
    // =========================================================================

    /**
     * Trigger a zone transition. Internally calls VZoneManager::TransitionToZone.
     * VZoneManager will broadcast OnZoneTransitioned — the dispatcher re-broadcasts it.
     * Only use this from Blueprint. C++ should call VZoneManager::TransitionToZone directly.
     *
     * @param NewZoneID  FName from VZoneIDs namespace (e.g. VZoneIDs::Firstaria_Plains).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerZoneTransitioned(const UObject* WorldContextObject, FName NewZoneID);

    /**
     * Notify all listeners that a chapter announcement has begun playing.
     * Called by the VChapterAnnouncementWidget after BeginAnnouncement fires.
     *
     * @param ChapterIndex  0 = Prologue, 1–8 = Chapter 1–8, 9 = Finale.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerChapterAnnounced(const UObject* WorldContextObject, int32 ChapterIndex);

    /**
     * Destroy a Null Anchor and notify all listeners.
     * Internally calls VNullAnchorManager::SetAnchorState(AnchorID, EVAnchorState::Destroyed).
     *
     * @param AnchorID  FName ID of the anchor (e.g. "Anchor_Firstaria").
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerAnchorDestroyed(const UObject* WorldContextObject, FName AnchorID);

    /**
     * Notify all listeners that Nullrift corruption has changed in a zone.
     * VLeyLineSubsystem fires its own delegate automatically — call this only
     * from Blueprint scripts that directly modify Nullrift levels.
     *
     * @param ZoneID    FName ID of the affected zone.
     * @param NewLevel  Corruption level [0.0, 1.0].
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerNullriftLevelChanged(const UObject* WorldContextObject,
                                            FName ZoneID, float NewLevel);

    /**
     * Start an overworld traversal sequence and notify all listeners.
     * Sets bIsTraversing = true on the dispatcher and broadcasts nothing —
     * VBlueprintQueryLibrary::IsTraversing() becomes true immediately.
     *
     * @param ZoneID    The zone the party is traversing through.
     * @param PathType  What kind of traversal is starting (Standard/Climbing/Underwater/Aerial).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerTraversalStarted(const UObject* WorldContextObject,
                                        FName ZoneID, EVTraversalPathType PathType);

    /**
     * End an overworld traversal and notify all listeners.
     * Sets bIsTraversing = false and bIsUnderwater = false on the dispatcher.
     *
     * @param ZoneID  The zone the traversal was occurring in.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerTraversalCompleted(const UObject* WorldContextObject, FName ZoneID);

    // ── Phase 80 additions ──────────────────────────────────────────────────

    /**
     * Notify all listeners that a mine lift has started moving.
     * Called by AVLiftActor::BeginMovement after the lift departs its platform.
     * Blueprint VBanterManager and VAmbientAudioManager bind to the dispatcher to
     * react (e.g. play lift motor audio, suppress banter mid-ride).
     *
     * @param LiftActorName  GetName() of the AVLiftActor, for diagnostics.
     * @param bAscending     True if the lift is going up; false if descending.
     * @param Duration       Effective movement duration in seconds.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerLiftStart(const UObject* WorldContextObject,
                                 FName LiftActorName, bool bAscending, float Duration);

    /**
     * Notify all listeners that a mine lift has arrived at its destination platform.
     * Called by AVLiftActor::OnArrivalComplete after the lift snaps to its stop position.
     *
     * @param LiftActorName  GetName() of the AVLiftActor.
     * @param bAtTop         True if the lift arrived at the top; false if at the bottom.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|World",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerLiftComplete(const UObject* WorldContextObject,
                                    FName LiftActorName, bool bAtTop);


    // =========================================================================
    // GROUP 4 — ECONOMY
    // VCurrencyManager already fires its own delegates; these exist so Blueprint
    // scripts that perform direct economy actions have an explicit trigger call.
    // =========================================================================

    /**
     * Add gold to the player's inventory and notify all listeners.
     * Internally calls VCurrencyManager::AddGold.
     *
     * @param Amount  Gold to add. Must be > 0. Clamped internally.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Economy",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerGoldGained(const UObject* WorldContextObject, int32 Amount);

    /**
     * Add Unveiled Marks to the player's account and notify all listeners.
     * Internally calls VCurrencyManager::AddUnveiledMarks.
     *
     * @param Amount  Marks to add. Must be > 0. Clamped internally.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Economy",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerUnveiledMarksGained(const UObject* WorldContextObject, int32 Amount);

    /**
     * Notify all listeners that an item was picked up.
     * Does NOT add the item to inventory — you must call VInventoryComponent::AddItem
     * separately. This function only fires the dispatcher event for Blueprint listeners
     * (achievement system, codex unlock, etc.).
     *
     * @param ItemID    FName from VItemIDs namespace (e.g. VItemIDs::Hearthvial).
     * @param Quantity  Number of this item picked up.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Economy",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerItemPickedUp(const UObject* WorldContextObject, FName ItemID, int32 Quantity);


    // =========================================================================
    // GROUP 5 — MISCELLANEOUS
    // Audio, cinematic, and day-cycle events.
    // =========================================================================

    /**
     * Trigger a Sevenfold Motif note and notify all listeners.
     * Internally calls VSevenfoldTracker::NotifyMotifAppearance(Scene).
     * All 7 partial motif appearances must be tracked for the True Ending condition.
     *
     * @param MotifScene  Which narrative context is playing the motif.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Misc",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerSevenfoldNote(const UObject* WorldContextObject, EVMotifScene MotifScene);

    /**
     * Notify all listeners that the in-game day counter has advanced.
     * Called by VTimeSubsystem when its day counter increments.
     *
     * @param NewDayNumber  The new absolute day number since game start (1-based).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Misc",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerDayChanged(const UObject* WorldContextObject, int32 NewDayNumber);

    /**
     * Notify all listeners that the party has entered an underwater segment.
     * Sets bIsUnderwater = true on the dispatcher (implies bIsTraversing = true).
     * Call this AFTER TriggerTraversalStarted(ZoneID, Underwater).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Misc",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerUnderwaterEntered(const UObject* WorldContextObject, FName ZoneID);

    /**
     * Notify all listeners that the party has exited an underwater segment.
     * Clears bIsUnderwater. Does NOT clear bIsTraversing (they may still be traversing).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Misc",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerUnderwaterExited(const UObject* WorldContextObject);

    /**
     * Notify all listeners that a cinematic (Type A or Type B) has started playing.
     *
     * @param CutsceneID  FName identifier for the cinematic (matches UVCinematicData asset name).
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Misc",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerCutsceneStarted(const UObject* WorldContextObject, FName CutsceneID);

    /**
     * Notify all listeners that a cinematic has finished (or been skipped).
     *
     * @param CutsceneID  FName identifier for the cinematic.
     */
    UFUNCTION(BlueprintCallable, Category = "Valdruun|Events|Misc",
        meta = (WorldContext = "WorldContextObject"))
    static void TriggerCutsceneEnded(const UObject* WorldContextObject, FName CutsceneID);
};
