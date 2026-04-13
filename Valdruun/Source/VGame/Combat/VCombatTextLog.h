#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "VTypes.h"
#include "VCombatTextLog.generated.h"

// ─── Delegate Declarations ────────────────────────────────────────────────────

/** Fires whenever a new log entry is pushed — Widget binds this to refresh the visible window. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnCombatLogUpdated);

// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVCombatLogEntry
 *
 * A single entry in the scrollable combat log.
 * Stored in the ring buffer inside VCombatTextLog.
 */
USTRUCT(BlueprintType)
struct FVCombatLogEntry
{
    GENERATED_BODY()

    /** The display text for this log line (e.g. "Rimvael dealt 142 Ice damage to Cassin."). */
    UPROPERTY(BlueprintReadOnly, Category = "CombatLog")
    FText EntryText;

    /** Category used for color-coding and icon selection in Blueprint. */
    UPROPERTY(BlueprintReadOnly, Category = "CombatLog")
    EVLogEntryType EntryType = EVLogEntryType::Damage;

    /** Turn number when this entry was created. Blueprint may display this as a label. */
    UPROPERTY(BlueprintReadOnly, Category = "CombatLog")
    int32 TurnNumber = 0;

    FVCombatLogEntry() {}
    FVCombatLogEntry(FText InText, EVLogEntryType InType, int32 InTurn)
        : EntryText(InText), EntryType(InType), TurnNumber(InTurn) {}
};


/**
 * UVCombatTextLog
 *
 * Accumulates and provides scrollable access to combat event log entries.
 *
 * Entries are stored newest-first. The scroll window is:
 *   [ScrollOffset, ScrollOffset + CombatLogMaxVisibleEntries)
 * ScrollOffset = 0 shows the most recent entries.
 * Increasing ScrollOffset scrolls back in time.
 *
 * Ring buffer behaviour: when the stored entry count exceeds
 * CombatLogMaxStoredEntries (200), the oldest entry is dropped.
 *
 * Static helper methods (Push*) are the main entry points. Blueprint
 * can also call PushRawEntry if it needs to log something C++ doesn't
 * know about (e.g. a custom skill effect outcome).
 *
 * Pattern: UObject-per-encounter, owned by the battle manager.
 * Create: NewObject<UVCombatTextLog>(BattleManager)
 * Lifecycle: InitializeLog(TurnNumber) → Push*() per event → Shutdown()
 */
UCLASS(BlueprintType, Blueprintable)
class VGAME_API UVCombatTextLog : public UObject
{
    GENERATED_BODY()

public:

    // ─── Lifecycle ────────────────────────────────────────────────────────────

    /**
     * Call at combat start to reset the log for a new encounter.
     * @param StartingTurn  Initial turn number (usually 1).
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void InitializeLog(int32 StartingTurn = 1);

    /** Clears all entries and resets scroll offset. Call at combat end. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void Shutdown();

    // ─── Entry Pushing ────────────────────────────────────────────────────────

    /**
     * Push any raw log entry. The typed helpers below call this internally.
     * Blueprint may call this directly for custom entries.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushRawEntry(const FText& Text, EVLogEntryType Type);

    /** Push a damage event: "Attacker dealt N [Element] damage to Target." */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushDamageEntry(FName AttackerID, FName TargetID, int32 DamageAmount,
                         EVElementType Element, bool bIsCritical, bool bIsMiss);

    /** Push a heal event: "Healer restored N HP to Target." */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushHealEntry(FName HealerID, FName TargetID, int32 HealAmount);

    /** Push a status effect event: "Target was afflicted with Status." */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushStatusEntry(FName TargetID, EVStatusEffect Status, bool bApplied);

    /** Push a shield break event: "Element shield broken on EnemyName." */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushBreakEntry(FName EnemyID, EVElementType BrokenElement, int32 LayersRemaining);

    /** Push a stagger event: "EnemyName was staggered!" */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushStaggerEntry(FName EnemyID);

    /** Push a flee event: "EnemyName fled the battle." */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushFleeEntry(FName EnemyID, bool bSuccess);

    /** Push a character death or downed event. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushDeathEntry(FName CharacterID, bool bIsPartyMember, bool bIsDowned);

    /** Push a revival event: "Reviver revived Target." */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushRevivalEntry(FName ReviverID, FName TargetID);

    /** Push a burst phase event: "CharacterName activated Burst Phase!" */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushBurstEntry(FName CharacterID);

    /** Push a hazard event: "CharacterName was struck by HazardType." */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushHazardEntry(FName CharacterID, EVHazardType HazardType, bool bEffectApplied);

    /** Push a boss phase transition entry: "BossName entered Phase N." */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void PushPhaseTransitionEntry(FName BossID, int32 NewPhaseIndex);

    // ─── Scroll API ───────────────────────────────────────────────────────────

    /**
     * Returns the current visible window of entries starting from ScrollOffset.
     * Index 0 = most recently added entry (when ScrollOffset == 0).
     * Returns at most CombatLogMaxVisibleEntries entries.
     */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    TArray<FVCombatLogEntry> GetVisibleEntries() const;

    /** Scroll the log window back in time by one entry. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void ScrollUp();

    /** Scroll the log window forward (toward newest entries). */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void ScrollDown();

    /** Jump the log window back to the newest entry (ScrollOffset = 0). */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void ScrollToNewest();

    /** Total number of entries stored in the log. */
    UFUNCTION(BlueprintPure, Category = "Combat|Log")
    int32 GetEntryCount() const { return LogEntries.Num(); }

    /** Current scroll offset (0 = newest). Blueprint may display this as a position indicator. */
    UFUNCTION(BlueprintPure, Category = "Combat|Log")
    int32 GetScrollOffset() const { return ScrollOffset; }

    /** True if there are older entries above the current visible window. */
    UFUNCTION(BlueprintPure, Category = "Combat|Log")
    bool CanScrollUp() const;

    /** True if the scroll window is not already at the newest entry. */
    UFUNCTION(BlueprintPure, Category = "Combat|Log")
    bool CanScrollDown() const { return ScrollOffset > 0; }

    // ─── Turn Tracking ────────────────────────────────────────────────────────

    /** Call at the start of each turn so entries are stamped with the correct turn number. */
    UFUNCTION(BlueprintCallable, Category = "Combat|Log")
    void SetCurrentTurn(int32 TurnNumber) { CurrentTurn = TurnNumber; }

    // ─── Delegates ────────────────────────────────────────────────────────────

    /**
     * Fires after every PushRawEntry call.
     * VCombatLogWidget binds this to refresh its displayed entries.
     */
    UPROPERTY(BlueprintAssignable, Category = "Combat|Log")
    FVOnCombatLogUpdated OnCombatLogUpdated;

private:

    /**
     * All stored entries. Newest entries are prepended (index 0 = most recent).
     * When count exceeds CombatLogMaxStoredEntries, the last entry is removed.
     */
    TArray<FVCombatLogEntry> LogEntries;

    /** How many entries into the past the current scroll window starts. */
    int32 ScrollOffset = 0;

    /** Current turn number stamped on new entries. */
    int32 CurrentTurn = 1;

    /**
     * Internal push — prepends the entry, trims the buffer, resets scroll to
     * newest, and broadcasts OnCombatLogUpdated.
     */
    void AddEntry(FVCombatLogEntry Entry);

    /** Returns a display-friendly element name (e.g. "Ice", "Null"). */
    static FText GetElementName(EVElementType Element);

    /** Returns a display-friendly status effect name. */
    static FText GetStatusName(EVStatusEffect Status);

    /** Returns a display-friendly hazard name. */
    static FText GetHazardName(EVHazardType Hazard);
};
