#include "VAchievementManager.h"
#include "VGameConstants.h"
#include "Save/VValdruunSaveGame.h"
#include "Quests/VQuestManager.h"
#include "Companions/VApprovalSystem.h"
#include "World/VWaystoneSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"

// Online Subsystem  -  used for Steam achievement unlock.
// Commented out until the Online Services module is added to Build.cs.
// TODO: add "OnlineSubsystem", "OnlineSubsystemSteam" to Valdruun.Build.cs
//       and uncomment the include + usage in TryUnlockPlatformAchievement.
// #include "Online.h"

using namespace ValdruunConstants;


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVAchievementManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Build the O(1) lookup map from the editor-assigned DataAsset array.
    BuildDataMap();

    // Bind to quest completion events so story and challenge achievements
    // can be checked automatically as the player progresses.
    if (UVQuestManager* QuestMgr = GetGameInstance()->GetSubsystem<UVQuestManager>())
    {
        QuestMgr->OnQuestCompleted.AddDynamic(this, &UVAchievementManager::HandleQuestCompleted);
        QuestMgr->OnDecisionFlagChanged.AddDynamic(this, &UVAchievementManager::HandleDecisionFlagChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::Initialize  -  VQuestManager not found. Quest and flag achievements will not fire."));
    }

    // Bind to approval tier changes so relationship achievements trigger.
    if (UVApprovalSystem* ApprovalSys = GetGameInstance()->GetSubsystem<UVApprovalSystem>())
    {
        ApprovalSys->OnApprovalTierChanged.AddDynamic(this, &UVAchievementManager::HandleApprovalTierChanged);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::Initialize  -  VApprovalSystem not found. Relationship achievements will not fire."));
    }

    // Bind to fast travel events to permanently block TheLongWay if used.
    if (UVWaystoneSubsystem* WaystoneSub = GetGameInstance()->GetSubsystem<UVWaystoneSubsystem>())
    {
        WaystoneSub->OnFastTravelCompleted.AddDynamic(this, &UVAchievementManager::HandleFastTravelCompleted);
        WaystoneSub->OnBeaconUnlocked.AddDynamic(this, &UVAchievementManager::HandleBeaconUnlocked);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::Initialize  -  VWaystoneSubsystem not found. Exploration achievements will not fire."));
    }

    UE_LOG(LogTemp, Log, TEXT("VAchievementManager::Initialize  -  ready. %d achievement assets loaded."), AchievementDataMap.Num());
}

void UVAchievementManager::Deinitialize()
{
    // Unbind all delegates to prevent callbacks on a destroyed subsystem.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>())
        {
            QuestMgr->OnQuestCompleted.RemoveDynamic(this, &UVAchievementManager::HandleQuestCompleted);
            QuestMgr->OnDecisionFlagChanged.RemoveDynamic(this, &UVAchievementManager::HandleDecisionFlagChanged);
        }

        if (UVApprovalSystem* ApprovalSys = GI->GetSubsystem<UVApprovalSystem>())
        {
            ApprovalSys->OnApprovalTierChanged.RemoveDynamic(this, &UVAchievementManager::HandleApprovalTierChanged);
        }

        if (UVWaystoneSubsystem* WaystoneSub = GI->GetSubsystem<UVWaystoneSubsystem>())
        {
            WaystoneSub->OnFastTravelCompleted.RemoveDynamic(this, &UVAchievementManager::HandleFastTravelCompleted);
            WaystoneSub->OnBeaconUnlocked.RemoveDynamic(this, &UVAchievementManager::HandleBeaconUnlocked);
        }
    }

    Super::Deinitialize();
}


// =============================================================================
// PUBLIC QUERY API
// =============================================================================

bool UVAchievementManager::IsUnlocked(FName AchievementID) const
{
    return UnlockedIDs.Contains(AchievementID);
}

UVAchievementData* UVAchievementManager::GetAchievementData(FName AchievementID) const
{
    const TObjectPtr<UVAchievementData>* Found = AchievementDataMap.Find(AchievementID);
    if (!Found || !(*Found))
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::GetAchievementData  -  no DataAsset found for ID '%s'."), *AchievementID.ToString());
        return nullptr;
    }
    return Found->Get();
}

TArray<UVAchievementData*> UVAchievementManager::GetAchievementsInCategory(EVAchievementCategory Category) const
{
    TArray<UVAchievementData*> Result;

    // Preserve insertion order from AchievementDataAssets for consistent menu layout.
    for (const TObjectPtr<UVAchievementData>& Asset : AchievementDataAssets)
    {
        if (Asset && Asset->Category == Category)
        {
            Result.Add(Asset.Get());
        }
    }

    return Result;
}

TArray<FName> UVAchievementManager::GetAllUnlockedIDs() const
{
    return UnlockedIDs.Array();
}

int32 UVAchievementManager::GetUnlockedCount() const
{
    return UnlockedIDs.Num();
}

UVAchievementCategoryData* UVAchievementManager::GetCategoryData(EVAchievementCategory Category) const
{
    for (const TObjectPtr<UVAchievementCategoryData>& Cat : CategoryDataAssets)
    {
        if (Cat && Cat->Category == Category)
        {
            return Cat.Get();
        }
    }

    UE_LOG(LogTemp, Verbose, TEXT("VAchievementManager::GetCategoryData  -  no CategoryData asset found for category %d."), static_cast<int32>(Category));
    return nullptr;
}


// =============================================================================
// PUBLIC NOTIFY API
// =============================================================================

void UVAchievementManager::NotifyCombatConditionMet(FName ConditionID)
{
    // The battle manager calls this with a ConditionID that matches
    // the UnlockCondition field on one of the combat achievement DataAssets.
    // We build the full condition string to match the naming convention:
    //   "Notify_MercyBreak", "Notify_VorynsBlindSpot", "Notify_TheSeven"

    const FName FullCondition = FName(*FString::Printf(TEXT("Notify_%s"), *ConditionID.ToString()));

    for (const TObjectPtr<UVAchievementData>& Asset : AchievementDataAssets)
    {
        if (Asset && Asset->UnlockCondition == FullCondition)
        {
            UnlockAchievement(Asset->AchievementID);
            return;
        }
    }

    // Also accept the full string directly (caller may pass "Notify_MercyBreak" already).
    for (const TObjectPtr<UVAchievementData>& Asset : AchievementDataAssets)
    {
        if (Asset && Asset->UnlockCondition == ConditionID)
        {
            UnlockAchievement(Asset->AchievementID);
            return;
        }
    }
}

void UVAchievementManager::NotifyCompanionRecruited(FName CompanionID)
{
    RecruitedCompanionIDs.Add(CompanionID);

    // AKitNamedKeth  -  Keth specifically was recruited.
    if (CompanionID == VCompanionIDs::Keth)
    {
        UnlockAchievement(VAchievementIDs::AKitNamedKeth);
    }

    // FullHouse  -  all 8 companions have been recruited at some point.
    if (AllCompanionsRecruited())
    {
        UnlockAchievement(VAchievementIDs::FullHouse);
    }
}

void UVAchievementManager::NotifyGuildRankChanged(int32 NewRank)
{
    // FullyUnveiled  -  reached max rank (5) in the Unveiled Network guild.
    if (NewRank >= 5)
    {
        UnlockAchievement(VAchievementIDs::FullyUnveiled);
    }
}

void UVAchievementManager::NotifyCityStandingChanged(FName CityID, int32 NewStandingLevel)
{
    // Update the cache  -  we check all cities together for CitizenOfTheWorld.
    CityStandingCache.Add(CityID, NewStandingLevel);

    // FettlewicksFavorite  -  Firstaria specifically at max standing (5 = Revered).
    // VCityIDs::Firstaria is the city ID for the tutorial city.
    if (CityID == VCityIDs::Firstaria && NewStandingLevel >= 5)
    {
        UnlockAchievement(VAchievementIDs::FettlewicksFavorite);
    }

    // CitizenOfTheWorld  -  every city in the game at tier 3 (Respected) or above.
    if (AllCitiesAtStanding(3))
    {
        UnlockAchievement(VAchievementIDs::CitizenOfTheWorld);
    }
}

void UVAchievementManager::NotifyNewGamePlusStarted()
{
    // ValdruunsChosen  -  the player completed the game and started NG+.
    UnlockAchievement(VAchievementIDs::ValdruunsChosen);
}

void UVAchievementManager::NotifyCutsceneStarted()
{
    bIsCutscenePlaying = true;
    // No need to do anything else  -  EnqueueNotification checks this flag before showing.
    UE_LOG(LogTemp, Verbose, TEXT("VAchievementManager  -  cutscene started, achievement popups held."));
}

void UVAchievementManager::NotifyCutsceneEnded()
{
    bIsCutscenePlaying = false;
    UE_LOG(LogTemp, Verbose, TEXT("VAchievementManager  -  cutscene ended, flushing %d pending notifications."), PendingNotificationQueue.Num());
    FlushPendingNotifications();
}

void UVAchievementManager::NotifyPopupDismissed()
{
    // The active widget has fully dismissed. Clean it up and check the queue.
    if (ActivePopupWidget)
    {
        ActivePopupWidget->RemoveFromParent();
        ActivePopupWidget = nullptr;
    }

    bIsShowingNotification = false;

    // If more notifications are queued, show the next one.
    ProcessNextPendingNotification();
}


// =============================================================================
// SAVE INTEGRATION
// =============================================================================

void UVAchievementManager::SaveToSaveGame(UVValdruunSaveGame* SaveGame) const
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::SaveToSaveGame  -  null SaveGame passed."));
        return;
    }

    // Copy the unlocked set into the save data's TArray.
    SaveGame->UnlockedAchievementIDs = UnlockedIDs.Array();
}

void UVAchievementManager::LoadFromSaveGame(const UVValdruunSaveGame* SaveGame)
{
    if (!SaveGame)
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::LoadFromSaveGame  -  null SaveGame passed."));
        return;
    }

    // Populate the unlocked set. Do NOT fire notifications  -  achievements
    // were already earned in a prior session.
    UnlockedIDs.Empty();
    for (const FName& ID : SaveGame->UnlockedAchievementIDs)
    {
        UnlockedIDs.Add(ID);
    }

    UE_LOG(LogTemp, Log, TEXT("VAchievementManager::LoadFromSaveGame  -  loaded %d unlocked achievements."), UnlockedIDs.Num());
}


// =============================================================================
// DELEGATE HANDLERS
// =============================================================================

void UVAchievementManager::HandleQuestCompleted(FName QuestID)
{
    // Build the expected unlock condition string for quest-completion triggers.
    // Convention: "Quest_<QuestID>"  -  e.g. "Quest_Q_PrologueComplete"
    const FName ConditionToMatch = FName(*FString::Printf(TEXT("Quest_%s"), *QuestID.ToString()));

    for (const TObjectPtr<UVAchievementData>& Asset : AchievementDataAssets)
    {
        if (Asset && Asset->UnlockCondition == ConditionToMatch)
        {
            UnlockAchievement(Asset->AchievementID);
        }
    }

    // TheLongWay  -  unlocked at game end (finale quest) if no fast travel was ever used.
    // Check at the finale quest completion point.
    // "Q_FinaleComplete" is the quest ID for the finale chapter  -  set in GDD § 5.
    if (QuestID == FName("Q_FinaleComplete") && !bFastTravelEverUsed)
    {
        UnlockAchievement(VAchievementIDs::TheLongWay);
    }
}

void UVAchievementManager::HandleDecisionFlagChanged(FName FlagName, int32 NewValue)
{
    // Build the expected unlock condition string for flag-based triggers.
    // Convention: "Flag_<FlagName>_<Value>"  -  e.g. "Flag_MissingMiller_Choice_1"
    const FName ConditionToMatch = FName(*FString::Printf(TEXT("Flag_%s_%d"), *FlagName.ToString(), NewValue));

    for (const TObjectPtr<UVAchievementData>& Asset : AchievementDataAssets)
    {
        if (Asset && Asset->UnlockCondition == ConditionToMatch)
        {
            UnlockAchievement(Asset->AchievementID);
        }
    }
}

void UVAchievementManager::HandleApprovalTierChanged(FName CompanionID, EVApprovalTier OldTier, EVApprovalTier NewTier)
{
    // Build the expected unlock condition string for approval triggers.
    // Convention: "Approval_<CompanionID>_<TierName>"
    // Tier name strings: "Open", "Trusted", "Bond" (matches EVApprovalTier display names).

    FString TierString;
    switch (NewTier)
    {
    case EVApprovalTier::Open:    TierString = TEXT("Open");    break;
    case EVApprovalTier::Trusted: TierString = TEXT("Trusted"); break;
    case EVApprovalTier::Bond:    TierString = TEXT("Bond");    break;
    default:                      TierString = TEXT("Guarded"); break;
    }

    const FName ConditionToMatch = FName(*FString::Printf(TEXT("Approval_%s_%s"), *CompanionID.ToString(), *TierString));

    for (const TObjectPtr<UVAchievementData>& Asset : AchievementDataAssets)
    {
        if (Asset && Asset->UnlockCondition == ConditionToMatch)
        {
            UnlockAchievement(Asset->AchievementID);
        }
    }

    // Trusted  -  any companion reaches Trusted tier for the first time.
    if (NewTier == EVApprovalTier::Trusted)
    {
        UnlockAchievement(VAchievementIDs::Trusted);
    }

    // Family  -  any companion reaches Bond tier (max approval).
    if (NewTier == EVApprovalTier::Bond)
    {
        UnlockAchievement(VAchievementIDs::Family);
    }

    // Revered  -  all 8 companions are at least Trusted.
    if (NewTier >= EVApprovalTier::Trusted && AllCompanionsAtLeastTrusted())
    {
        UnlockAchievement(VAchievementIDs::Revered);
    }
}

void UVAchievementManager::HandleFastTravelCompleted(FName BeaconID)
{
    // Once the player uses fast travel, TheLongWay is permanently blocked.
    // We don't unlock anything here  -  we just record the disqualification.
    if (!bFastTravelEverUsed)
    {
        bFastTravelEverUsed = true;
        UE_LOG(LogTemp, Log, TEXT("VAchievementManager  -  fast travel used (beacon: '%s'). TheLongWay achievement permanently blocked."), *BeaconID.ToString());
    }
}

void UVAchievementManager::HandleBeaconUnlocked(FName BeaconID)
{
    // MemoryKeeper  -  all Ley Beacons discovered.
    // AllBeaconsUnlocked queries VWaystoneSubsystem to check coverage.
    if (AllBeaconsUnlocked())
    {
        UnlockAchievement(VAchievementIDs::MemoryKeeper);
    }

    // ResonanceScholar  -  all Resonance Discs collected.
    // Resonance Discs are tracked via quest flags (Flag_ResonanceDisc_<ID> = 1).
    // We check for a special "AllDiscsCollected" quest flag set by the quest system
    // when the last disc is picked up.
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UVQuestManager* QuestMgr = GI->GetSubsystem<UVQuestManager>())
        {
            // "AllResonanceDiscsCollected" is a flag set by VQuestManager when
            // the player picks up the last disc. Set in GDD § 14  -  Disc Locations.
            if (QuestMgr->GetFlag(FName("AllResonanceDiscsCollected")) == 1)
            {
                UnlockAchievement(VAchievementIDs::ResonanceScholar);
            }
        }
    }
}


// =============================================================================
// INTERNAL UNLOCK LOGIC
// =============================================================================

void UVAchievementManager::UnlockAchievement(FName AchievementID)
{
    // Skip if already unlocked  -  achievements are one-time events.
    if (UnlockedIDs.Contains(AchievementID))
    {
        return;
    }

    // Verify the DataAsset exists before committing the unlock.
    UVAchievementData* Data = GetAchievementData(AchievementID);
    if (!Data)
    {
        UE_LOG(LogTemp, Error, TEXT("VAchievementManager::UnlockAchievement  -  no DataAsset found for '%s'. Achievement will NOT unlock. Check AchievementDataAssets assignment in editor."), *AchievementID.ToString());
        return;
    }

    // Commit the unlock.
    UnlockedIDs.Add(AchievementID);

    UE_LOG(LogTemp, Log, TEXT("VAchievementManager  -  achievement unlocked: '%s' ('%s'). Total unlocked: %d/%d."),
        *AchievementID.ToString(),
        *Data->DisplayName.ToString(),
        UnlockedIDs.Num(),
        AchievementTotalCount);

    // Broadcast the delegate so any listening systems (save manager, analytics) can react.
    OnAchievementUnlocked.Broadcast(Data);

    // Fire the platform-specific hook (Steam / Xbox / PlayStation).
    TryUnlockPlatformAchievement(AchievementID);

    // Queue the notification popup.
    EnqueueNotification(AchievementID);
}

void UVAchievementManager::EnqueueNotification(FName AchievementID)
{
    PendingNotificationQueue.Add(AchievementID);
    OnNotificationQueueChanged.Broadcast();

    // If nothing is showing and no cutscene is blocking, start immediately.
    if (!bIsShowingNotification && !bIsCutscenePlaying)
    {
        ProcessNextPendingNotification();
    }
}

void UVAchievementManager::ProcessNextPendingNotification()
{
    // Don't start a new popup if one is already on screen or a cutscene is playing.
    if (bIsShowingNotification || bIsCutscenePlaying || PendingNotificationQueue.IsEmpty())
    {
        return;
    }

    if (!AchievementWidgetClass)
    {
        UE_LOG(LogTemp, Error, TEXT("VAchievementManager::ProcessNextPendingNotification  -  AchievementWidgetClass is null. Assign BP_VAchievementWidget in the Blueprint subclass."));
        return;
    }

    // Pop the front of the queue.
    const FName NextID = PendingNotificationQueue[0];
    PendingNotificationQueue.RemoveAt(0);

    UVAchievementData* Data = GetAchievementData(NextID);
    if (!Data)
    {
        // Skip this entry and try the next one.
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::ProcessNextPendingNotification  -  DataAsset missing for '%s'. Skipping popup."), *NextID.ToString());
        ProcessNextPendingNotification();
        return;
    }

    // Find the owning player controller so we can create the widget in the right context.
    APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
    if (!PC)
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::ProcessNextPendingNotification  -  no PlayerController found. Cannot show popup."));
        return;
    }

    ActivePopupWidget = CreateWidget<UVAchievementWidget>(PC, AchievementWidgetClass);
    if (!ActivePopupWidget)
    {
        UE_LOG(LogTemp, Error, TEXT("VAchievementManager::ProcessNextPendingNotification  -  CreateWidget failed for '%s'."), *AchievementWidgetClass->GetName());
        return;
    }

    ActivePopupWidget->AddToViewport(AchievementWidgetZOrder);
    ActivePopupWidget->InitializeForAchievement(Data);
    bIsShowingNotification = true;

    OnNotificationQueueChanged.Broadcast();

    UE_LOG(LogTemp, Log, TEXT("VAchievementManager  -  showing popup for '%s'. Queue size: %d."), *NextID.ToString(), PendingNotificationQueue.Num());
}

void UVAchievementManager::FlushPendingNotifications()
{
    // Called when a cutscene ends. Start showing any held popups.
    ProcessNextPendingNotification();
}

void UVAchievementManager::TryUnlockPlatformAchievement(FName AchievementID)
{
    // ── STEAM ─────────────────────────────────────────────────────────────
    // To enable Steam achievements:
    // 1. Add "OnlineSubsystem", "OnlineSubsystemSteam" to Valdruun.Build.cs
    // 2. Add the #include "Online.h" at the top of this file
    // 3. Uncomment the block below
    //
    // NOTE: The AchievementID FName must match the Steam stat name set up
    //       in the Steamworks dashboard (e.g. "Ach_FirstLight").
    //
    // IOnlineSubsystem* OnlineSubsystem = IOnlineSubsystem::Get();
    // if (OnlineSubsystem)
    // {
    //     IOnlineAchievementsPtr Achievements = OnlineSubsystem->GetAchievementsInterface();
    //     if (Achievements.IsValid())
    //     {
    //         FUniqueNetIdPtr UserID = GetGameInstance()->GetFirstGamePlayer()->GetPreferredUniqueNetId().GetUniqueNetId();
    //         if (UserID.IsValid())
    //         {
    //             FOnlineAchievementsWriteRef WriteObject = MakeShareable(new FOnlineAchievementsWrite());
    //             WriteObject->SetFloatStat(*AchievementID.ToString(), 1.0f);
    //             Achievements->WriteAchievements(*UserID, WriteObject);
    //         }
    //     }
    // }
    // else
    // {
    //     UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::TryUnlockPlatformAchievement  -  Steam Online Subsystem unavailable for '%s'."), *AchievementID.ToString());
    // }

    // ── XBOX (TODO) ───────────────────────────────────────────────────────
    // Requires GDK Online Services integration.
    // Use XGameSaveFilesGetFolderWithUiAsync or Xbox Services Achievement API.
    // TODO: Phase TBD  -  wire Xbox achievement unlock here.

    // ── PLAYSTATION (TODO) ────────────────────────────────────────────────
    // Requires PSN Trophy Service integration via Sony's SDK.
    // TODO: Phase TBD  -  wire PlayStation trophy unlock here.

    // Log that the platform call would fire here (for development visibility).
    UE_LOG(LogTemp, Verbose, TEXT("VAchievementManager::TryUnlockPlatformAchievement  -  platform stub called for '%s'. Wire platform SDK here when ready."), *AchievementID.ToString());
}


// =============================================================================
// HELPERS
// =============================================================================

bool UVAchievementManager::AllCitiesAtStanding(int32 RequiredLevel) const
{
    // Check all city IDs from the VCityIDs namespace against the standing cache.
    // If any city is missing from the cache or below the required level, return false.
    // Defined city IDs: Firstaria, Vaerholm, Durmvast, Kelvoss, Aethonvel,
    //                   Rimvalrest, Marecove, Noxhaven, Ferakhulgate (9 kingdoms × 1 main city).
    // These match VCityIDs namespace constants defined in VTypes.h.

    const TArray<FName> AllCityIDs = {
        VCityIDs::Firstaria,
        VCityIDs::Vaerholm,
        VCityIDs::Durmvast,
        VCityIDs::Kelvoss,
        VCityIDs::Aethonvel,
        VCityIDs::Rimvalrest,
        VCityIDs::Marecove,
        VCityIDs::Noxhaven,
        VCityIDs::Ferakhulgate
    };

    for (const FName& CityID : AllCityIDs)
    {
        const int32* CachedLevel = CityStandingCache.Find(CityID);
        if (!CachedLevel || *CachedLevel < RequiredLevel)
        {
            return false;
        }
    }

    return true;
}

bool UVAchievementManager::AllCompanionsRecruited() const
{
    // All 8 companion IDs from VCompanionIDs namespace (defined in VTypes.h).
    const TArray<FName> AllCompanionIDs = {
        VCompanionIDs::Keth,
        VCompanionIDs::Seriva,
        VCompanionIDs::Voss,
        VCompanionIDs::Sylara,
        VCompanionIDs::Cassin,
        VCompanionIDs::Talvara,
        VCompanionIDs::Essa,
        VCompanionIDs::Davan
    };

    for (const FName& ID : AllCompanionIDs)
    {
        if (!RecruitedCompanionIDs.Contains(ID))
        {
            return false;
        }
    }

    return true;
}

bool UVAchievementManager::AllCompanionsAtLeastTrusted() const
{
    // Query VApprovalSystem directly for each companion's current tier.
    UVApprovalSystem* ApprovalSys = GetGameInstance()->GetSubsystem<UVApprovalSystem>();
    if (!ApprovalSys)
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::AllCompanionsAtLeastTrusted  -  VApprovalSystem unavailable."));
        return false;
    }

    const TArray<FName> AllCompanionIDs = {
        VCompanionIDs::Keth,
        VCompanionIDs::Seriva,
        VCompanionIDs::Voss,
        VCompanionIDs::Sylara,
        VCompanionIDs::Cassin,
        VCompanionIDs::Talvara,
        VCompanionIDs::Essa,
        VCompanionIDs::Davan
    };

    for (const FName& ID : AllCompanionIDs)
    {
        // GetIsAtLeastTier is defined on UVApprovalSystem  -  returns true if the
        // companion's tier is >= the given tier.
        if (!ApprovalSys->IsAtLeastTier(ID, EVApprovalTier::Trusted))
        {
            return false;
        }
    }

    return true;
}

bool UVAchievementManager::AllBeaconsUnlocked() const
{
    // Query VWaystoneSubsystem for the total number of registered beacons
    // and compare against how many are currently unlocked.
    // Phase 38 (World Map) will set the authoritative total beacon count.
    // Until then, we compare unlocked count against registered count.
    UVWaystoneSubsystem* WaystoneSub = GetGameInstance()->GetSubsystem<UVWaystoneSubsystem>();
    if (!WaystoneSub)
    {
        UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::AllBeaconsUnlocked  -  VWaystoneSubsystem unavailable."));
        return false;
    }

    const TArray<FName> AllUnlocked = WaystoneSub->GetAllUnlockedBeacons();

    // The total Ley Beacon count is defined in GDD § 10  -  Ley Network.
    // Hardcoded here as a named constant so it's easy to update when Phase 38 fires.
    // Phase 38 TODO: replace this with a query to a beacon registry DataTable.
    constexpr int32 TotalLeyBeaconCount = 31; // GDD § 10  -  31 Ley Beacons across Valdruun

    return AllUnlocked.Num() >= TotalLeyBeaconCount;
}

void UVAchievementManager::BuildDataMap()
{
    AchievementDataMap.Empty();

    for (const TObjectPtr<UVAchievementData>& Asset : AchievementDataAssets)
    {
        if (!Asset)
        {
            UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::BuildDataMap  -  null entry in AchievementDataAssets. Check assignment in Blueprint subclass."));
            continue;
        }

        if (Asset->AchievementID.IsNone())
        {
            UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::BuildDataMap  -  achievement DataAsset '%s' has empty AchievementID. It will not be reachable."), *Asset->GetName());
            continue;
        }

        if (AchievementDataMap.Contains(Asset->AchievementID))
        {
            UE_LOG(LogTemp, Warning, TEXT("VAchievementManager::BuildDataMap  -  duplicate AchievementID '%s'. Only the first entry will be used."), *Asset->AchievementID.ToString());
            continue;
        }

        AchievementDataMap.Add(Asset->AchievementID, Asset);
    }

    UE_LOG(LogTemp, Log, TEXT("VAchievementManager::BuildDataMap  -  indexed %d achievements."), AchievementDataMap.Num());
}
