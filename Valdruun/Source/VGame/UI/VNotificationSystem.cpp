#include "VNotificationSystem.h"
#include "VGameConstants.h"     // NotificationAutoDismissSeconds, NotificationQueueMaxSize
#include "TimerManager.h"
#include "Engine/World.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVNotificationSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Start with a clean slate — no notifications, no suppression.
    NotificationQueue.Reset();
    bShowingNotification = false;
    CutsceneCount        = 0;
}

void UVNotificationSystem::Deinitialize()
{
    // Clear the timer so no callbacks fire after the subsystem is destroyed.
    UWorld* World = GetWorld();
    if (World)
    {
        World->GetTimerManager().ClearTimer(AutoDismissHandle);
    }

    Super::Deinitialize();
}


// =============================================================================
// QUEUING NOTIFICATIONS
// =============================================================================

void UVNotificationSystem::QueueNotification(EVNotificationType Type, const FText& Text)
{
    // If the queue is full, discard the oldest pending entry (index 0 = next to show).
    // We protect index 0 only if we are currently showing it — the queue does not
    // include the active notification, so simply evict index 0.
    if (NotificationQueue.Num() >= ValdruunConstants::NotificationQueueMaxSize)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VNotificationSystem::QueueNotification — queue full (%d/%d). "
                    "Discarding oldest pending notification."),
               NotificationQueue.Num(),
               ValdruunConstants::NotificationQueueMaxSize);
        NotificationQueue.RemoveAt(0);
    }

    // Build the entry and push it to the back of the queue.
    FVNotificationEntry Entry;
    Entry.Type             = Type;
    Entry.NotificationText = Text;
    NotificationQueue.Add(Entry);

    // If no toast is currently showing and we are not in a cutscene,
    // pop and display immediately — no wait necessary.
    if (!bShowingNotification && CutsceneCount == 0)
    {
        ShowNextNotification();
    }
}

void UVNotificationSystem::QueueNotificationString(
    EVNotificationType Type, const FString& TextString)
{
    // Wrap the string and delegate to the primary overload.
    QueueNotification(Type, FText::FromString(TextString));
}


// =============================================================================
// CUTSCENE GATE
// =============================================================================

void UVNotificationSystem::BeginCutscene()
{
    // Increment the reference count — display suppresses when count > 0.
    ++CutsceneCount;
}

void UVNotificationSystem::EndCutscene()
{
    if (CutsceneCount <= 0)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VNotificationSystem::EndCutscene — called more times than BeginCutscene. "
                    "CutsceneCount already at 0. Ignoring."));
        return;
    }

    --CutsceneCount;

    // If all cutscenes ended and the queue is non-empty and nothing is showing,
    // resume display immediately.
    if (CutsceneCount == 0 && !bShowingNotification && NotificationQueue.Num() > 0)
    {
        ShowNextNotification();
    }
}

bool UVNotificationSystem::IsCutsceneActive() const
{
    return CutsceneCount > 0;
}


// =============================================================================
// DISMISS CONTROL
// =============================================================================

void UVNotificationSystem::DismissCurrentNotification()
{
    if (!bShowingNotification)
    {
        return;     // No-op — nothing to dismiss.
    }

    bShowingNotification = false;

    // Cancel the auto-dismiss timer in case this was called manually early.
    UWorld* World = GetWorld();
    if (World)
    {
        World->GetTimerManager().ClearTimer(AutoDismissHandle);
    }

    // Show the next entry, or broadcast empty if the queue is now drained.
    if (NotificationQueue.Num() > 0 && CutsceneCount == 0)
    {
        ShowNextNotification();
    }
    else if (NotificationQueue.Num() == 0)
    {
        OnNotificationQueueEmpty.Broadcast();
    }
}

bool UVNotificationSystem::IsShowingNotification() const
{
    return bShowingNotification;
}

const FVNotificationEntry& UVNotificationSystem::GetCurrentNotification() const
{
    // Only valid when bShowingNotification is true — callers should check first.
    return CurrentNotification;
}

int32 UVNotificationSystem::GetQueuedCount() const
{
    return NotificationQueue.Num();
}


// =============================================================================
// INTERNAL
// =============================================================================

void UVNotificationSystem::ShowNextNotification()
{
    if (NotificationQueue.Num() == 0 || CutsceneCount > 0)
    {
        return;
    }

    // Pop the front entry from the queue.
    CurrentNotification = NotificationQueue[0];
    NotificationQueue.RemoveAt(0);
    bShowingNotification = true;

    // Notify the HUD widget to display and animate the toast.
    OnNotificationShown.Broadcast(CurrentNotification);

    // Start the auto-dismiss countdown.
    UWorld* World = GetWorld();
    if (World)
    {
        World->GetTimerManager().SetTimer(
            AutoDismissHandle,
            this,
            &UVNotificationSystem::OnAutoDismissTimer,
            ValdruunConstants::NotificationAutoDismissSeconds,
            /*bLoop*/ false);
    }
}

void UVNotificationSystem::OnAutoDismissTimer()
{
    // Timer fired — dismiss the current notification and advance the queue.
    DismissCurrentNotification();
}
