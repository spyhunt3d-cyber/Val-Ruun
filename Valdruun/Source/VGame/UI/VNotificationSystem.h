#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VNotificationSystem.generated.h"

/**
 * EVNotificationType
 *
 * Identifies the kind of event a notification toast represents.
 * Blueprint switches on this to choose the correct icon texture.
 * All notification types must be paired with an icon in the
 * VNotificationIconLibrary data asset (assigned in BP_VNotificationSystem).
 */
UENUM(BlueprintType)
enum class EVNotificationType : uint8
{
    /** An achievement was unlocked (e.g., "Unveiled: True Ender"). */
    AchievementUnlocked     UMETA(DisplayName = "Achievement Unlocked"),

    /** One or more items were added to the inventory (loot, quest reward, purchase). */
    ItemReceived            UMETA(DisplayName = "Item Received"),

    /**
     * The protagonist's standing with a city changed (guild rank, quest outcome).
     * NotificationText includes the city name and direction (+ or −).
     */
    CityStandingChanged     UMETA(DisplayName = "City Standing Changed"),

    /** The player's Unveiled Rank with the Guild advanced to the next tier. */
    UnveiledRankAdvanced    UMETA(DisplayName = "Unveiled Rank Advanced"),

    /**
     * A Memory Stone echoline was found in the world.
     * Memory Stones reveal fragments of the world's past Null Hush events.
     */
    MemoryStoneFound        UMETA(DisplayName = "Memory Stone Found"),

    /**
     * A new campfire scene with a companion is available (minimum approval met).
     * Cue: "Rest at an inn to continue [CompanionName]'s story."
     */
    CampfireSceneAvailable  UMETA(DisplayName = "Campfire Scene Available"),

    /**
     * A companion's personal quest has unlocked (approval + chapter threshold met).
     * Cue: "[CompanionName]'s personal quest is now available."
     */
    PersonalQuestUnlocked   UMETA(DisplayName = "Personal Quest Unlocked"),
};


/**
 * FVNotificationEntry
 *
 * One entry in the notification queue.
 * All fields are populated by VNotificationSystem::QueueNotification()
 * and read by the HUD widget when it is this entry's turn to display.
 */
USTRUCT(BlueprintType)
struct FVNotificationEntry
{
    GENERATED_BODY()

    /**
     * What kind of event this notification represents.
     * Blueprint uses this to look up the icon texture from the icon library.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Notification")
    EVNotificationType Type = EVNotificationType::ItemReceived;

    /**
     * Short one-line message shown beside the icon.
     * Kept under 60 characters so it fits on one line at any resolution.
     * Example: "Found: Echo Shard ×3" or "+City Standing: Korratheum"
     */
    UPROPERTY(BlueprintReadOnly, Category = "Notification")
    FText NotificationText;
};


// Broadcast when a notification becomes the active toast (it is now showing).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnNotificationShown,
    const FVNotificationEntry&, Entry);

// Broadcast when the active toast auto-dismisses and the queue is now empty.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FVOnNotificationQueueEmpty);


/**
 * UVNotificationSystem
 *
 * A UGameInstanceSubsystem that owns the notification toast queue.
 *
 * BEHAVIOR
 * ─────────
 * • Notifications are added to a FIFO queue via QueueNotification().
 * • If no toast is currently showing, the next entry is displayed immediately.
 * • Each toast auto-dismisses after NotificationAutoDismissSeconds (4.0s).
 * • While a cutscene is active (bCutsceneActive = true), new notifications
 *   are queued but none are displayed. The queue drains after the cutscene ends.
 * • If the queue exceeds NotificationQueueMaxSize (12), the oldest entry is
 *   discarded to prevent unbounded growth.
 *
 * HUD INTEGRATION
 * ───────────────
 * The HUD widget binds OnNotificationShown and displays/animates the toast.
 * It calls DismissCurrentNotification() when its own dismiss animation ends
 * (or relies on the auto-dismiss timer if no animation is used).
 *
 * GDD reference: § 3.1 — UI Feedback Layer
 * Phase 55
 */
UCLASS()
class VGAME_API UVNotificationSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /** Clears the queue and resets all state. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Clears the dismiss timer and delegate bindings. */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // QUEUING NOTIFICATIONS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Add a notification to the display queue.
     * If no toast is currently showing and cutscenes are inactive, the new
     * entry displays immediately. Otherwise it waits in the queue.
     *
     * If the queue is full (NotificationQueueMaxSize), the oldest queued entry
     * (not the current one showing) is discarded with a log warning.
     *
     * @param Type  The notification category (drives icon selection in Blueprint).
     * @param Text  Short description text (keep under 60 characters).
     */
    UFUNCTION(BlueprintCallable, Category = "Notifications")
    void QueueNotification(EVNotificationType Type, const FText& Text);

    /**
     * Convenience overload that formats the text string before queuing.
     * Useful when the caller holds a FString rather than an FText.
     *
     * @param Type       Notification category.
     * @param TextString Plain string to display (wrapped into FText::FromString).
     */
    UFUNCTION(BlueprintCallable, Category = "Notifications")
    void QueueNotificationString(EVNotificationType Type, const FString& TextString);


    // ─────────────────────────────────────────────────────────────────────
    // CUTSCENE GATE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Signal that a cutscene has started — suppress notification display.
     * All queued and new notifications are held until EndCutscene() is called.
     * Safe to call multiple times (reference-counted like VTimeSubsystem::PauseTime).
     */
    UFUNCTION(BlueprintCallable, Category = "Notifications")
    void BeginCutscene();

    /**
     * Signal that a cutscene has ended — resume notification display.
     * If the queue is non-empty, the next entry begins showing immediately.
     * Decrements the cutscene reference count; display only resumes when count = 0.
     */
    UFUNCTION(BlueprintCallable, Category = "Notifications")
    void EndCutscene();

    /** Returns true if at least one cutscene is currently suppressing display. */
    UFUNCTION(BlueprintPure, Category = "Notifications")
    bool IsCutsceneActive() const;


    // ─────────────────────────────────────────────────────────────────────
    // DISMISS CONTROL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Dismiss the currently showing toast and show the next queued entry.
     * Called by the HUD widget's dismiss animation completion callback,
     * or automatically by the internal dismiss timer after 4 seconds.
     * Safe to call when no toast is showing — it is a no-op.
     */
    UFUNCTION(BlueprintCallable, Category = "Notifications")
    void DismissCurrentNotification();

    /**
     * Returns true if a notification is currently being displayed.
     * The HUD widget uses this to know whether it should show its toast container.
     */
    UFUNCTION(BlueprintPure, Category = "Notifications")
    bool IsShowingNotification() const;

    /**
     * Returns the notification entry currently being shown.
     * Only valid when IsShowingNotification() returns true.
     */
    UFUNCTION(BlueprintPure, Category = "Notifications")
    const FVNotificationEntry& GetCurrentNotification() const;

    /**
     * Returns how many notifications are waiting in the queue
     * (not including the currently visible one, if any).
     */
    UFUNCTION(BlueprintPure, Category = "Notifications")
    int32 GetQueuedCount() const;


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Broadcast when a new toast begins showing.
     * The HUD widget binds this to populate and animate the toast container.
     */
    UPROPERTY(BlueprintAssignable, Category = "Notifications")
    FVOnNotificationShown OnNotificationShown;

    /**
     * Broadcast when the last notification is dismissed and the queue is empty.
     * The HUD widget binds this to hide the toast container entirely.
     */
    UPROPERTY(BlueprintAssignable, Category = "Notifications")
    FVOnNotificationQueueEmpty OnNotificationQueueEmpty;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Show the next entry from the queue. Sets bShowingNotification, broadcasts
     * OnNotificationShown, and starts the auto-dismiss timer.
     * No-op if the queue is empty or a cutscene is active.
     */
    void ShowNextNotification();

    /**
     * Auto-dismiss timer callback. Fires NotificationAutoDismissSeconds after
     * the current toast starts showing. Calls DismissCurrentNotification().
     */
    UFUNCTION()
    void OnAutoDismissTimer();

    // ─────────────────────────────────────────────────────────────────────
    // STATE
    // ─────────────────────────────────────────────────────────────────────

    /** FIFO queue of pending notifications. Index 0 = next to show. */
    TArray<FVNotificationEntry> NotificationQueue;

    /** The notification currently being shown. Only valid when bShowingNotification. */
    FVNotificationEntry CurrentNotification;

    /** True while a toast is on screen. */
    bool bShowingNotification = false;

    /**
     * Reference count for cutscene suppression.
     * Notifications only show when this is 0.
     * Incremented by BeginCutscene(), decremented by EndCutscene().
     */
    int32 CutsceneCount = 0;

    /** Timer handle for the auto-dismiss countdown. */
    FTimerHandle AutoDismissHandle;
};
