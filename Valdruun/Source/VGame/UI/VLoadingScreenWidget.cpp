#include "VLoadingScreenWidget.h"

#include "World/VKingdomDisplayData.h"
#include "VGameConstants.h"
#include "Internationalization/Text.h"


// =============================================================================
// GAMEPLAY TIPS POOL
// =============================================================================

// Static tip pool — one per translation unit so the strings are defined once.
// Tips cycle in order; 15 entries means roughly one full rotation on a slow drive.
const TArray<FText>& UVLoadingScreenWidget::GetTipPool()
{
    static const TArray<FText> TipPool =
    {
        NSLOCTEXT("LoadingTips", "Tip01",  "Breaking all of an enemy's Null Shields staggers them for an extra turn."),
        NSLOCTEXT("LoadingTips", "Tip02",  "Benched companions still earn 50% of battle XP — rotate your roster freely."),
        NSLOCTEXT("LoadingTips", "Tip03",  "Inn rest restores Waystone fast travel charges."),
        NSLOCTEXT("LoadingTips", "Tip04",  "The Voidtracker's Null Scent can detect hidden Veilbound enemies."),
        NSLOCTEXT("LoadingTips", "Tip05",  "Difficulty can be changed at any inn, any time — no penalty."),
        NSLOCTEXT("LoadingTips", "Tip06",  "Some campfire scenes only trigger with specific party pairs."),
        NSLOCTEXT("LoadingTips", "Tip07",  "Resonance Discs pulse near Null Anchors — follow the glow."),
        NSLOCTEXT("LoadingTips", "Tip08",  "Tidesoul characters move freely underwater."),
        NSLOCTEXT("LoadingTips", "Tip09",  "Companion approval is invisible — watch behavior, not numbers."),
        NSLOCTEXT("LoadingTips", "Tip10",  "The Woven Faith temples accept gold donations."),
        NSLOCTEXT("LoadingTips", "Tip11",  "Fettlewick appears between chapters in different cities — seek him out."),
        NSLOCTEXT("LoadingTips", "Tip12",  "Hunter's Mark reveals enemy planned actions on the turn queue."),
        NSLOCTEXT("LoadingTips", "Tip13",  "Forbidden Techniques cost all your MP — use them wisely."),
        NSLOCTEXT("LoadingTips", "Tip14",  "The Break system is the most efficient path through boss fights."),
        NSLOCTEXT("LoadingTips", "Tip15",  "Keth can track Riftborn signs other companions miss."),
    };
    return TipPool;
}


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVLoadingScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Advance the minimum display timer.
    ElapsedTime += InDeltaTime;

    // Check whether the minimum display time has elapsed.
    if (!bMinTimeElapsed && ElapsedTime >= ValdruunConstants::LoadingScreenMinDisplaySeconds)
    {
        bMinTimeElapsed = true;
        CheckReadyToClose();
    }

    // Advance the tip rotation timer. Rotate when the interval expires.
    TipTimer += InDeltaTime;
    if (TipTimer >= ValdruunConstants::LoadingScreenTipIntervalSeconds)
    {
        AdvanceTip();
    }
}


// =============================================================================
// CONTROL
// =============================================================================

void UVLoadingScreenWidget::BeginLoad(FText InZoneName, UVKingdomDisplayData* InKingdomData)
{
    // Store display data so Blueprint can query it via getters.
    CachedZoneName   = InZoneName;
    CachedKingdomData = InKingdomData;

    // Reset all state so the widget can be safely reused across multiple loads.
    bLoadComplete    = false;
    bMinTimeElapsed  = false;
    bReadyEventFired = false;
    ElapsedTime      = 0.0f;
    TipTimer         = 0.0f;

    // Start on a random tip so each load screen feels fresh.
    const TArray<FText>& Pool = GetTipPool();
    if (Pool.Num() > 0)
    {
        // Pick a pseudo-random starting tip based on zone name hash to keep it
        // deterministic per destination while still varying across the game.
        ActiveTipIndex = FMath::Abs(GetTypeHash(InZoneName.ToString())) % Pool.Num();
    }
}

void UVLoadingScreenWidget::NotifyLoadComplete()
{
    if (bLoadComplete)
    {
        // Guard against double-calls (e.g. called by Blueprint AND by a delegate).
        UE_LOG(LogTemp, VeryVerbose,
               TEXT("VLoadingScreenWidget: NotifyLoadComplete called but load was already flagged complete."));
        return;
    }

    bLoadComplete = true;

    UE_LOG(LogTemp, Log,
           TEXT("VLoadingScreenWidget: Load complete. Min time elapsed: %s. Elapsed: %.2fs."),
           bMinTimeElapsed ? TEXT("true") : TEXT("false"),
           ElapsedTime);

    // If the minimum time has already elapsed, fire the ready event immediately.
    CheckReadyToClose();
}


// =============================================================================
// QUERIES
// =============================================================================

FText UVLoadingScreenWidget::GetCurrentTip() const
{
    const TArray<FText>& Pool = GetTipPool();
    if (Pool.IsEmpty())
    {
        return FText::GetEmpty();
    }

    // Clamp defensively — ActiveTipIndex should never be out of range but
    // the pool size could theoretically change during development.
    const int32 SafeIndex = FMath::Clamp(ActiveTipIndex, 0, Pool.Num() - 1);
    return Pool[SafeIndex];
}

float UVLoadingScreenWidget::GetLoadProgressNormalized() const
{
    // Once both conditions are met the bar shows as full.
    if (bLoadComplete && bMinTimeElapsed)
    {
        return 1.0f;
    }

    // While loading: fill the bar proportionally to time elapsed vs. minimum seconds,
    // capped at 0.9f so the bar never "fills" before we're actually ready.
    // This gives the player feedback that something is happening without lying about completion.
    const float TimeRatio = FMath::Clamp(
        ElapsedTime / ValdruunConstants::LoadingScreenMinDisplaySeconds,
        0.0f, 0.9f);

    return TimeRatio;
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

void UVLoadingScreenWidget::AdvanceTip()
{
    const TArray<FText>& Pool = GetTipPool();
    if (Pool.IsEmpty())
    {
        return;
    }

    // Wrap around to the start when we reach the end of the pool.
    ActiveTipIndex = (ActiveTipIndex + 1) % Pool.Num();

    // Reset the rotation timer for the next cycle.
    TipTimer = 0.0f;

    // Notify Blueprint so it can animate a tip fade-in transition.
    OnTipChanged(Pool[ActiveTipIndex]);
}

void UVLoadingScreenWidget::CheckReadyToClose()
{
    // Only fire once — guard against being called from both the load complete
    // path and the timer path on the same frame.
    if (bReadyEventFired)
    {
        return;
    }

    if (bLoadComplete && bMinTimeElapsed)
    {
        bReadyEventFired = true;

        UE_LOG(LogTemp, Log,
               TEXT("VLoadingScreenWidget: Both conditions met — firing OnLoadReadyToClose."));

        OnLoadReadyToClose();
    }
}
