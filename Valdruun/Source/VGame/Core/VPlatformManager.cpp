#include "VPlatformManager.h"

// Online Subsystem headers are included only here — NOT in VPlatformManager.h.
// These pull in large dependency chains; keeping them in the .cpp means only
// this translation unit pays the cost, not every file that includes the header.
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "Interfaces/OnlinePresenceInterface.h"
#include "Interfaces/OnlineUserCloudInterface.h"
#include "Interfaces/OnlineAchievementsInterface.h"
#include "OnlineIdentityInterface.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVPlatformManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    PendingCloudSlotIndex = -1;
    bPlatformServiceAvailable = false;
    CachedPlatformType = EVPlatformType::Unknown;

    DetectPlatformType();

    UE_LOG(LogTemp, Log,
        TEXT("UVPlatformManager: Initialized. Platform=%d, ServiceAvailable=%s."),
        static_cast<int32>(CachedPlatformType),
        bPlatformServiceAvailable ? TEXT("true") : TEXT("false"));
}

void UVPlatformManager::Deinitialize()
{
    // Clear cached state. Any in-flight async op will still complete via its
    // callback, but the broadcast will be a no-op since the subsystem is gone.
    PendingCloudSlotIndex    = -1;
    bPlatformServiceAvailable = false;
    CachedPlatformType        = EVPlatformType::Unknown;

    Super::Deinitialize();
}


// =============================================================================
// PLATFORM DETECTION
// =============================================================================

EVPlatformType UVPlatformManager::GetPlatformType() const
{
    return CachedPlatformType;
}

bool UVPlatformManager::IsPlatformServiceAvailable() const
{
    return bPlatformServiceAvailable;
}

void UVPlatformManager::DetectPlatformType()
{
    // IOnlineSubsystem::Get() returns null when:
    //   • running in the editor without OSS plugin loaded
    //   • shipping builds without a platform SDK configured
    // Both cases are treated as PC / no platform service.
    IOnlineSubsystem* OSS = IOnlineSubsystem::Get();
    if (!OSS)
    {
        CachedPlatformType        = EVPlatformType::PC;
        bPlatformServiceAvailable = false;
        UE_LOG(LogTemp, Log,
            TEXT("UVPlatformManager::DetectPlatformType — IOnlineSubsystem::Get() returned null. "
                 "Defaulting to PC (no platform service). Normal in PIE and editor."));
        return;
    }

    // GetSubsystemName() returns an FName identifying the loaded plugin.
    // Common values used by shipped SDK integrations:
    //   "PS5" / "PS4"  — PlayStation Network SDK
    //   "LIVE"         — GDK (Xbox / Windows GDK)
    //   "Steam"        — Steamworks SDK
    //   "NULL"         — built-in fallback (development, LAN)
    const FName SubsystemName = OSS->GetSubsystemName();

    if (SubsystemName == FName("PS5") || SubsystemName == FName("PS4"))
    {
        CachedPlatformType        = EVPlatformType::PlayStation;
        bPlatformServiceAvailable = true;
    }
    else if (SubsystemName == FName("LIVE"))
    {
        CachedPlatformType        = EVPlatformType::Xbox;
        bPlatformServiceAvailable = true;
    }
    else if (SubsystemName == FName("Steam"))
    {
        CachedPlatformType        = EVPlatformType::PC;
        bPlatformServiceAvailable = true;
    }
    else if (SubsystemName == FName("NULL"))
    {
        // NULL subsystem: built-in development placeholder — no real platform service.
        CachedPlatformType        = EVPlatformType::PC;
        bPlatformServiceAvailable = false;
    }
    else
    {
        // Unknown OSS plugin — stay safe: report Unknown, disable cloud ops.
        CachedPlatformType        = EVPlatformType::Unknown;
        bPlatformServiceAvailable = false;
        UE_LOG(LogTemp, Warning,
            TEXT("UVPlatformManager::DetectPlatformType — Unrecognised subsystem name '%s'. "
                 "Platform set to Unknown. Cloud save and presence ops will be disabled."),
            *SubsystemName.ToString());
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVPlatformManager::DetectPlatformType — Subsystem='%s', Type=%d, ServiceAvailable=%s."),
        *SubsystemName.ToString(),
        static_cast<int32>(CachedPlatformType),
        bPlatformServiceAvailable ? TEXT("true") : TEXT("false"));
}


// =============================================================================
// RICH PRESENCE
// =============================================================================

void UVPlatformManager::UpdateRichPresence(const FText& ZoneDisplayName, const FText& QuestTitle)
{
    if (!bPlatformServiceAvailable)
    {
        // Silently skip — no platform service (PIE, desktop dev build, NULL subsystem).
        return;
    }

    IOnlineSubsystem* OSS = IOnlineSubsystem::Get();
    if (!OSS)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVPlatformManager::UpdateRichPresence — IOnlineSubsystem::Get() returned null "
                 "despite bPlatformServiceAvailable being true. State mismatch."));
        return;
    }

    IOnlinePresencePtr PresenceInterface = OSS->GetPresenceInterface();
    if (!PresenceInterface.IsValid())
    {
        // Not all platforms/SDKs expose a presence interface.
        UE_LOG(LogTemp, Verbose,
            TEXT("UVPlatformManager::UpdateRichPresence — Presence interface not available for '%s'."),
            *OSS->GetSubsystemName().ToString());
        return;
    }

    // GetFirstGamePlayer gives us the local player's controller, from which we
    // can get the unique net ID needed by the presence API.
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    ULocalPlayer* LocalPlayer = GetGameInstance()->GetFirstGamePlayer();
    if (!LocalPlayer)
    {
        return;
    }

    TSharedPtr<const FUniqueNetId> PlayerId = LocalPlayer->GetPreferredUniqueNetId().GetUniqueNetId();
    if (!PlayerId.IsValid())
    {
        // Normal on PIE without a signed-in account.
        UE_LOG(LogTemp, Verbose,
            TEXT("UVPlatformManager::UpdateRichPresence — No valid UniqueNetId for local player. "
                 "Presence update skipped."));
        return;
    }

    FOnlineUserPresenceStatus PresenceStatus;
    PresenceStatus.State = EOnlinePresenceState::Online;

    // The "Status" property key is the human-readable line shown in the friends list.
    PresenceStatus.Properties.Add(DefaultPresenceKey,
        FOnlinePresenceData(FormatPresenceString(ZoneDisplayName, QuestTitle)));

    // SetPresence is fire-and-forget for Valdruun — we don't need to handle the
    // async result. Pass an empty delegate.
    PresenceInterface->SetPresence(*PlayerId, PresenceStatus,
        IOnlinePresence::FOnPresenceTaskCompleteDelegate::CreateLambda(
            [](const FUniqueNetId& /*Id*/, const bool bWasSuccessful)
            {
                if (!bWasSuccessful)
                {
                    UE_LOG(LogTemp, Verbose,
                        TEXT("UVPlatformManager — SetPresence returned failure. "
                             "Non-fatal; presence is best-effort."));
                }
            }));
}

FString UVPlatformManager::FormatPresenceString(const FText& ZoneDisplayName,
                                                  const FText& QuestTitle) const
{
    // Build the presence string. PS5 Activity Card limit: 128 chars.
    // We cap at 125 and append "…" (U+2026) to keep well within that.
    FString Presence = ZoneDisplayName.ToString();

    if (!QuestTitle.IsEmpty())
    {
        // Format: "Zone Name — Quest Title"
        Presence += TEXT(" \u2014 ");   // em-dash separator
        Presence += QuestTitle.ToString();
    }

    // Clamp to 125 chars before appending the ellipsis if needed.
    if (Presence.Len() > 125)
    {
        Presence = Presence.Left(125) + TEXT("\u2026");
    }

    return Presence;
}


// =============================================================================
// CLOUD SAVES
// =============================================================================

void UVPlatformManager::SaveToCloud(int32 SlotIndex, const TArray<uint8>& Data)
{
    if (!bPlatformServiceAvailable)
    {
        // Fire the delegate synchronously so callers never have to special-case
        // the "no service" path — they always get a completion event.
        OnCloudSaveComplete.Broadcast(SlotIndex, false);
        UE_LOG(LogTemp, Verbose,
            TEXT("UVPlatformManager::SaveToCloud — Platform service unavailable. "
                 "Cloud save slot %d skipped."), SlotIndex);
        return;
    }

    IOnlineSubsystem* OSS = IOnlineSubsystem::Get();
    if (!OSS)
    {
        OnCloudSaveComplete.Broadcast(SlotIndex, false);
        return;
    }

    IOnlineUserCloudPtr UserCloud = OSS->GetUserCloudInterface();
    if (!UserCloud.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVPlatformManager::SaveToCloud — UserCloud interface not available."));
        OnCloudSaveComplete.Broadcast(SlotIndex, false);
        return;
    }

    ULocalPlayer* LocalPlayer = GetGameInstance()->GetFirstGamePlayer();
    if (!LocalPlayer)
    {
        OnCloudSaveComplete.Broadcast(SlotIndex, false);
        return;
    }

    TSharedPtr<const FUniqueNetId> PlayerId = LocalPlayer->GetPreferredUniqueNetId().GetUniqueNetId();
    if (!PlayerId.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVPlatformManager::SaveToCloud — No valid UniqueNetId. "
                 "Cannot write cloud save slot %d."), SlotIndex);
        OnCloudSaveComplete.Broadcast(SlotIndex, false);
        return;
    }

    // Cache the slot index so the completion callback knows which slot completed.
    PendingCloudSlotIndex = SlotIndex;

    const FString FileName = SlotIndexToCloudFilename(SlotIndex);

    // WriteUserFile takes a non-const copy of the data. The TArray passed here
    // is captured by copy internally by the Online Subsystem.
    TArray<uint8> DataCopy = Data;

    UserCloud->AddOnWriteUserFileCompleteDelegate_Handle(
        FOnWriteUserFileCompleteDelegate::CreateUObject(
            this, &UVPlatformManager::OnWriteFileComplete));

    UserCloud->WriteUserFile(*PlayerId, FileName, DataCopy);

    UE_LOG(LogTemp, Log,
        TEXT("UVPlatformManager: Cloud save write started for slot %d (file '%s')."),
        SlotIndex, *FileName);
}

void UVPlatformManager::LoadFromCloud(int32 SlotIndex)
{
    if (!bPlatformServiceAvailable)
    {
        // Broadcast failure with empty data — callers expect a completion event.
        OnCloudLoadComplete.Broadcast(SlotIndex, false, TArray<uint8>());
        UE_LOG(LogTemp, Verbose,
            TEXT("UVPlatformManager::LoadFromCloud — Platform service unavailable. "
                 "Cloud load slot %d skipped."), SlotIndex);
        return;
    }

    IOnlineSubsystem* OSS = IOnlineSubsystem::Get();
    if (!OSS)
    {
        OnCloudLoadComplete.Broadcast(SlotIndex, false, TArray<uint8>());
        return;
    }

    IOnlineUserCloudPtr UserCloud = OSS->GetUserCloudInterface();
    if (!UserCloud.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVPlatformManager::LoadFromCloud — UserCloud interface not available."));
        OnCloudLoadComplete.Broadcast(SlotIndex, false, TArray<uint8>());
        return;
    }

    ULocalPlayer* LocalPlayer = GetGameInstance()->GetFirstGamePlayer();
    if (!LocalPlayer)
    {
        OnCloudLoadComplete.Broadcast(SlotIndex, false, TArray<uint8>());
        return;
    }

    TSharedPtr<const FUniqueNetId> PlayerId = LocalPlayer->GetPreferredUniqueNetId().GetUniqueNetId();
    if (!PlayerId.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVPlatformManager::LoadFromCloud — No valid UniqueNetId. "
                 "Cannot read cloud save slot %d."), SlotIndex);
        OnCloudLoadComplete.Broadcast(SlotIndex, false, TArray<uint8>());
        return;
    }

    PendingCloudSlotIndex = SlotIndex;

    const FString FileName = SlotIndexToCloudFilename(SlotIndex);

    UserCloud->AddOnReadUserFileCompleteDelegate_Handle(
        FOnReadUserFileCompleteDelegate::CreateUObject(
            this, &UVPlatformManager::OnReadFileComplete));

    UserCloud->ReadUserFile(*PlayerId, FileName);

    UE_LOG(LogTemp, Log,
        TEXT("UVPlatformManager: Cloud save read started for slot %d (file '%s')."),
        SlotIndex, *FileName);
}

void UVPlatformManager::OnWriteFileComplete(bool bWasSuccessful, const FUniqueNetId& UserId,
                                              const FString& FileName)
{
    const int32 CompletedSlot = PendingCloudSlotIndex;
    PendingCloudSlotIndex = -1;

    UE_LOG(LogTemp, Log,
        TEXT("UVPlatformManager: Cloud save write %s for slot %d (file '%s')."),
        bWasSuccessful ? TEXT("succeeded") : TEXT("FAILED"),
        CompletedSlot, *FileName);

    OnCloudSaveComplete.Broadcast(CompletedSlot, bWasSuccessful);
}

void UVPlatformManager::OnReadFileComplete(bool bWasSuccessful, const FUniqueNetId& UserId,
                                             const FString& FileName)
{
    const int32 CompletedSlot = PendingCloudSlotIndex;
    PendingCloudSlotIndex = -1;

    if (!bWasSuccessful)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVPlatformManager: Cloud save read FAILED for slot %d (file '%s')."),
            CompletedSlot, *FileName);
        OnCloudLoadComplete.Broadcast(CompletedSlot, false, TArray<uint8>());
        return;
    }

    // Read the file bytes from the UserCloud interface.
    IOnlineSubsystem* OSS = IOnlineSubsystem::Get();
    if (!OSS)
    {
        OnCloudLoadComplete.Broadcast(CompletedSlot, false, TArray<uint8>());
        return;
    }

    IOnlineUserCloudPtr UserCloud = OSS->GetUserCloudInterface();
    if (!UserCloud.IsValid())
    {
        OnCloudLoadComplete.Broadcast(CompletedSlot, false, TArray<uint8>());
        return;
    }

    TArray<uint8> FileData;
    const bool bGotContents = UserCloud->GetFileContents(UserId, FileName, FileData);

    UE_LOG(LogTemp, Log,
        TEXT("UVPlatformManager: Cloud save read complete for slot %d — %d bytes loaded."),
        CompletedSlot, FileData.Num());

    OnCloudLoadComplete.Broadcast(CompletedSlot, bGotContents, FileData);
}

FString UVPlatformManager::SlotIndexToCloudFilename(int32 SlotIndex) const
{
    // Valid range: 0–3 (slots 0–2 are manual; 3 is auto-save).
    if (SlotIndex < 0 || SlotIndex > 3)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVPlatformManager::SlotIndexToCloudFilename — SlotIndex %d is out of range [0,3]. "
                 "Returning 'ValdruunSave_Invalid'."), SlotIndex);
        return TEXT("ValdruunSave_Invalid");
    }

    // "ValdruunSave_0", "ValdruunSave_1", "ValdruunSave_2", "ValdruunSave_3"
    return FString::Printf(TEXT("ValdruunSave_%d"), SlotIndex);
}


// =============================================================================
// ACHIEVEMENTS
// =============================================================================

void UVPlatformManager::UnlockPlatformAchievement(FName AchievementID)
{
    if (!bPlatformServiceAvailable)
    {
        // No platform service — silently skip. Achievements are best-effort.
        return;
    }

    if (AchievementID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVPlatformManager::UnlockPlatformAchievement — AchievementID is None. Ignoring."));
        return;
    }

    IOnlineSubsystem* OSS = IOnlineSubsystem::Get();
    if (!OSS)
    {
        return;
    }

    IOnlineAchievementsPtr AchievementsInterface = OSS->GetAchievementsInterface();
    if (!AchievementsInterface.IsValid())
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVPlatformManager::UnlockPlatformAchievement — Achievements interface not available "
                 "for '%s'. Achievement '%s' not reported."),
            *OSS->GetSubsystemName().ToString(),
            *AchievementID.ToString());
        return;
    }

    ULocalPlayer* LocalPlayer = GetGameInstance()->GetFirstGamePlayer();
    if (!LocalPlayer)
    {
        return;
    }

    TSharedPtr<const FUniqueNetId> PlayerId = LocalPlayer->GetPreferredUniqueNetId().GetUniqueNetId();
    if (!PlayerId.IsValid())
    {
        return;
    }

    // WriteAchievements takes an array of FOnlineAchievement structs.
    // Progress = 100.0 signals a full unlock on all platforms (PS5/Xbox/Steam).
    FOnlineAchievement Achievement;
    Achievement.Id       = AchievementID.ToString();
    Achievement.Progress = 100.0;

    TArray<FOnlineAchievement> AchievementList;
    AchievementList.Add(Achievement);

    AchievementsInterface->WriteAchievements(*PlayerId, AchievementList,
        FOnAchievementsWrittenDelegate::CreateLambda(
            [AchievementID](const FUniqueNetId& /*Id*/, bool bWasSuccessful)
            {
                if (bWasSuccessful)
                {
                    UE_LOG(LogTemp, Log,
                        TEXT("UVPlatformManager: Achievement '%s' unlocked successfully."),
                        *AchievementID.ToString());
                }
                else
                {
                    UE_LOG(LogTemp, Warning,
                        TEXT("UVPlatformManager: Achievement '%s' write FAILED. "
                             "Non-fatal; platform may auto-retry."),
                        *AchievementID.ToString());
                }
            }));
}
