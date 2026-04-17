// VDebugCommands.cpp — compiled only in non-shipping builds.
#if !UE_BUILD_SHIPPING

#include "VDebugCommands.h"

// Subsystem includes — full headers required in .cpp.
#include "VGameFlowManager.h"
#include "Items/VInventoryComponent.h"
#include "Companions/VApprovalSystem.h"
#include "World/VZoneManager.h"
#include "World/VWeatherSystem.h"
#include "World/VLeyLineSubsystem.h"
#include "World/VWaystoneSubsystem.h"
#include "Economy/VCurrencyManager.h"
#include "Quests/VCityStanding.h"
#include "Quests/VUnveiledRankManager.h"
#include "Quests/VQuestManager.h"
#include "Quests/VQuestData.h"
#include "Interaction/VLeyBeaconInteractable.h"
#include "Characters/VProtagonist.h"
#include "VTypes.h"

// UE iterator for finding actors in the world.
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVDebugCommands::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Capture a weak reference to this subsystem for use in command lambdas.
    // TWeakObjectPtr prevents the lambda from keeping this subsystem alive
    // past its own Deinitialize() call.
    TWeakObjectPtr<UVDebugCommands> WeakThis(this);

    IConsoleManager& CM = IConsoleManager::Get();

    // ── vd.setchapter ────────────────────────────────────────────────────
    CmdSetChapter = CM.RegisterConsoleCommand(
        TEXT("vd.setchapter"),
        TEXT("vd.setchapter [0-9] — Force jump to a chapter (editor/PIE only)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_SetChapter(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.giveitem ───────────────────────────────────────────────────────
    CmdGiveItem = CM.RegisterConsoleCommand(
        TEXT("vd.giveitem"),
        TEXT("vd.giveitem [ItemID] [quantity] — Add items to player inventory."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_GiveItem(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.setapproval ────────────────────────────────────────────────────
    CmdSetApproval = CM.RegisterConsoleCommand(
        TEXT("vd.setapproval"),
        TEXT("vd.setapproval [CompanionID] [0-100] — Override companion approval."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_SetApproval(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.teleport ───────────────────────────────────────────────────────
    CmdTeleport = CM.RegisterConsoleCommand(
        TEXT("vd.teleport"),
        TEXT("vd.teleport [ZoneID] — Transition to any registered zone."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_Teleport(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.setweather ─────────────────────────────────────────────────────
    CmdSetWeather = CM.RegisterConsoleCommand(
        TEXT("vd.setweather"),
        TEXT("vd.setweather [Clear|Cloudy|Rain|Storm|Snow] — Force weather in current zone."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_SetWeather(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.setnullrift ────────────────────────────────────────────────────
    CmdSetNullrift = CM.RegisterConsoleCommand(
        TEXT("vd.setnullrift"),
        TEXT("vd.setnullrift [ZoneID] [0.0-1.0] — Set zone Nullrift corruption level."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_SetNullrift(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.unlockallbeacons ───────────────────────────────────────────────
    CmdUnlockAllBeacons = CM.RegisterConsoleCommand(
        TEXT("vd.unlockallbeacons"),
        TEXT("vd.unlockallbeacons — Activate all Ley Beacons in the current level."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_UnlockAllBeacons(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.setgold ────────────────────────────────────────────────────────
    CmdSetGold = CM.RegisterConsoleCommand(
        TEXT("vd.setgold"),
        TEXT("vd.setgold [amount] — Set player gold balance."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_SetGold(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.setstanding ───────────────────────────────────────────────────
    CmdSetStanding = CM.RegisterConsoleCommand(
        TEXT("vd.setstanding"),
        TEXT("vd.setstanding [CityID] [0-5] — Set city standing level."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_SetStanding(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.setrank ────────────────────────────────────────────────────────
    CmdSetRank = CM.RegisterConsoleCommand(
        TEXT("vd.setrank"),
        TEXT("vd.setrank [0-4] — Force Unveiled Rank (0=Outsider..4=Gold)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_SetRank(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.revealkael ─────────────────────────────────────────────────────
    CmdRevealKael = CM.RegisterConsoleCommand(
        TEXT("vd.revealkael"),
        TEXT("vd.revealkael — Set TrueEndingEligible flag for testing the True Ending."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_RevealKael(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.skipphase ─────────────────────────────────────────────────────
    CmdSkipPhase = CM.RegisterConsoleCommand(
        TEXT("vd.skipphase"),
        TEXT("vd.skipphase — Complete the current active quest objective flag."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_SkipPhase(Args, World);
                }
            }),
        ECVF_Cheat);

    // ── vd.listflags ─────────────────────────────────────────────────────
    CmdListFlags = CM.RegisterConsoleCommand(
        TEXT("vd.listflags"),
        TEXT("vd.listflags — Dump all active VQuestManager flags to the output log."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
            [WeakThis](const TArray<FString>& Args, UWorld* World)
            {
                if (UVDebugCommands* Cmd = WeakThis.Get())
                {
                    Cmd->Exec_ListFlags(Args, World);
                }
            }),
        ECVF_Cheat);
}

void UVDebugCommands::Deinitialize()
{
    // Unregister all commands. After this the vd.* commands will no longer
    // appear in console autocomplete and calling them logs "Unknown Command".
    IConsoleManager& CM = IConsoleManager::Get();

    auto UnregisterSafe = [&CM](IConsoleCommand*& Handle)
    {
        if (Handle)
        {
            CM.UnregisterConsoleObject(Handle);
            Handle = nullptr;
        }
    };

    UnregisterSafe(CmdSetChapter);
    UnregisterSafe(CmdGiveItem);
    UnregisterSafe(CmdSetApproval);
    UnregisterSafe(CmdTeleport);
    UnregisterSafe(CmdSetWeather);
    UnregisterSafe(CmdSetNullrift);
    UnregisterSafe(CmdUnlockAllBeacons);
    UnregisterSafe(CmdSetGold);
    UnregisterSafe(CmdSetStanding);
    UnregisterSafe(CmdSetRank);
    UnregisterSafe(CmdRevealKael);
    UnregisterSafe(CmdSkipPhase);
    UnregisterSafe(CmdListFlags);

    Super::Deinitialize();
}


// =============================================================================
// COMMAND HANDLERS
// =============================================================================

void UVDebugCommands::Exec_SetChapter(const TArray<FString>& Args, UWorld* World)
{
    // Requires exactly one argument: the chapter number (0-8).
    if (Args.Num() < 1)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setchapter: Usage — vd.setchapter [0-8]"));
        return;
    }

    const int32 Chapter = FCString::Atoi(*Args[0]);
    // GDD has chapters 0 (Prologue) through 8 (Finale).
    const int32 MinChapter = 0;
    const int32 MaxChapter = 8;

    if (Chapter < MinChapter || Chapter > MaxChapter)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setchapter: Chapter must be between %d and %d. Got %d."),
            MinChapter, MaxChapter, Chapter);
        return;
    }

    UVGameFlowManager* FlowMgr = GetGameInstance()->GetSubsystem<UVGameFlowManager>();
    if (!FlowMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setchapter: VGameFlowManager not found."));
        return;
    }

    // BeginChapterTransition(Chapter, NAME_None) skips the level-load step.
    // Only use in editor/PIE — in a real level transition, pass the level name.
    FlowMgr->BeginChapterTransition(Chapter, NAME_None);
    UE_LOG(LogTemp, Log, TEXT("vd.setchapter: Jumped to chapter %d."), Chapter);
}

void UVDebugCommands::Exec_GiveItem(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() < 2)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.giveitem: Usage — vd.giveitem [ItemID] [quantity]"));
        return;
    }

    const FName  ItemID   = FName(*Args[0]);
    const int32  Quantity = FMath::Max(1, FCString::Atoi(*Args[1]));

    // Fetch inventory from the first player's pawn (the protagonist).
    APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
    APawn* Pawn           = PC ? PC->GetPawn() : nullptr;
    UVInventoryComponent* Inv = Pawn
        ? Pawn->FindComponentByClass<UVInventoryComponent>()
        : nullptr;

    if (!Inv)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.giveitem: Could not find VInventoryComponent on protagonist."));
        return;
    }

    Inv->AddItem(ItemID, Quantity);
    UE_LOG(LogTemp, Log, TEXT("vd.giveitem: Added %d x '%s' to inventory."), Quantity, *ItemID.ToString());
}

void UVDebugCommands::Exec_SetApproval(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() < 2)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("vd.setapproval: Usage — vd.setapproval [CompanionID] [0-100]"));
        return;
    }

    const FName CompanionID = FName(*Args[0]);
    // Clamp to the valid approval range so the ApprovalSystem does not log errors.
    const int32 MinApproval = 0;
    const int32 MaxApproval = 100;
    const int32 Value = FMath::Clamp(FCString::Atoi(*Args[1]), MinApproval, MaxApproval);

    UVApprovalSystem* ApprovalSys = GetGameInstance()->GetSubsystem<UVApprovalSystem>();
    if (!ApprovalSys)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setapproval: VApprovalSystem not found."));
        return;
    }

    // ModifyApproval() takes a delta, not an absolute value.
    // Compute the delta from the current approval to reach the target.
    const int32 Current = ApprovalSys->GetApproval(CompanionID);
    ApprovalSys->ModifyApproval(CompanionID, Value - Current);
    UE_LOG(LogTemp, Log, TEXT("vd.setapproval: Set '%s' approval to %d."),
        *CompanionID.ToString(), Value);
}

void UVDebugCommands::Exec_Teleport(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() < 1)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.teleport: Usage — vd.teleport [ZoneID]"));
        return;
    }

    const FName ZoneID = FName(*Args[0]);

    UVZoneManager* ZoneMgr = GetGameInstance()->GetSubsystem<UVZoneManager>();
    if (!ZoneMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.teleport: VZoneManager not found."));
        return;
    }

    ZoneMgr->TransitionToZone(ZoneID);
    UE_LOG(LogTemp, Log, TEXT("vd.teleport: Transitioning to zone '%s'."), *ZoneID.ToString());
}

void UVDebugCommands::Exec_SetWeather(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("vd.setweather: Usage — vd.setweather [Clear|Cloudy|Rain|Storm|Snow]"));
        return;
    }

    // Parse the weather type string into the enum.
    EVWeatherType WeatherType = EVWeatherType::Clear;
    const FString TypeStr     = Args[0].ToLower();

    if      (TypeStr == TEXT("cloudy")) { WeatherType = EVWeatherType::Cloudy; }
    else if (TypeStr == TEXT("rain"))   { WeatherType = EVWeatherType::Rain;   }
    else if (TypeStr == TEXT("storm"))  { WeatherType = EVWeatherType::Storm;  }
    else if (TypeStr == TEXT("snow"))   { WeatherType = EVWeatherType::Snow;   }
    else if (TypeStr == TEXT("clear"))  { WeatherType = EVWeatherType::Clear;  }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("vd.setweather: Unknown weather type '%s'. Valid: Clear, Cloudy, Rain, Storm, Snow."),
            *Args[0]);
        return;
    }

    UVZoneManager* ZoneMgr = GetGameInstance()->GetSubsystem<UVZoneManager>();
    UVWeatherSystem* WeatherSys = GetGameInstance()->GetSubsystem<UVWeatherSystem>();
    if (!ZoneMgr || !WeatherSys)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setweather: Required subsystems not found."));
        return;
    }

    const FName CurrentZone = ZoneMgr->GetCurrentZoneID();
    WeatherSys->SetZoneWeather(CurrentZone, WeatherType);
    UE_LOG(LogTemp, Log, TEXT("vd.setweather: Set weather in '%s' to '%s'."),
        *CurrentZone.ToString(), *Args[0]);
}

void UVDebugCommands::Exec_SetNullrift(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() < 2)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("vd.setnullrift: Usage — vd.setnullrift [ZoneID] [0.0-1.0]"));
        return;
    }

    const FName  ZoneID = FName(*Args[0]);
    const float  Level  = FMath::Clamp(FCString::Atof(*Args[1]), 0.0f, 1.0f);

    UVLeyLineSubsystem* LeyLine = GetGameInstance()->GetSubsystem<UVLeyLineSubsystem>();
    if (!LeyLine)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setnullrift: VLeyLineSubsystem not found."));
        return;
    }

    LeyLine->SetZoneNullriftLevel(ZoneID, Level);
    UE_LOG(LogTemp, Log, TEXT("vd.setnullrift: Set Nullrift in '%s' to %.2f."),
        *ZoneID.ToString(), Level);
}

void UVDebugCommands::Exec_UnlockAllBeacons(const TArray<FString>& Args, UWorld* World)
{
    if (!World)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.unlockallbeacons: No world available."));
        return;
    }

    UVWaystoneSubsystem* Waystone = GetGameInstance()->GetSubsystem<UVWaystoneSubsystem>();
    if (!Waystone)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.unlockallbeacons: VWaystoneSubsystem not found."));
        return;
    }

    // Iterate every AVLeyBeaconInteractable actor currently in the world.
    // TActorIterator is the standard UE way to find all actors of a class.
    int32 UnlockedCount = 0;
    for (TActorIterator<AVLeyBeaconInteractable> It(World); It; ++It)
    {
        AVLeyBeaconInteractable* Beacon = *It;
        if (!IsValid(Beacon) || Beacon->BeaconID == NAME_None)
        {
            continue;
        }

        // UnlockBeacon returns true if this was the first activation.
        if (Waystone->UnlockBeacon(Beacon->BeaconID))
        {
            ++UnlockedCount;
        }
    }

    UE_LOG(LogTemp, Log, TEXT("vd.unlockallbeacons: Activated %d beacons in current level."),
        UnlockedCount);
}

void UVDebugCommands::Exec_SetGold(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() < 1)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setgold: Usage — vd.setgold [amount]"));
        return;
    }

    const int32 TargetAmount = FMath::Max(0, FCString::Atoi(*Args[0]));

    UVCurrencyManager* CurrencyMgr = GetGameInstance()->GetSubsystem<UVCurrencyManager>();
    if (!CurrencyMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setgold: VCurrencyManager not found."));
        return;
    }

    // To set gold to an exact value: spend all current gold, then add the target.
    // SpendGold() safely no-ops if the amount exceeds the balance.
    const int32 CurrentGold = CurrencyMgr->GetGold();
    if (CurrentGold > 0)
    {
        CurrencyMgr->SpendGold(CurrentGold);
    }
    if (TargetAmount > 0)
    {
        CurrencyMgr->AddGold(TargetAmount);
    }

    UE_LOG(LogTemp, Log, TEXT("vd.setgold: Gold set to %d."), TargetAmount);
}

void UVDebugCommands::Exec_SetStanding(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() < 2)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("vd.setstanding: Usage — vd.setstanding [CityID] [0-5]"));
        return;
    }

    const FName CityID = FName(*Args[0]);
    // Standing levels 0-5 map to EVStandingLevel enum values.
    const int32 MinLevel = 0;
    const int32 MaxLevel = 5;
    const int32 LevelInt = FMath::Clamp(FCString::Atoi(*Args[1]), MinLevel, MaxLevel);
    const EVStandingLevel Level = static_cast<EVStandingLevel>(LevelInt);

    UVCityStanding* StandingSys = GetGameInstance()->GetSubsystem<UVCityStanding>();
    if (!StandingSys)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setstanding: VCityStanding not found."));
        return;
    }

    StandingSys->SetStanding(CityID, Level);
    UE_LOG(LogTemp, Log, TEXT("vd.setstanding: '%s' standing set to level %d."),
        *CityID.ToString(), LevelInt);
}

void UVDebugCommands::Exec_SetRank(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() < 1)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("vd.setrank: Usage — vd.setrank [0-4]  (0=Outsider,1=Iron,2=Bronze,3=Silver,4=Gold)"));
        return;
    }

    // Ranks 0-4 correspond to EVUnveiledRank values (BlackMark = 5 is story-forced only).
    const int32 MinRank = 0;
    const int32 MaxRank = 4;
    const int32 RankInt = FMath::Clamp(FCString::Atoi(*Args[0]), MinRank, MaxRank);
    const EVUnveiledRank TargetRank = static_cast<EVUnveiledRank>(RankInt);

    UVUnveiledRankManager* RankMgr = GetGameInstance()->GetSubsystem<UVUnveiledRankManager>();
    if (!RankMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.setrank: VUnveiledRankManager not found."));
        return;
    }

    // ForceAdvanceToRank bypasses mark and quest-count thresholds.
    // Note: demotion (lowering rank) is not supported by the system.
    RankMgr->ForceAdvanceToRank(TargetRank);
    UE_LOG(LogTemp, Log, TEXT("vd.setrank: Unveiled Rank forced to %d."), RankInt);
}

void UVDebugCommands::Exec_RevealKael(const TArray<FString>& Args, UWorld* World)
{
    UVQuestManager* QuestMgr = GetGameInstance()->GetSubsystem<UVQuestManager>();
    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.revealkael: VQuestManager not found."));
        return;
    }

    // "TrueEndingEligible" is the flag checked by VGameFlowManager::CheckTrueEndingCondition()
    // at the end of Chapter 8. Setting it to 1 marks the player as eligible.
    const FName TrueEndingFlag = TEXT("TrueEndingEligible");
    const int32 FlagSet        = 1;
    QuestMgr->SetFlag(TrueEndingFlag, FlagSet);

    UE_LOG(LogTemp, Log, TEXT("vd.revealkael: TrueEndingEligible flag set. "
        "The True Ending will be accessible at Chapter 8 completion."));
}

void UVDebugCommands::Exec_SkipPhase(const TArray<FString>& Args, UWorld* World)
{
    UVQuestManager* QuestMgr = GetGameInstance()->GetSubsystem<UVQuestManager>();
    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.skipphase: VQuestManager not found."));
        return;
    }

    // Walk all active quests to find the first incomplete objective.
    // Objective IDs double as flag keys — setting the flag to 1 marks it complete.
    const TArray<FVQuestInstance> ActiveQuests = QuestMgr->GetAllActiveQuests();

    for (const FVQuestInstance& Instance : ActiveQuests)
    {
        if (!Instance.IsValid())
        {
            continue;
        }

        for (const FName& ObjID : Instance.QuestData->ObjectiveIDs)
        {
            // An objective is incomplete if it is not in CompletedObjectiveIDs.
            if (!Instance.CompletedObjectiveIDs.Contains(ObjID))
            {
                const int32 FlagComplete = 1;
                QuestMgr->SetFlag(ObjID, FlagComplete);
                UE_LOG(LogTemp, Log, TEXT("vd.skipphase: Set objective flag '%s' to complete "
                    "(quest: '%s')."), *ObjID.ToString(),
                    *Instance.QuestData->GetName());
                return; // Skip only the first incomplete objective.
            }
        }
    }

    UE_LOG(LogTemp, Warning,
        TEXT("vd.skipphase: No incomplete objectives found across %d active quests."),
        ActiveQuests.Num());
}

void UVDebugCommands::Exec_ListFlags(const TArray<FString>& Args, UWorld* World)
{
    UVQuestManager* QuestMgr = GetGameInstance()->GetSubsystem<UVQuestManager>();
    if (!QuestMgr)
    {
        UE_LOG(LogTemp, Warning, TEXT("vd.listflags: VQuestManager not found."));
        return;
    }

    // GetAllDecisionFlags() returns a TMap<FName, int32> by value — safe for iteration.
    const TMap<FName, int32> AllFlags = QuestMgr->GetAllDecisionFlags();

    UE_LOG(LogTemp, Log, TEXT("vd.listflags: === VQuestManager Active Flags (%d total) ==="),
        AllFlags.Num());

    // Sort the keys alphabetically so repeated calls produce consistent output
    // and the log is easy to diff between sessions.
    TArray<FName> SortedKeys;
    AllFlags.GetKeys(SortedKeys);
    SortedKeys.Sort([](const FName& A, const FName& B)
    {
        return A.Compare(B) < 0;
    });

    for (const FName& Key : SortedKeys)
    {
        UE_LOG(LogTemp, Log, TEXT("  %-60s = %d"), *Key.ToString(), AllFlags[Key]);
    }

    UE_LOG(LogTemp, Log, TEXT("vd.listflags: === End of flag dump ==="));
}

#endif // !UE_BUILD_SHIPPING
