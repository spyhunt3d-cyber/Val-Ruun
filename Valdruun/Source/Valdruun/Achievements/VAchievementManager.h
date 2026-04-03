#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VAchievementData.h"
#include "VAchievementCategoryData.h"
#include "VAchievementWidget.h"
#include "VAchievementManager.generated.h"


// Forward declarations — avoid pulling in full headers.
class UVQuestManager;
class UVApprovalSystem;
class UVWaystoneSubsystem;
class UVCinematicManager;
class UVGuildPost;
class UVCityStanding;


// =============================================================================
// DELEGATES
// =============================================================================

/** Fired when any achievement is unlocked. Passes the achievement's DataAsset. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAchievementUnlocked, UVAchievementData*, AchievementData);

/** Fired when the notification popup queue state changes (for UI awareness). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNotificationQueueChanged);


/**
 * UVAchievementManager
 *
 * UGameInstanceSubsystem that owns the entire achievement lifecycle:
 *   1. Tracks which achievements are unlocked (read from / written to save data)
 *   2. Listens to game events via delegates (quest, flag, approval, fast travel)
 *   3. Provides a public Notify API for battle manager, guild, and standing callers
 *   4. Queues notification popups and holds them during cutscenes
 *   5. Fires platform achievement hooks (Steam now; Xbox/PlayStation stubs)
 *
 * UNLOCK TRIGGER TYPES
 * ─────────────────────
 * Achievements are unlocked through one of four trigger types:
 *
 *   Quest completion:   HandleQuestCompleted — binds to VQuestManager::OnQuestCompleted
 *   Decision flag:      HandleDecisionFlagChanged — binds to VQuestManager::OnDecisionFlagChanged
 *   Approval tier:      HandleApprovalTierChanged — binds to VApprovalSystem::OnApprovalTierChanged
 *   Public Notify API:  NotifyXxx() — called explicitly by battle manager, guild, standing
 *
 * Fast travel (TheLongWay) is handled specially: OnFastTravelCompleted sets
 * bFastTravelEverUsed = true and blocks the no-fast-travel achievement permanently.
 *
 * QUEUE MANAGEMENT
 * ─────────────────
 * Popups are queued in PendingNotificationIDs. While bIsCutscenePlaying is true,
 * the queue is held. When the cutscene ends, FlushPendingNotifications() drains it.
 *
 * ACHIEVEMENT DATA LOOKUP
 * ────────────────────────
 * AchievementDataAssets TArray<UVAchievementData*> is editor-assigned on the
 * Blueprint subclass. At Initialize() this is copied into AchievementDataMap
 * (TMap keyed by AchievementID) for O(1) lookups during gameplay.
 *
 * GDD reference:   § 23 — Achievement System (22 achievements)
 * Phase:           21 (Achievement System)
 */
UCLASS()
class VALDRUUN_API UVAchievementManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SUBSYSTEM LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /** Called once by the engine when the GameInstance starts. Builds the data map and binds delegates. */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** Called when the GameInstance is torn down. Unbinds all delegates. */
    virtual void Deinitialize() override;


    // ─────────────────────────────────────────────────────────────────────
    // EDITOR-ASSIGNED DATA (set in Blueprint subclass)
    // ─────────────────────────────────────────────────────────────────────

    /**
     * All 22 achievement DataAssets — DA_Ach_FirstLight through DA_Ach_ValdruunsChosen.
     * Assign these in the Blueprint subclass class defaults.
     * They are indexed into AchievementDataMap at Initialize().
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Data")
    TArray<TObjectPtr<UVAchievementData>> AchievementDataAssets;

    /**
     * All 9 category DataAssets — DA_AchCat_Story through DA_AchCat_Endgame.
     * Assign these in the Blueprint subclass class defaults.
     * The achievement menu widget reads this list to build its filter tabs.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Data")
    TArray<TObjectPtr<UVAchievementCategoryData>> CategoryDataAssets;

    /**
     * The notification popup widget class to spawn when an achievement unlocks.
     * Assign BP_VAchievementWidget in the Blueprint subclass class defaults.
     * Same editor-assigned pattern as VExperienceManager::LevelUpWidgetClass.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Data")
    TSubclassOf<UVAchievementWidget> AchievementWidgetClass;


    // ─────────────────────────────────────────────────────────────────────
    // PUBLIC QUERY API
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Returns true if the given achievement has already been unlocked.
     * Safe to call at any time — checks UnlockedIDs TSet (O(1) lookup).
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements")
    bool IsUnlocked(FName AchievementID) const;

    /**
     * Returns the DataAsset for a given AchievementID, or null if not found.
     * Use this to get display data for the achievement menu.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements")
    UVAchievementData* GetAchievementData(FName AchievementID) const;

    /**
     * Returns all achievements in a given category, sorted by their order
     * in AchievementDataAssets. Used by the achievement menu widget.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements")
    TArray<UVAchievementData*> GetAchievementsInCategory(EVAchievementCategory Category) const;

    /**
     * Returns all unlocked achievement IDs.
     * Used to populate the achievement menu and save data.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements")
    TArray<FName> GetAllUnlockedIDs() const;

    /**
     * Returns how many achievements have been unlocked out of AchievementTotalCount (22).
     * Shown in the achievement menu header.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements")
    int32 GetUnlockedCount() const;

    /**
     * Returns the CategoryData asset for a given EVAchievementCategory enum value.
     * Used by the achievement menu and widget to get tab icons and colors.
     * Returns null if the category asset is not assigned in the editor.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements")
    UVAchievementCategoryData* GetCategoryData(EVAchievementCategory Category) const;


    // ─────────────────────────────────────────────────────────────────────
    // PUBLIC NOTIFY API — called by battle manager, guild, standing systems
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called by the battle manager when a named combat condition is met.
     * Handles: Notify_MercyBreak, Notify_VorynsBlindSpot, Notify_TheSeven
     * Pass the exact ConditionID string that matches UnlockCondition on the DataAsset.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements|Notify")
    void NotifyCombatConditionMet(FName ConditionID);

    /**
     * Called by VCompanionManager when a companion is recruited.
     * Handles: Notify_AllCompanionsRecruited (FullHouse), Notify_KethRecruited (AKitNamedKeth).
     * Pass the CompanionID of the newly recruited companion.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements|Notify")
    void NotifyCompanionRecruited(FName CompanionID);

    /**
     * Called by VGuildPost when the player's Unveiled Network rank changes.
     * Handles: Notify_GuildRank5 (FullyUnveiled), Notify_GuildRevered (Revered).
     * Pass the new rank value (0–5).
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements|Notify")
    void NotifyGuildRankChanged(int32 NewRank);

    /**
     * Called by VCityStanding when any city's standing tier changes.
     * Handles: Notify_CitizenOfTheWorld (all cities at tier 3+),
     *          Notify_FettlewicksFavorite (Firstaria at tier 5).
     * Pass the CityID and new standing level.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements|Notify")
    void NotifyCityStandingChanged(FName CityID, int32 NewStandingLevel);

    /**
     * Called by VGameFlowManager when the credits complete (NG+ entry point).
     * Handles: Notify_NewGamePlus (ValdruunsChosen).
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements|Notify")
    void NotifyNewGamePlusStarted();

    /**
     * Called by VCinematicManager when a cutscene begins.
     * While a cutscene is active, notification popups are queued and held.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements|Cutscene")
    void NotifyCutsceneStarted();

    /**
     * Called by VCinematicManager when a cutscene ends.
     * Flushes any queued notification popups that were held.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements|Cutscene")
    void NotifyCutsceneEnded();

    /**
     * Called by VAchievementWidget when a popup has fully dismissed.
     * Shows the next queued notification, or clears the active widget.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements")
    void NotifyPopupDismissed();


    // ─────────────────────────────────────────────────────────────────────
    // SAVE INTEGRATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Copies the current UnlockedIDs set into the save game's UnlockedAchievementIDs array.
     * Called by VSaveManager::CollectSaveData() before every save operation.
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements|Save")
    void SaveToSaveGame(class UVValdruunSaveGame* SaveGame) const;

    /**
     * Loads achievement state from a save game after a load operation.
     * Populates UnlockedIDs from the save game's UnlockedAchievementIDs array.
     * Does NOT re-fire notifications — achievements were already earned.
     * Called by VSaveManager::DistributeLoadedData().
     */
    UFUNCTION(BlueprintCallable, Category = "Achievements|Save")
    void LoadFromSaveGame(const class UVValdruunSaveGame* SaveGame);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /** Broadcasts whenever an achievement is newly unlocked. */
    UPROPERTY(BlueprintAssignable, Category = "Achievements|Delegates")
    FOnAchievementUnlocked OnAchievementUnlocked;

    /** Broadcasts when the notification queue changes (queued/shown/cleared). */
    UPROPERTY(BlueprintAssignable, Category = "Achievements|Delegates")
    FOnNotificationQueueChanged OnNotificationQueueChanged;


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL STATE
    // ─────────────────────────────────────────────────────────────────────

    /** Fast O(1) lookup map built from AchievementDataAssets at Initialize(). */
    TMap<FName, TObjectPtr<UVAchievementData>> AchievementDataMap;

    /** Set of AchievementIDs that have been unlocked. Persisted in save data. */
    TSet<FName> UnlockedIDs;

    /**
     * Queue of achievement IDs waiting for their popup to be shown.
     * Drained by ProcessNextPendingNotification() in FIFO order.
     * Held completely while bIsCutscenePlaying is true.
     */
    TArray<FName> PendingNotificationQueue;

    /** True while a cutscene is playing — holds popup queue. */
    bool bIsCutscenePlaying = false;

    /** True while a notification popup widget is on screen. */
    bool bIsShowingNotification = false;

    /** The currently displayed popup widget. Null when nothing is showing. */
    UPROPERTY()
    TObjectPtr<UVAchievementWidget> ActivePopupWidget;

    /**
     * True once the player has ever used fast travel.
     * TheLongWay (no fast travel) achievement is blocked permanently once this is set.
     * Persisted implicitly: if TheLongWay is not in UnlockedIDs at game end,
     * and bFastTravelEverUsed is false, we grant it at the TrueEnding/finale check.
     */
    bool bFastTravelEverUsed = false;

    /** Tracks whether all 8 companions have been recruited (FullHouse). */
    TSet<FName> RecruitedCompanionIDs;

    /**
     * Tracks the highest city standing level per city (CitizenOfTheWorld).
     * Keyed by CityID (same FNames as VCityIDs namespace).
     */
    TMap<FName, int32> CityStandingCache;


    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL UNLOCK LOGIC
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Core unlock path. Checks if already unlocked, marks it, fires the delegate,
     * queues or immediately shows the popup, and calls TryUnlockPlatformAchievement.
     * All other unlock methods funnel through here.
     */
    void UnlockAchievement(FName AchievementID);

    /**
     * Adds the achievement ID to PendingNotificationQueue and fires
     * OnNotificationQueueChanged. If nothing is currently showing and
     * no cutscene is playing, immediately calls ProcessNextPendingNotification.
     */
    void EnqueueNotification(FName AchievementID);

    /**
     * Pops the front of PendingNotificationQueue and creates a VAchievementWidget
     * popup at ZOrder AchievementWidgetZOrder (20). Calls InitializeForAchievement
     * on the widget. Sets bIsShowingNotification = true.
     * No-op if the queue is empty or bIsCutscenePlaying is true.
     */
    void ProcessNextPendingNotification();

    /**
     * Drains PendingNotificationQueue after a cutscene ends.
     * Calls ProcessNextPendingNotification() to start the first queued popup.
     * Subsequent ones are chained via NotifyPopupDismissed().
     */
    void FlushPendingNotifications();

    /**
     * Fires the platform-specific achievement unlock hook.
     * Steam:        Uses Online Subsystem (see implementation for stub detail).
     * Xbox:         TODO — requires GDK Online Services.
     * PlayStation:  TODO — requires PSN Trophy Service.
     * Never crashes if the subsystem is unavailable — logs a warning instead.
     */
    void TryUnlockPlatformAchievement(FName AchievementID);


    // ─────────────────────────────────────────────────────────────────────
    // DELEGATE HANDLERS — bound in Initialize()
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Bound to VQuestManager::OnQuestCompleted.
     * Checks for achievements whose UnlockCondition matches "Quest_<QuestID>".
     * Handles: FirstLight, TheUnveiled (story), NoShieldRequired (challenge),
     *          TrueEnding, TheTrueWeave (endgame).
     */
    UFUNCTION()
    void HandleQuestCompleted(FName QuestID);

    /**
     * Bound to VQuestManager::OnDecisionFlagChanged.
     * Checks for achievements whose UnlockCondition matches "Flag_<FlagName>_<Value>".
     * Handles: CleanHands, TheHardWay (choice achievements).
     */
    UFUNCTION()
    void HandleDecisionFlagChanged(FName FlagName, int32 NewValue);

    /**
     * Bound to VApprovalSystem::OnApprovalTierChanged.
     * Checks for achievements whose UnlockCondition matches "Approval_<Who>_<Tier>".
     * Handles: Trusted (any companion reaches Trusted), Family (any companion reaches Bond),
     *          implicitly checks all 8 companions for Revered if at Bond tier.
     */
    UFUNCTION()
    void HandleApprovalTierChanged(FName CompanionID, EVApprovalTier OldTier, EVApprovalTier NewTier);

    /**
     * Bound to VWaystoneSubsystem::OnFastTravelCompleted.
     * Sets bFastTravelEverUsed = true. TheLongWay is never unlocked after this.
     */
    UFUNCTION()
    void HandleFastTravelCompleted(FName BeaconID);

    /**
     * Bound to VWaystoneSubsystem::OnBeaconUnlocked.
     * Counts discovered beacons for MemoryKeeper (all Ley Beacons found).
     * Handles: ResonanceScholar (all Resonance Discs — tracked via quest flags),
     *          MemoryKeeper (all Ley Beacons unlocked).
     */
    UFUNCTION()
    void HandleBeaconUnlocked(FName BeaconID);


    // ─────────────────────────────────────────────────────────────────────
    // HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Checks whether all cities in VCityIDs have standing level >= RequiredLevel.
     * Used by CitizenOfTheWorld (all cities tier 3+).
     * Reads CityStandingCache — always up to date via NotifyCityStandingChanged.
     */
    bool AllCitiesAtStanding(int32 RequiredLevel) const;

    /**
     * Checks whether all 8 known companions (VCompanionIDs namespace) are in RecruitedCompanionIDs.
     * Used by FullHouse.
     */
    bool AllCompanionsRecruited() const;

    /**
     * Checks whether all 8 companions have reached at least Trusted tier.
     * Reads VApprovalSystem. Used by the Revered achievement.
     */
    bool AllCompanionsAtLeastTrusted() const;

    /**
     * Checks how many Ley Beacons have been unlocked by reading VWaystoneSubsystem.
     * Used by MemoryKeeper. The total beacon count is a GDD constant (Phase 38 TODO).
     * For now checks if all currently registered beacons are unlocked.
     */
    bool AllBeaconsUnlocked() const;

    /**
     * Builds the AchievementDataMap from AchievementDataAssets at Initialize().
     * Logs a warning for any asset with a duplicate or empty AchievementID.
     */
    void BuildDataMap();
};
