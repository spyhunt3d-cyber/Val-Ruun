#include "VChainReactionWidget.h"

#include "VGameConstants.h"


// =============================================================================
// WIDGET LIFECYCLE
// =============================================================================

void UVChainReactionWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Set the display duration from the shared constant so the Blueprint
    // countdown bar knows the total time without a magic number.
    NotificationDuration = ValdruunConstants::ChainReactionNotificationSeconds;

    // Start in an idle state  -  no chain is showing yet.
    bChainActive      = false;
    DismissCountdown  = 0.0f;
    CurrentChainData  = nullptr;
    PendingChains.Empty();
}

void UVChainReactionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Only count down while a chain notification is actively displaying.
    // Between chains (during exit animation) bChainActive is false so we pause.
    if (!bChainActive)
    {
        return;
    }

    DismissCountdown -= InDeltaTime;

    if (DismissCountdown <= 0.0f)
    {
        // Timer expired  -  tell Blueprint to play its exit animation.
        // Blueprint MUST call DismissAndShowNext() when the animation ends.
        // We set bChainActive = false here so NativeTick stops counting,
        // but CurrentChainData remains valid until DismissAndShowNext clears it.
        bChainActive = false;
        OnAutoDismiss();
    }
}


// =============================================================================
// PUBLIC API
// =============================================================================

void UVChainReactionWidget::ShowChain(UVChainReactionData* ChainData)
{
    if (!ChainData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVChainReactionWidget::ShowChain  -  Called with null ChainData. Ignoring."));
        return;
    }

    if (bChainActive)
    {
        // A chain is already on screen  -  queue this one.
        // DismissAndShowNext() will dequeue and display it automatically.
        PendingChains.Add(ChainData);

        UE_LOG(LogTemp, Verbose,
            TEXT("UVChainReactionWidget::ShowChain  -  Chain '%s' queued (%d pending)."),
            *ChainData->ChainID.ToString(),
            PendingChains.Num());
    }
    else
    {
        // Nothing is showing  -  display immediately.
        DisplayChain(ChainData);
    }
}

void UVChainReactionWidget::DismissAndShowNext()
{
    // Clear the chain that just finished displaying.
    CurrentChainData = nullptr;
    bChainActive     = false;
    DismissCountdown = 0.0f;

    if (PendingChains.Num() > 0)
    {
        // Pop the oldest queued chain and display it now.
        UVChainReactionData* Next = PendingChains[0];
        PendingChains.RemoveAt(0);

        if (Next)
        {
            DisplayChain(Next);
        }
        else
        {
            // Null entry in the queue  -  skip it and try the next one.
            UE_LOG(LogTemp, Warning,
                TEXT("UVChainReactionWidget::DismissAndShowNext  -  Null entry in PendingChains. Skipping."));
            DismissAndShowNext();
        }
    }
    else
    {
        // Queue is empty  -  notify Blueprint to hide or remove the widget.
        OnAllChainsDismissed();

        UE_LOG(LogTemp, Verbose,
            TEXT("UVChainReactionWidget::DismissAndShowNext  -  Queue empty. Widget idle."));
    }
}

float UVChainReactionWidget::GetDismissProgress() const
{
    // Returns 0.0 at the start of the display window and 1.0 just before auto-dismiss.
    // Blueprint drives the countdown progress bar Percent with this each tick.
    if (!bChainActive || NotificationDuration <= 0.0f)
    {
        return 0.0f;
    }

    // Normalize remaining time: (duration - countdown) / duration
    // As DismissCountdown counts down from NotificationDuration to 0,
    // this value marches from 0.0 (just appeared) to 1.0 (about to dismiss).
    const float Elapsed = NotificationDuration - DismissCountdown;
    return FMath::Clamp(Elapsed / NotificationDuration, 0.0f, 1.0f);
}

int32 UVChainReactionWidget::GetPendingChainCount() const
{
    return PendingChains.Num();
}

UVChainReactionData* UVChainReactionWidget::GetCurrentChainData() const
{
    return CurrentChainData;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

void UVChainReactionWidget::DisplayChain(UVChainReactionData* ChainData)
{
    // Store the data asset so Blueprint queries (GetCurrentChainData) work during display.
    CurrentChainData = ChainData;

    // Reset the countdown to the full notification window.
    DismissCountdown = NotificationDuration;

    // Mark as active so NativeTick begins counting down.
    bChainActive = true;

    // Fire the Blueprint event so the Widget can populate all visual elements
    // (element icons, chain name, background color) and play its entrance animation.
    OnChainDataReady(ChainData);

    UE_LOG(LogTemp, Verbose,
        TEXT("UVChainReactionWidget::DisplayChain  -  Displaying chain '%s' for %.1fs."),
        *ChainData->ChainID.ToString(),
        NotificationDuration);
}
