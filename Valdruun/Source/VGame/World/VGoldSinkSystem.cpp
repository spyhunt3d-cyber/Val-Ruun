#include "World/VGoldSinkSystem.h"
#include "World/VWaystoneSubsystem.h"
#include "Quests/VCityStanding.h"
#include "Quests/VQuestManager.h"
#include "Companions/VApprovalSystem.h"
#include "Economy/VCurrencyManager.h"
#include "VGameConstants.h"
#include "Kismet/GameplayStatics.h"

// ─────────────────────────────────────────────────────────────────────────────
// Internal helpers — forward declarations
// ─────────────────────────────────────────────────────────────────────────────

namespace
{
    /**
     * Helper: build a failed result without spending any gold.
     * Keeps the sink function bodies free of boilerplate.
     */
    FVGoldSinkResult MakeFail(EVGoldSinkResult Reason, FText Feedback)
    {
        FVGoldSinkResult Out;
        Out.Result       = Reason;
        Out.FeedbackText = Feedback;
        return Out;
    }

    /**
     * Helper: build a successful result with the amounts we spent/gained.
     * Keeps the successful-path readable at the call site.
     */
    FVGoldSinkResult MakeSuccess(int32 GoldSpent, int32 UMRewarded, int32 StandingGained, FText Feedback)
    {
        FVGoldSinkResult Out;
        Out.Result        = EVGoldSinkResult::Success;
        Out.GoldSpent     = GoldSpent;
        Out.UMRewarded    = UMRewarded;
        Out.StandingGained = StandingGained;
        Out.FeedbackText  = Feedback;
        return Out;
    }
} // anonymous namespace

// ─────────────────────────────────────────────────────────────────────────────
// SINK 1 — Seraphveil Ley Beacons
// ─────────────────────────────────────────────────────────────────────────────

FVGoldSinkResult UVGoldSinkSystem::RestoreLeyBeacon(const UObject* WorldContextObject, FName BeaconID)
{
    // Step 1: null guard — subsystem lookups.
    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
    if (!GI)
    {
        return MakeFail(EVGoldSinkResult::SystemNotFound,
            NSLOCTEXT("VGoldSink", "NoGI", "Could not reach game systems."));
    }

    UVCurrencyManager*    CM = GI->GetSubsystem<UVCurrencyManager>();
    UVWaystoneSubsystem*  WS = GI->GetSubsystem<UVWaystoneSubsystem>();

    if (!CM || !WS)
    {
        UE_LOG(LogTemp, Warning, TEXT("VGoldSinkSystem::RestoreLeyBeacon — required subsystems missing."));
        return MakeFail(EVGoldSinkResult::SystemNotFound,
            NSLOCTEXT("VGoldSink", "NoSys", "Internal systems not available."));
    }

    // Step 2: already completed — beacon is already restored.
    if (WS->IsBeaconUnlocked(BeaconID))
    {
        return MakeFail(EVGoldSinkResult::AlreadyCompleted,
            NSLOCTEXT("VGoldSink", "BeaconDone", "This ley beacon is already restored."));
    }

    // Step 3: afford check — restoration costs 500 gold.
    if (!CM->CanAfford(ValdruunConstants::GoldSinkLeyBeaconCost))
    {
        return MakeFail(EVGoldSinkResult::InsufficientGold,
            FText::Format(
                NSLOCTEXT("VGoldSink", "BeaconPoor", "Restoring this beacon requires {0} gold."),
                FText::AsNumber(ValdruunConstants::GoldSinkLeyBeaconCost)));
    }

    // Step 4: spend gold, unlock beacon, grant Unveiled Marks.
    CM->SpendGold(ValdruunConstants::GoldSinkLeyBeaconCost);
    WS->UnlockBeacon(BeaconID);
    CM->AddUnveiledMarks(ValdruunConstants::GoldSinkLeyBeaconUMReward);

    UE_LOG(LogTemp, Log, TEXT("VGoldSinkSystem: Ley beacon '%s' restored for %d gold."),
        *BeaconID.ToString(), ValdruunConstants::GoldSinkLeyBeaconCost);

    // Step 5: return success.
    return MakeSuccess(
        ValdruunConstants::GoldSinkLeyBeaconCost,
        ValdruunConstants::GoldSinkLeyBeaconUMReward,
        0,
        NSLOCTEXT("VGoldSink", "BeaconOK", "The beacon pulses with renewed light. A new Waystone is now active."));
}

bool UVGoldSinkSystem::IsLeyBeaconRestorable(const UObject* WorldContextObject, FName BeaconID) const
{
    // A beacon is restorable only when it has NOT yet been unlocked.
    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
    if (!GI)
    {
        return false;
    }

    UVWaystoneSubsystem* WS = GI->GetSubsystem<UVWaystoneSubsystem>();
    if (!WS)
    {
        return false;
    }

    return !WS->IsBeaconUnlocked(BeaconID);
}

// ─────────────────────────────────────────────────────────────────────────────
// SINK 2 — Temple Donations
// ─────────────────────────────────────────────────────────────────────────────

FVGoldSinkResult UVGoldSinkSystem::DonateToTemple(const UObject* WorldContextObject, FName CityID, int32 Amount)
{
    // Step 1: null guard.
    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
    if (!GI)
    {
        return MakeFail(EVGoldSinkResult::SystemNotFound,
            NSLOCTEXT("VGoldSink", "NoGI2", "Could not reach game systems."));
    }

    UVCurrencyManager* CM     = GI->GetSubsystem<UVCurrencyManager>();
    UVCityStanding*    CS     = GI->GetSubsystem<UVCityStanding>();
    UVQuestManager*    QM     = GI->GetSubsystem<UVQuestManager>();

    if (!CM || !CS || !QM)
    {
        UE_LOG(LogTemp, Warning, TEXT("VGoldSinkSystem::DonateToTemple — required subsystems missing."));
        return MakeFail(EVGoldSinkResult::SystemNotFound,
            NSLOCTEXT("VGoldSink", "NoSys2", "Internal systems not available."));
    }

    // Step 1b: validate the amount is a recognised donation tier.
    // Any amount outside these three values is explicitly rejected.
    if (Amount != ValdruunConstants::GoldSinkTempleSmall
     && Amount != ValdruunConstants::GoldSinkTempleMedium
     && Amount != ValdruunConstants::GoldSinkTempleLarge)
    {
        return MakeFail(EVGoldSinkResult::InvalidAmount,
            NSLOCTEXT("VGoldSink", "TempleAmt", "Accepted donations: 100, 500, or 1000 gold."));
    }

    // Step 2: already completed only applies to the 1000g codex tier —
    //         players may still donate smaller amounts after the codex is set.
    if (Amount == ValdruunConstants::GoldSinkTempleLarge)
    {
        FName CodexFlag = FName(*(FString(TEXT("Codex_Temple_")) + CityID.ToString()));
        if (QM->GetFlag(CodexFlag) != 0)
        {
            return MakeFail(EVGoldSinkResult::AlreadyCompleted,
                NSLOCTEXT("VGoldSink", "TempleDone", "You have already made the grand temple donation here."));
        }
    }

    // Step 3: afford check.
    if (!CM->CanAfford(Amount))
    {
        return MakeFail(EVGoldSinkResult::InsufficientGold,
            FText::Format(
                NSLOCTEXT("VGoldSink", "TemplePoor", "This donation requires {0} gold."),
                FText::AsNumber(Amount)));
    }

    // Step 4: spend gold and apply tier-specific rewards.
    CM->SpendGold(Amount);

    int32 StandingGained = 0;
    int32 UMGained       = 0;

    if (Amount == ValdruunConstants::GoldSinkTempleSmall)
    {
        // 100g — modest offering, +1 standing.
        StandingGained = ValdruunConstants::GoldSinkTempleSmallStanding;
        CS->ModifyStanding(CityID, StandingGained);
    }
    else if (Amount == ValdruunConstants::GoldSinkTempleMedium)
    {
        // 500g — significant offering, +2 standing + 10 UM.
        StandingGained = ValdruunConstants::GoldSinkTempleMediumStanding;
        UMGained       = ValdruunConstants::GoldSinkTempleMediumUM;
        CS->ModifyStanding(CityID, StandingGained);
        CM->AddUnveiledMarks(UMGained);
    }
    else // 1000g
    {
        // 1000g — grand donation, +3 standing + codex flag.
        StandingGained = ValdruunConstants::GoldSinkTempleLargeStanding;
        CS->ModifyStanding(CityID, StandingGained);

        FName CodexFlag = FName(*(FString(TEXT("Codex_Temple_")) + CityID.ToString()));
        QM->SetFlag(CodexFlag, 1);

        UE_LOG(LogTemp, Log, TEXT("VGoldSinkSystem: Grand temple donation — Codex flag '%s' set."),
            *CodexFlag.ToString());
    }

    UE_LOG(LogTemp, Log, TEXT("VGoldSinkSystem: Temple donation of %d gold to city '%s'."),
        Amount, *CityID.ToString());

    // Step 5: return success.
    return MakeSuccess(Amount, UMGained, StandingGained,
        NSLOCTEXT("VGoldSink", "TempleOK", "The temple keeper bows in gratitude. Your standing with this city grows."));
}

// ─────────────────────────────────────────────────────────────────────────────
// SINK 3 — Fae Grove Restoration (Lumaveth only)
// ─────────────────────────────────────────────────────────────────────────────

FVGoldSinkResult UVGoldSinkSystem::ContributeToGrove(const UObject* WorldContextObject)
{
    // Step 1: null guard.
    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
    if (!GI)
    {
        return MakeFail(EVGoldSinkResult::SystemNotFound,
            NSLOCTEXT("VGoldSink", "NoGI3", "Could not reach game systems."));
    }

    UVCurrencyManager* CM = GI->GetSubsystem<UVCurrencyManager>();
    UVQuestManager*    QM = GI->GetSubsystem<UVQuestManager>();
    UVApprovalSystem*  AS = GI->GetSubsystem<UVApprovalSystem>();

    if (!CM || !QM || !AS)
    {
        UE_LOG(LogTemp, Warning, TEXT("VGoldSinkSystem::ContributeToGrove — required subsystems missing."));
        return MakeFail(EVGoldSinkResult::SystemNotFound,
            NSLOCTEXT("VGoldSink", "NoSys3", "Internal systems not available."));
    }

    // Step 2: already completed — all 5 sections funded.
    if (QM->GetFlag(FName("FaeGroveComplete")) != 0)
    {
        return MakeFail(EVGoldSinkResult::AlreadyCompleted,
            NSLOCTEXT("VGoldSink", "GroveDone", "The Fae Grove has been fully restored."));
    }

    // Step 3: afford check — each section costs 200 gold.
    if (!CM->CanAfford(ValdruunConstants::GoldSinkFaeGroveSectionCost))
    {
        return MakeFail(EVGoldSinkResult::InsufficientGold,
            FText::Format(
                NSLOCTEXT("VGoldSink", "GrovePoor", "Restoring one grove section requires {0} gold."),
                FText::AsNumber(ValdruunConstants::GoldSinkFaeGroveSectionCost)));
    }

    // Step 4: spend gold and advance the grove total.
    CM->SpendGold(ValdruunConstants::GoldSinkFaeGroveSectionCost);

    int32 CurrentTotal = QM->GetFlag(FName("FaeGroveTotal"));
    int32 NewTotal     = CurrentTotal + ValdruunConstants::GoldSinkFaeGroveSectionCost;
    QM->SetFlag(FName("FaeGroveTotal"), NewTotal);

    UE_LOG(LogTemp, Log, TEXT("VGoldSinkSystem: Fae Grove contribution — total now %d / %d gold."),
        NewTotal, (ValdruunConstants::GoldSinkFaeGroveSectionCost * ValdruunConstants::GoldSinkFaeGroveSectionCount));

    // When all sections are funded, reward Sylara's approval.
    if (NewTotal >= (ValdruunConstants::GoldSinkFaeGroveSectionCost * ValdruunConstants::GoldSinkFaeGroveSectionCount))
    {
        QM->SetFlag(FName("FaeGroveComplete"), 1);
        AS->ModifyApproval(FName("sylara"), ValdruunConstants::GoldSinkFaeGroveFullRestoreApproval);

        UE_LOG(LogTemp, Log, TEXT("VGoldSinkSystem: Fae Grove fully restored — Sylara approval granted."));

        // Step 5: grove complete result.
        return MakeSuccess(ValdruunConstants::GoldSinkFaeGroveSectionCost, 0, 0,
            NSLOCTEXT("VGoldSink", "GroveComplete",
                "The last of the grove shimmers back to life. Sylara watches with rare, open approval."));
    }

    // Step 5: partial contribution result (sections still remaining).
    int32 SectionsLeft = ((ValdruunConstants::GoldSinkFaeGroveSectionCost * ValdruunConstants::GoldSinkFaeGroveSectionCount) - NewTotal)
                       / ValdruunConstants::GoldSinkFaeGroveSectionCost;

    return MakeSuccess(ValdruunConstants::GoldSinkFaeGroveSectionCost, 0, 0,
        FText::Format(
            NSLOCTEXT("VGoldSink", "GrovePartial", "One grove section restored. {0} section(s) remain."),
            FText::AsNumber(SectionsLeft)));
}

int32 UVGoldSinkSystem::GetGroveFundingTotal(const UObject* WorldContextObject) const
{
    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
    if (!GI)
    {
        return 0;
    }

    UVQuestManager* QM = GI->GetSubsystem<UVQuestManager>();
    if (!QM)
    {
        return 0;
    }

    return QM->GetFlag(FName("FaeGroveTotal"));
}

// ─────────────────────────────────────────────────────────────────────────────
// SINK 4 — Maren Court Intelligence
// ─────────────────────────────────────────────────────────────────────────────

FVGoldSinkResult UVGoldSinkSystem::PurchaseIntelReport(const UObject* WorldContextObject, FName ReportID, int32 Amount)
{
    // Step 1: null guard.
    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
    if (!GI)
    {
        return MakeFail(EVGoldSinkResult::SystemNotFound,
            NSLOCTEXT("VGoldSink", "NoGI4", "Could not reach game systems."));
    }

    UVCurrencyManager* CM = GI->GetSubsystem<UVCurrencyManager>();
    UVQuestManager*    QM = GI->GetSubsystem<UVQuestManager>();

    if (!CM || !QM)
    {
        UE_LOG(LogTemp, Warning, TEXT("VGoldSinkSystem::PurchaseIntelReport — required subsystems missing."));
        return MakeFail(EVGoldSinkResult::SystemNotFound,
            NSLOCTEXT("VGoldSink", "NoSys4", "Internal systems not available."));
    }

    // Step 1b: validate the amount is a recognised intel tier.
    if (Amount != ValdruunConstants::GoldSinkIntelZoneReport
     && Amount != ValdruunConstants::GoldSinkIntelArchon
     && Amount != ValdruunConstants::GoldSinkIntelDossier)
    {
        return MakeFail(EVGoldSinkResult::InvalidAmount,
            NSLOCTEXT("VGoldSink", "IntelAmt", "Accepted report prices: 200, 500, or 800 gold."));
    }

    // Build the flag name for this specific report tier.
    // Format: "Intel_ZoneReport_<ReportID>", "Intel_Archon_<ReportID>", "Intel_Dossier_<ReportID>"
    FString FlagPrefix;
    if (Amount == ValdruunConstants::GoldSinkIntelZoneReport)
    {
        FlagPrefix = TEXT("Intel_ZoneReport_");
    }
    else if (Amount == ValdruunConstants::GoldSinkIntelArchon)
    {
        FlagPrefix = TEXT("Intel_Archon_");
    }
    else
    {
        FlagPrefix = TEXT("Intel_Dossier_");
    }

    FName FlagName = FName(*(FlagPrefix + ReportID.ToString()));

    // Step 2: already completed — this exact report has been purchased before.
    if (QM->GetFlag(FlagName) != 0)
    {
        return MakeFail(EVGoldSinkResult::AlreadyCompleted,
            NSLOCTEXT("VGoldSink", "IntelDone", "You already possess this intelligence report."));
    }

    // Step 3: afford check.
    if (!CM->CanAfford(Amount))
    {
        return MakeFail(EVGoldSinkResult::InsufficientGold,
            FText::Format(
                NSLOCTEXT("VGoldSink", "IntelPoor", "This report costs {0} gold."),
                FText::AsNumber(Amount)));
    }

    // Step 4: spend gold and set the intel flag.
    CM->SpendGold(Amount);
    QM->SetFlag(FlagName, 1);

    UE_LOG(LogTemp, Log, TEXT("VGoldSinkSystem: Intel report purchased — flag '%s' set for %d gold."),
        *FlagName.ToString(), Amount);

    // Step 5: return success with tier-appropriate feedback.
    FText Feedback;
    if (Amount == ValdruunConstants::GoldSinkIntelZoneReport)
    {
        Feedback = NSLOCTEXT("VGoldSink", "IntelZone",
            "Zone enemy report acquired. Your Bestiary entries for this region are now more complete.");
    }
    else if (Amount == ValdruunConstants::GoldSinkIntelArchon)
    {
        Feedback = NSLOCTEXT("VGoldSink", "IntelArchon",
            "Archon intelligence acquired. Weaknesses and attack patterns have been logged in your Codex.");
    }
    else
    {
        Feedback = NSLOCTEXT("VGoldSink", "IntelDossier",
            "Political dossier acquired. Faction allegiances and court secrets are now yours to leverage.");
    }

    return MakeSuccess(Amount, 0, 0, Feedback);
}
