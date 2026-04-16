#include "UI/VGuildQuestTimerWidget.h"
#include "Quests/VQuestManager.h"
#include "VGameConstants.h"   // QuestExpiryCheckIntervalSeconds, GuildQuestTimerWarnSeconds, GuildQuestTimerCriticalSeconds

using namespace ValdruunConstants;

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVGuildQuestTimerWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the quest manager so TickExpiry() can fail expired quests.
    if (UGameInstance* GI = GetGameInstance())
    {
        CachedQuestMgr = GI->GetSubsystem<UVQuestManager>();
        if (!CachedQuestMgr)
        {
            UE_LOG(LogTemp, Error,
                TEXT("VGuildQuestTimerWidget::NativeConstruct — VQuestManager not found."));
        }
    }
}

void UVGuildQuestTimerWidget::NativeDestruct()
{
    // TIMER_SAFETY_PATTERN: clear the repeating expiry timer so it cannot fire
    // on a widget that has already been removed from the viewport and GC'd.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ExpiryCheckTimerHandle);
    }

    CachedQuestMgr = nullptr;

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVGuildQuestTimerWidget::InitTimer(FName InQuestID, float InTotalLimitSeconds)
{
    // Store the quest identity and time budget.
    CachedQuestID      = InQuestID;
    TotalLimitSeconds  = InTotalLimitSeconds;

    // Snapshot the world clock at the moment the timer starts.
    // All subsequent elapsed-time calculations compare against this baseline.
    // We use GetWorld()->GetTimeSeconds() because VTimeSubsystem does not
    // expose a total-elapsed-real-seconds getter — GetTimeSeconds() is the
    // correct UE5 real-time clock for within-session tracking.
    if (UWorld* World = GetWorld())
    {
        StartTimeSeconds = World->GetTimeSeconds();
    }

    // Reset threshold-fired flags so they re-trigger if InitTimer is called
    // again for a different quest (or a quest with a refreshed limit).
    bWarnFired     = false;
    bCriticalFired = false;

    // Start a repeating timer. TickExpiry() fires every QuestExpiryCheckIntervalSeconds
    // (360 s) to check elapsed time, update the fill bar, and detect expiry.
    // The first tick fires after the first interval, not immediately —
    // Blueprint should call RefreshTimerDisplay() after InitTimer() if it needs
    // an immediate first update.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            ExpiryCheckTimerHandle,
            this,
            &UVGuildQuestTimerWidget::TickExpiry,
            QuestExpiryCheckIntervalSeconds,
            /*bLoop=*/true);
    }
}

void UVGuildQuestTimerWidget::StopTimer()
{
    // Clear the repeating timer without failing the quest.
    // Called when the journal is closed mid-session so callbacks don't fire
    // on a widget the player is no longer looking at.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ExpiryCheckTimerHandle);
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL
// ─────────────────────────────────────────────────────────────────────────────

void UVGuildQuestTimerWidget::TickExpiry()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // Compute how much real time has passed since InitTimer() was called.
    const float Elapsed   = World->GetTimeSeconds() - StartTimeSeconds;
    const float Remaining = FMath::Max(0.f, TotalLimitSeconds - Elapsed);

    // ── Fire OnTimerTick with human-readable time units ─────────────────────

    // Break the remaining seconds into whole days and remaining hours.
    // 86 400 s = 1 day.  3 600 s = 1 hour.
    const int32 DaysRemaining  = FMath::FloorToInt(Remaining / 86400.f);
    const int32 HoursRemaining = FMath::FloorToInt(FMath::Fmod(Remaining, 86400.f) / 3600.f);

    // TimeRemainingPct: fraction of total limit still remaining in [0, 1].
    // Guards against divide-by-zero if TotalLimitSeconds was set to 0.
    const float TimeRemainingPct = (TotalLimitSeconds > 0.f)
        ? FMath::Clamp(Remaining / TotalLimitSeconds, 0.f, 1.f)
        : 0.f;

    OnTimerTick(DaysRemaining, HoursRemaining, TimeRemainingPct);

    // ── Warning threshold checks ─────────────────────────────────────────────

    // Fire once when remaining time drops below the warning threshold.
    // bWarnFired prevents the event from spamming on every subsequent tick.
    if (!bWarnFired && Remaining <= GuildQuestTimerWarnSeconds)
    {
        bWarnFired = true;
        OnWarningThresholdCrossed(GuildQuestTimerWarnSeconds);
    }

    // Fire once when remaining time drops below the critical threshold.
    if (!bCriticalFired && Remaining <= GuildQuestTimerCriticalSeconds)
    {
        bCriticalFired = true;
        OnWarningThresholdCrossed(GuildQuestTimerCriticalSeconds);
    }

    // ── Expiry ───────────────────────────────────────────────────────────────

    if (Remaining <= 0.f)
    {
        // Stop the repeating timer — no further ticks needed.
        World->GetTimerManager().ClearTimer(ExpiryCheckTimerHandle);

        if (CachedQuestMgr && CachedQuestMgr->IsQuestActive(CachedQuestID))
        {
            // Mark the quest as expired via a decision flag so Blueprint and
            // game logic can distinguish a time-limit failure from a normal
            // completion (VQuestManager has no FailQuest — ForceCompleteQuest
            // removes the quest from the active list, and the flag records why).
            // Flag name convention: "{QuestID}_expired" (e.g. "guild_q_wolf_expired").
            FName ExpiryFlag = FName(*(CachedQuestID.ToString() + TEXT("_expired")));
            CachedQuestMgr->SetFlag(ExpiryFlag, 1);

            // Remove from active quests — this triggers OnQuestCompleted on
            // VQuestManager's side, which also notifies the HUD.
            CachedQuestMgr->ForceCompleteQuest(CachedQuestID);
        }

        // Notify Blueprint to play the red flash animation.
        OnQuestExpired(CachedQuestID);
    }
}
