#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VTypes.h"          // EVPlatformType
#include "VPlatformManager.generated.h"

// UE5 Online Subsystem — forward-declare the interface types only.
// Full headers (#include "OnlineSubsystem.h" etc.) are in the .cpp to keep
// compile times fast. VPlatformManager.h is included by subsystem-discovery
// machinery, so every transitive header here costs across the board.


/** Fired when a cloud save write completes (success or failure). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCloudSaveComplete,
    int32, SlotIndex,
    bool,  bSuccess);

/** Fired when a cloud save read completes. Data is empty on failure. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCloudLoadComplete,
    int32,               SlotIndex,
    bool,                bSuccess,
    const TArray<uint8>&, Data);


/**
 * UVPlatformManager
 *
 * UGameInstanceSubsystem wrapping UE5's IOnlineSubsystem for platform services:
 *   • Rich presence — displays current zone and quest to the player's friends list
 *   • Cloud saves   — reads/writes save data via IOnlineUserCloud
 *   • Achievement routing — routes unlocks to PS5 trophies, Xbox achievements,
 *                            or Steam achievements depending on platform
 *
 * All cloud operations are async. Results arrive via delegate broadcasts.
 * VSaveManager calls SaveToCloud() / LoadFromCloud() when cloud sync is enabled.
 *
 * PLATFORM DETECTION
 * ───────────────────
 * GetPlatformType() returns the detected EVPlatformType at runtime.
 * Detection reads IOnlineSubsystem::GetSubsystemName() in Initialize():
 *   "PS5" or "PS4"   → PlayStation
 *   "LIVE"           → Xbox
 *   "Steam"          → PC (with platform service)
 *   "NULL" or null   → PC (no platform service — PIE, standalone editor)
 *   anything else    → Unknown
 *
 * NULL SUBSYSTEM
 * ───────────────
 * IOnlineSubsystem::Get() returns null in PIE when the Online Subsystem plugin
 * is not loaded. Every method in this class null-checks the subsystem and
 * degrades gracefully to a no-op so the game never crashes on desktop.
 *
 * GDD reference: Phase 69 — Platform Hooks
 */
UCLASS()
class VGAME_API UVPlatformManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;


    // ──────────────────────────────────────────────────────────────────
    // PLATFORM DETECTION
    // ──────────────────────────────────────────────────────────────────

    /**
     * Returns the detected platform type (cached on Initialize).
     * Calling this is always instant — no runtime subsystem query.
     */
    UFUNCTION(BlueprintPure, Category = "Platform")
    EVPlatformType GetPlatformType() const;

    /**
     * Returns true if a real platform service (not the NULL subsystem) is available.
     * VSaveManager checks this before attempting cloud save operations.
     * Always false in PIE and on desktop without Steam / GDK / PSN SDK.
     */
    UFUNCTION(BlueprintPure, Category = "Platform")
    bool IsPlatformServiceAvailable() const;


    // ──────────────────────────────────────────────────────────────────
    // RICH PRESENCE
    // ──────────────────────────────────────────────────────────────────

    /**
     * Update the player's platform rich presence string.
     *
     * Formats as: "[ZoneName] — [QuestTitle]" or just "[ZoneName]" if no quest.
     * String is capped at 125 chars + "…" (PS5 Activity Card constraint: 128 chars).
     * No-op on PC (NULL subsystem) or if IPresenceInterface is unavailable.
     *
     * @param ZoneDisplayName  Localised display name of the current zone.
     * @param QuestTitle       Current tracked quest title. Pass FText::GetEmpty()
     *                         to omit the quest from the presence string.
     */
    UFUNCTION(BlueprintCallable, Category = "Platform|Presence")
    void UpdateRichPresence(const FText& ZoneDisplayName, const FText& QuestTitle);


    // ──────────────────────────────────────────────────────────────────
    // CLOUD SAVES
    // ──────────────────────────────────────────────────────────────────

    /**
     * Write raw save bytes to platform cloud storage.
     *
     * The cloud file name is "ValdruunSave_N" where N is SlotIndex.
     * Async — result fires OnCloudSaveComplete when the write completes.
     * If IsPlatformServiceAvailable() is false, fires OnCloudSaveComplete(SlotIndex, false)
     * synchronously and returns without attempting any platform API call.
     *
     * @param SlotIndex  Save slot (0–2 for manual slots; 3 for auto-save).
     * @param Data       Raw save bytes from VSaveManager::SerializeToBytes().
     */
    UFUNCTION(BlueprintCallable, Category = "Platform|CloudSave")
    void SaveToCloud(int32 SlotIndex, const TArray<uint8>& Data);

    /**
     * Read raw save bytes from platform cloud storage.
     *
     * Async — result fires OnCloudLoadComplete with the data on success.
     * If unavailable, fires OnCloudLoadComplete(SlotIndex, false, {}) synchronously.
     *
     * @param SlotIndex  Save slot to read (must match a slot previously written).
     */
    UFUNCTION(BlueprintCallable, Category = "Platform|CloudSave")
    void LoadFromCloud(int32 SlotIndex);


    // ──────────────────────────────────────────────────────────────────
    // ACHIEVEMENTS
    // ──────────────────────────────────────────────────────────────────

    /**
     * Notify the platform achievement system that an achievement was unlocked.
     *
     * Routes to PS5 trophies, Xbox achievements, or Steam achievements based on
     * GetPlatformType(). No-op when platform service is unavailable.
     *
     * VAchievementManager (Phase 21) calls this when it fires OnAchievementUnlocked.
     * The AchievementID must match the platform's achievement/trophy API identifier
     * exactly (case-sensitive on Steam/Xbox).
     *
     * @param AchievementID  Platform-facing achievement identifier (FName).
     */
    UFUNCTION(BlueprintCallable, Category = "Platform|Achievements")
    void UnlockPlatformAchievement(FName AchievementID);


    // ──────────────────────────────────────────────────────────────────
    // DELEGATES
    // ──────────────────────────────────────────────────────────────────

    /** Fires when a cloud save write completes (success or failure). */
    UPROPERTY(BlueprintAssignable, Category = "Platform|CloudSave")
    FOnCloudSaveComplete OnCloudSaveComplete;

    /** Fires when a cloud save read completes. Data is empty on failure. */
    UPROPERTY(BlueprintAssignable, Category = "Platform|CloudSave")
    FOnCloudLoadComplete OnCloudLoadComplete;


private:

    // ── State ──────────────────────────────────────────────────────────

    /** Platform type detected in Initialize(). Cached for instant reads. */
    EVPlatformType CachedPlatformType = EVPlatformType::Unknown;

    /** False when running against the NULL subsystem (PIE, editor, no SDK). */
    bool bPlatformServiceAvailable = false;

    /**
     * Slot index for the in-flight async cloud operation.
     * Set before calling WriteUserFile/ReadUserFile; cleared in completion callbacks.
     * -1 = no operation in flight.
     */
    int32 PendingCloudSlotIndex = -1;

    // ── Private helpers ────────────────────────────────────────────────

    /** Reads IOnlineSubsystem::GetSubsystemName() and sets CachedPlatformType. */
    void DetectPlatformType();

    /**
     * Builds the presence string from zone + quest.
     * Truncates to 125 chars + "…" if longer (PS5 Activity Card max = 128 chars).
     */
    FString FormatPresenceString(const FText& ZoneDisplayName, const FText& QuestTitle) const;

    /**
     * Called by the IOnlineUserCloud async write callback.
     * Broadcasts OnCloudSaveComplete with the result.
     */
    void OnWriteFileComplete(bool bWasSuccessful, const FUniqueNetId& UserId,
                             const FString& FileName);

    /**
     * Called by the IOnlineUserCloud async read callback.
     * Reads file contents from the interface and broadcasts OnCloudLoadComplete.
     */
    void OnReadFileComplete(bool bWasSuccessful, const FUniqueNetId& UserId,
                            const FString& FileName);

    /**
     * Converts a slot index to the canonical cloud file name.
     * Format: "ValdruunSave_N". Returns "ValdruunSave_Invalid" for out-of-range
     * indices and logs a warning so the caller knows the input was bad.
     */
    FString SlotIndexToCloudFilename(int32 SlotIndex) const;
};
