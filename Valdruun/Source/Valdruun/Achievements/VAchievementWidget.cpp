#include "VAchievementWidget.h"
#include "VAchievementManager.h"
#include "VGameConstants.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Blueprint/WidgetBlueprintLibrary.h"

using namespace ValdruunConstants;


// =============================================================================
// WIDGET LIFECYCLE
// =============================================================================

void UVAchievementWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Reset countdown to the full display duration each time the widget is created.
    // The constant lives in VGameConstants.h (Phase 21 addition).
    DismissCountdown = AchievementNotificationDisplaySeconds;
    bRevealComplete  = false;
    bDismissStarted  = false;
    bPauseCountdown  = false;
}

void UVAchievementWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Don't tick the countdown down if:
    //   - We haven't been initialized yet (no achievement data)
    //   - The countdown is paused (e.g. during Secret dissolve animation)
    //   - The dismiss sequence has already started
    if (!CachedAchievementData || bPauseCountdown || bDismissStarted)
    {
        return;
    }

    DismissCountdown -= InDeltaTime;

    if (DismissCountdown <= 0.0f)
    {
        DismissCountdown = 0.0f;
        StartDismiss();
    }
}


// =============================================================================
// INITIALIZATION
// =============================================================================

void UVAchievementWidget::InitializeForAchievement(UVAchievementData* InAchievementData)
{
    if (!InAchievementData)
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementWidget::InitializeForAchievement  -  null DataAsset passed. Widget will not display correctly."));
        return;
    }

    CachedAchievementData = InAchievementData;

    // Secret achievements start with the reveal locked.
    // The countdown is paused until Blueprint calls SetRevealComplete().
    if (CachedAchievementData->bIsSecret)
    {
        bPauseCountdown = true;
        bRevealComplete = false;
    }

    // Fire Blueprint event so the widget can set icon, color, and play the entrance animation.
    OnAchievementDataReady(CachedAchievementData);
}


// =============================================================================
// DISMISS CONTROL
// =============================================================================

void UVAchievementWidget::SetRevealComplete()
{
    // Marks the secret dissolve animation as done.
    // From this point GetDisplayName() returns the real name,
    // and the countdown resumes so the popup auto-dismisses normally.
    bRevealComplete = true;
    bPauseCountdown = false;

    UE_LOG(LogTemp, Verbose, TEXT("VAchievementWidget::SetRevealComplete  -  secret reveal done for '%s'."),
        CachedAchievementData ? *CachedAchievementData->AchievementID.ToString() : TEXT("unknown"));
}

void UVAchievementWidget::ForceDismiss()
{
    // Bypass the countdown entirely  -  called by VAchievementManager on queue clear.
    DismissCountdown = 0.0f;
    StartDismiss();
}

void UVAchievementWidget::NotifyDismissComplete()
{
    // Blueprint calls this after the slide-out animation finishes.
    // Broadcast so VAchievementManager can remove the widget and process the queue.
    OnPopupDismissed.Broadcast();

    // Tell the achievement manager this popup slot is now free.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVAchievementManager* Mgr = GI->GetSubsystem<UVAchievementManager>())
        {
            Mgr->NotifyPopupDismissed();
        }
    }
}


// =============================================================================
// DISPLAY DATA ACCESSORS
// =============================================================================

FText UVAchievementWidget::GetDisplayName() const
{
    if (!CachedAchievementData)
    {
        return FText::GetEmpty();
    }

    // Secret achievements show "???" until the dissolve reveal completes.
    if (CachedAchievementData->bIsSecret && !bRevealComplete)
    {
        return FText::FromString(TEXT("???"));
    }

    return CachedAchievementData->DisplayName;
}

FText UVAchievementWidget::GetDisplayDescription() const
{
    if (!CachedAchievementData)
    {
        return FText::GetEmpty();
    }

    // Hide description until the reveal is complete for secret achievements.
    if (CachedAchievementData->bIsSecret && !bRevealComplete)
    {
        return FText::GetEmpty();
    }

    return CachedAchievementData->Description;
}

UTexture2D* UVAchievementWidget::GetCategoryIcon() const
{
    if (!CachedAchievementData)
    {
        return nullptr;
    }

    // Per-achievement override takes priority.
    if (CachedAchievementData->CategoryIcon)
    {
        return CachedAchievementData->CategoryIcon;
    }

    // Fall back to the category's default icon via VAchievementManager.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVAchievementManager* Mgr = GI->GetSubsystem<UVAchievementManager>())
        {
            UVAchievementCategoryData* CatData = Mgr->GetCategoryData(CachedAchievementData->Category);
            if (CatData)
            {
                return CatData->CategoryIcon;
            }
        }
    }

    return nullptr;
}

float UVAchievementWidget::GetDismissProgress() const
{
    // Returns [0.0, 1.0]  -  fraction of display time elapsed.
    // 0.0 = just appeared, 1.0 = about to dismiss.
    const float TotalTime = AchievementNotificationDisplaySeconds;
    if (TotalTime <= 0.0f)
    {
        return 1.0f;
    }
    return FMath::Clamp(1.0f - (DismissCountdown / TotalTime), 0.0f, 1.0f);
}


// =============================================================================
// INTERNAL
// =============================================================================

void UVAchievementWidget::StartDismiss()
{
    // Guard against multiple calls (countdown could reach 0 while dismiss animation is running).
    if (bDismissStarted)
    {
        return;
    }

    bDismissStarted = true;

    UE_LOG(LogTemp, Verbose, TEXT("VAchievementWidget::StartDismiss  -  firing OnDismissRequested for '%s'."),
        CachedAchievementData ? *CachedAchievementData->AchievementID.ToString() : TEXT("unknown"));

    // Blueprint plays the slide-out animation and calls NotifyDismissComplete when done.
    OnDismissRequested();
}
