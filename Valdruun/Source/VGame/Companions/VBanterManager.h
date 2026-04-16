// VBanterManager.h
// GameInstance subsystem that manages companion banter line selection and queueing.
//
// Banter is distinct from narrative dialogue (VDialogueManager):
//   - No player input, no node tree, no scene state
//   - Short one-off voice lines triggered by gameplay events
//   - Companion speaks from their current party position, not a dialogue camera
//
// How it works:
//   1. VGameEventDispatcher delegates fire → VBanterManager handler methods
//   2. Handler calls TriggerBanter(EVBanterTrigger, ContextID)
//   3. GetEligibleLines() runs a 6-gate filter against all registered lines
//   4. SelectLine() picks by staleness (least-recently-spoken companion first),
//      then random among that companion's eligible lines
//   5. FireOrEnqueue() either broadcasts OnBanterLineReady immediately or
//      pushes to the queue (max depth BanterQueueMaxDepth = 2)
//   6. Blueprint creates/animates VBanterWidget from OnBanterLineReady
//
// Phase 74 — Combat Banter & World Reactivity

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"          // EVBanterTrigger, EVApprovalTier
#include "VBanterData.h"     // UVBanterData
#include "VBanterManager.generated.h"

// ── Broadcast struct ──────────────────────────────────────────────────────────

/**
 * FVBanterLine — the resolved banter line broadcast to Blueprint.
 *
 * Blueprint binds to UVBanterManager::OnBanterLineReady and receives this struct
 * instead of a raw UVBanterData pointer. This decouples the widget from the
 * DataAsset lifecycle (DataAssets can be GC-collected between frames if not held).
 *
 * SpeakerID    — companion identifier (e.g. "Keth"); used for portrait lookup
 * BanterText   — the localised caption text for the speech bubble
 * VoiceLineID  — passed to Blueprint → VAudioManager; NAME_None = text-only
 * TriggerEvent — which event caused this line (Blueprint can style per-trigger)
 */
USTRUCT(BlueprintType)
struct FVBanterLine
{
    GENERATED_BODY()

    /** Companion ID — matches VCompanionIDs namespace key. */
    UPROPERTY(BlueprintReadOnly)
    FName SpeakerID;

    /** Localised subtitle text displayed in the speech bubble. */
    UPROPERTY(BlueprintReadOnly)
    FText BanterText;

    /** Audio asset identifier; NAME_None means no audio playback. */
    UPROPERTY(BlueprintReadOnly)
    FName VoiceLineID;

    /** The gameplay event that triggered this line. */
    UPROPERTY(BlueprintReadOnly)
    EVBanterTrigger TriggerEvent = EVBanterTrigger::None;
};

// ── Delegate declarations ─────────────────────────────────────────────────────

/**
 * Fired when a banter line is ready to display.
 * Blueprint binds this to create/animate VBanterWidget.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBanterLineReady, FVBanterLine, Line);

/**
 * Fired when the active banter line is dismissed (timed out or manually dismissed).
 * Blueprint binds this to hide/animate out VBanterWidget.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBanterLineDismissed);

// ── Subsystem ─────────────────────────────────────────────────────────────────

/**
 * UVBanterManager — GameInstance subsystem for companion banter.
 *
 * Lifecycle:
 *   Initialize()    — binds to VGameEventDispatcher delegates
 *   Deinitialize()  — unbinds all delegates, clears state
 *
 * Registration:
 *   RegisterBanterLine(UVBanterData*) — called once per DataAsset at startup
 *   RegisterAllBanterLines(TArray<UVBanterData*>) — batch registration
 *
 * Blueprint entry points (none — all triggers come from VGameEventDispatcher):
 *   DismissBanter() — call from VBanterWidget when the line should be dismissed
 *   NotifyNewGamePlus() — call from VNewGamePlusManager to reset cooldown state
 */
UCLASS()
class VGAME_API UVBanterManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ── USubsystem interface ──────────────────────────────────────────────────

    /** Binds to VGameEventDispatcher delegates. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Unbinds all delegates and clears state. */
    virtual void Deinitialize() override;

    // ── Registration ─────────────────────────────────────────────────────────

    /**
     * Register one banter DataAsset with the manager.
     * Call from Blueprint or a startup DataRegistry class before gameplay begins.
     * Logs a Warning and no-ops on null, duplicate (same pointer), or None SpeakerID.
     */
    UFUNCTION(BlueprintCallable, Category = "Banter|Registration")
    void RegisterBanterLine(UVBanterData* BanterData);

    /**
     * Convenience batch-registration for all banter assets.
     * Calls RegisterBanterLine() for each non-null entry.
     */
    UFUNCTION(BlueprintCallable, Category = "Banter|Registration")
    void RegisterAllBanterLines(const TArray<UVBanterData*>& AllLines);

    // ── Ambient NPC one-liners ────────────────────────────────────────────────

    /**
     * Broadcast a pre-built banter line without the companion eligibility filters.
     * Used by AVNPCInteractable when an ambient dialogue bank returns a line —
     * the bank component already handled all flag/cooldown gating, so we just
     * need the queue/display logic here.
     *
     * If a banter line is already active and the queue is not full
     * (BanterQueueMaxDepth), the line is buffered. Otherwise it is discarded
     * so generic NPCs never spam over active dialogue or each other.
     *
     * @param Line  The resolved line to broadcast (SpeakerID, BanterText, VoiceLineID).
     */
    UFUNCTION(BlueprintCallable, Category = "Banter|Ambient")
    void TriggerAmbientLine(FVBanterLine Line);

    // ── Dismiss ───────────────────────────────────────────────────────────────

    /**
     * Dismiss the currently active banter line.
     * Called by VBanterWidget when BanterDisplaySeconds elapses or the player
     * presses a dismiss input.
     * If the queue has pending lines, the next one fires immediately.
     */
    UFUNCTION(BlueprintCallable, Category = "Banter")
    void DismissBanter();

    // ── NG+ reset ─────────────────────────────────────────────────────────────

    /**
     * Reset all cooldown tracking for a New Game Plus run.
     * Called by VNewGamePlusManager before the NG+ session starts.
     */
    UFUNCTION(BlueprintCallable, Category = "Banter")
    void NotifyNewGamePlus();

    // ── Queries ───────────────────────────────────────────────────────────────

    /** True if a banter line is currently being displayed. */
    UFUNCTION(BlueprintPure, Category = "Banter")
    bool IsBanterActive() const { return bBanterActive; }

    /** Number of lines waiting in the queue. */
    UFUNCTION(BlueprintPure, Category = "Banter")
    int32 GetQueueDepth() const { return BanterQueue.Num(); }

    // ── Delegates ─────────────────────────────────────────────────────────────

    /** Broadcast when a line is ready to be displayed by Blueprint. */
    UPROPERTY(BlueprintAssignable, Category = "Banter|Events")
    FOnBanterLineReady OnBanterLineReady;

    /** Broadcast when the active line has been dismissed. */
    UPROPERTY(BlueprintAssignable, Category = "Banter|Events")
    FOnBanterLineDismissed OnBanterLineDismissed;

private:

    // ── VGameEventDispatcher handler methods ──────────────────────────────────
    // Each handler maps an incoming dispatcher event to a banter trigger.
    // All handlers must have UFUNCTION() for dynamic delegate binding.

    UFUNCTION()
    void HandleCharacterDied(FName CharacterID, bool bIsPartyMember);

    UFUNCTION()
    void HandleBurstPhaseStarted(FName CharacterID);

    UFUNCTION()
    void HandleCombatEnded(bool bVictory, int32 GoldEarned, int32 XPEarned);

    UFUNCTION()
    void HandleZoneTransitioned(FName NewZoneID, FName PreviousZoneID);

    UFUNCTION()
    void HandleAnchorDestroyed(FName AnchorID);

    UFUNCTION()
    void HandleNullriftLevelChanged(FName ZoneID, float NewLevel);

    UFUNCTION()
    void HandleChapterAnnounced(int32 ChapterIndex);

    UFUNCTION()
    void HandleLevelUp(FName CharacterID, int32 NewLevel);

    // ── Core selection pipeline ───────────────────────────────────────────────

    /**
     * Entry point for all trigger paths. Runs eligibility filter → selection →
     * FireOrEnqueue.
     *
     * @param Trigger   The event that occurred.
     * @param ContextID Optional context (zone ID, anchor ID, etc.); NAME_None = no context.
     */
    void TriggerBanter(EVBanterTrigger Trigger, FName ContextID = NAME_None);

    /**
     * Filter all registered lines for Trigger against the 6 eligibility gates.
     * Returns only lines that pass all gates.
     *
     * Gates (in order):
     *   1. Active party membership — VCompanionManager::IsCompanionActive()
     *   2. Approval tier — VApprovalSystem::IsAtLeastTier(MinApprovalTier)
     *   3. Context filter — ContextID matches ContextFilter or ContextFilter is NAME_None
     *   4. Quest flag — VQuestManager::GetFlag(RequiredQuestFlag) != 0, or NAME_None
     *   5. Per-line cooldown — GetCurrentTime() - LastPlayedTime[LineID] >= cooldown
     *   6. Per-companion cooldown — GetCurrentTime() - CompanionLastBanterTime[SpeakerID] >= 30s
     */
    TArray<UVBanterData*> GetEligibleLines(EVBanterTrigger Trigger, FName ContextID) const;

    /**
     * Select one line from the eligible list using the staleness algorithm:
     *   1. Group eligible lines by SpeakerID
     *   2. Pick the SpeakerID whose CompanionLastBanterTime is oldest (least recently spoken)
     *   3. Among that companion's lines, pick one at random
     *
     * Returns nullptr if EligibleLines is empty.
     */
    UVBanterData* SelectLine(const TArray<UVBanterData*>& EligibleLines) const;

    /**
     * If no banter is active, broadcast OnBanterLineReady immediately.
     * If banter is active and queue < BanterQueueMaxDepth, enqueue.
     * Otherwise, discard (log Verbose).
     */
    void FireOrEnqueue(UVBanterData* Selected, EVBanterTrigger Trigger);

    /**
     * Broadcast OnBanterLineReady, update cooldown timestamps, set bBanterActive.
     */
    void FireLine(UVBanterData* Line, EVBanterTrigger Trigger);

    /**
     * Dequeue and fire the next pending banter line, if any.
     * Called by DismissBanter() after clearing the active line.
     */
    void TryDequeueNext();

    /**
     * Returns the wall-clock time used for cooldown comparisons.
     * Uses World->GetTimeSeconds() when a world exists; falls back to
     * FPlatformTime::Seconds() (stable across level loads).
     */
    double GetCurrentTime() const;

    /**
     * Returns true if the active game state is combat.
     * Used to choose between BanterGlobalCooldownSeconds and BanterCombatCooldownSeconds.
     */
    bool IsInCombat() const;

    // ── State ─────────────────────────────────────────────────────────────────

    /**
     * Registry: trigger type → list of registered DataAssets.
     * Populated by RegisterBanterLine() at startup.
     */
    // TMap<K,TArray<V>> cannot be a UPROPERTY. DataAsset refs are kept alive by the DataRegistry.
    TMap<EVBanterTrigger, TArray<TObjectPtr<UVBanterData>>> BanterRegistry;

    /** Wall-clock time (seconds) when the most recent banter line fired. */
    double GlobalLastBanterTime = 0.0;

    /** Per-companion: wall-clock time when that companion last spoke. */
    TMap<FName, double> CompanionLastBanterTime;

    /** Per-line: wall-clock time when that specific line last played. */
    TMap<FName, double> LineLastPlayedTime;

    /**
     * FIFO queue of pending banter lines buffered while a line is active.
     * Max depth: BanterQueueMaxDepth (2). Lines beyond that are discarded.
     *
     * UPROPERTY prevents GC from collecting DataAssets while they wait in queue.
     */
    UPROPERTY()
    TArray<TObjectPtr<UVBanterData>> BanterQueue;

    /**
     * Zones where Nullrift warning banter has already fired this session.
     * Debounces the high-frequency OnNullriftLevelChanged delegate.
     * A zone is removed from this set when its level drops below 0.5,
     * allowing the warning to fire again if Nullrift re-escalates.
     *
     * UPROPERTY so Deinitialize() can clear it cleanly.
     */
    UPROPERTY()
    TSet<FName> NullriftWarnedZones;

    /** True while a banter line is currently being displayed by Blueprint. */
    bool bBanterActive = false;

    /**
     * Stores the trigger type of the currently active line.
     * Used by DismissBanter() to pass context when dequeuing the next line.
     */
    EVBanterTrigger ActiveLineTrigger = EVBanterTrigger::None;
};
