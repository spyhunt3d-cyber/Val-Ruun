#include "UI/VPostGameStatsWidget.h"
#include "Save/VSaveManager.h"
#include "Save/VValdruunSaveGame.h"
#include "Progression/VNewGamePlusManager.h"

// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVPostGameStatsWidget::NativeConstruct()
{
    Super::NativeConstruct();
    RefreshStats();
}


// ─────────────────────────────────────────────────────────────────────────────
// API
// ─────────────────────────────────────────────────────────────────────────────

void UVPostGameStatsWidget::RefreshStats()
{
    UVSaveManager* SaveMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVSaveManager>()
        : nullptr;

    if (!SaveMgr)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VPostGameStatsWidget::RefreshStats — VSaveManager not found."));
        return;
    }

    const FVPostGameStatsData& Data = SaveMgr->GetProtagonistSaveData().PostGameStats;

    // Build all sections in display order: Combat → Economy → Guild → World → Story.
    TArray<FVStatDisplayRow> Rows;
    Rows.Reserve(30);  // Approximate capacity — avoids reallocation.

    BuildCombatRows(Data, Rows);
    BuildEconomyRows(Data, Rows);
    BuildGuildRows(Data, Rows);
    BuildWorldRows(Data, Rows);
    BuildStoryRows(Data, Rows);

    OnStatsReady(Rows);
}

FText UVPostGameStatsWidget::GetFormattedPlayTime() const
{
    UVSaveManager* SaveMgr = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UVSaveManager>()
        : nullptr;

    if (!SaveMgr)
    {
        return FText::GetEmpty();
    }

    const int32 TotalMinutes = SaveMgr->GetProtagonistSaveData().PostGameStats.MinutesPlayed;
    const int32 Hours        = TotalMinutes / 60;
    const int32 Minutes      = TotalMinutes % 60;

    return FText::Format(
        NSLOCTEXT("VStats", "PlayTimeFormat", "{0}h {1}m"),
        FText::AsNumber(Hours),
        FText::AsNumber(Minutes));
}

bool UVPostGameStatsWidget::IsNewGamePlus() const
{
    if (!GetGameInstance())
    {
        return false;
    }

    UVNewGamePlusManager* NGPlusMgr =
        GetGameInstance()->GetSubsystem<UVNewGamePlusManager>();

    return NGPlusMgr && NGPlusMgr->IsNewGamePlusActive();
}


// ─────────────────────────────────────────────────────────────────────────────
// SECTION BUILDERS
// ─────────────────────────────────────────────────────────────────────────────

void UVPostGameStatsWidget::BuildCombatRows(
    const FVPostGameStatsData& Data, TArray<FVStatDisplayRow>& OutRows) const
{
    const FText Cat = NSLOCTEXT("VStats", "CatCombat", "Combat");

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "TotalKills",          "Enemies Defeated"),
        Data.TotalEnemiesDefeated));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "TotalDamage",         "Total Damage Dealt"),
        Data.TotalDamageDealt));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "NullShieldBreaks",    "Null Shields Broken"),
        Data.TotalNullShieldsBreak));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "BurstPhases",         "Burst Phases Triggered"),
        Data.TotalBurstPhasesTriggered));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "CritHits",            "Critical Hits Landed"),
        Data.TotalCriticalHits));

    OutRows.Add(MakeNamedRow(Cat,
        NSLOCTEXT("VStats", "MostKilledEnemy",     "Most Defeated Enemy"),
        Data.MostKilledEnemyCount,
        FText::FromName(Data.MostKilledEnemyID)));
}

void UVPostGameStatsWidget::BuildEconomyRows(
    const FVPostGameStatsData& Data, TArray<FVStatDisplayRow>& OutRows) const
{
    const FText Cat = NSLOCTEXT("VStats", "CatEconomy", "Economy");

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "GoldEarned",          "Gold Earned"),
        Data.TotalGoldEarned));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "GoldSpent",           "Gold Spent"),
        Data.TotalGoldSpent));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "ItemsCrafted",        "Items Crafted"),
        Data.TotalItemsCrafted));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "ItemsSold",           "Items Sold"),
        Data.TotalItemsSold));
}

void UVPostGameStatsWidget::BuildGuildRows(
    const FVPostGameStatsData& Data, TArray<FVStatDisplayRow>& OutRows) const
{
    const FText Cat = NSLOCTEXT("VStats", "CatGuild", "Guild");

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "GuildQuestsComplete", "Guild Quests Completed"),
        Data.TotalGuildQuestsCompleted));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "MainQuestsComplete",  "Main Quests Completed"),
        Data.TotalMainQuestsCompleted));

    OutRows.Add(MakeNamedRow(Cat,
        NSLOCTEXT("VStats", "TopRankAchieved",     "Highest Unveiled Rank"),
        Data.HighestUnveiledRank,
        FText::GetEmpty()));
}

void UVPostGameStatsWidget::BuildWorldRows(
    const FVPostGameStatsData& Data, TArray<FVStatDisplayRow>& OutRows) const
{
    const FText Cat = NSLOCTEXT("VStats", "CatWorld", "World");

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "ZonesVisited",        "Zones Visited"),
        Data.TotalZonesVisited));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "WaystoneUses",        "Waystones Used"),
        Data.TotalWaystoneUses));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "NullRiftsSealed",     "Null Anchors Sealed"),
        Data.TotalNullAnchorsSealed));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "TimePlayed",          "Time Played (Minutes)"),
        Data.MinutesPlayed));
}

void UVPostGameStatsWidget::BuildStoryRows(
    const FVPostGameStatsData& Data, TArray<FVStatDisplayRow>& OutRows) const
{
    const FText Cat = NSLOCTEXT("VStats", "CatStory", "Story");

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "DecisionsMade",       "Story Decisions Made"),
        Data.TotalDecisionsMade));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "CompanionApprovals",  "Companion Approvals Gained"),
        Data.TotalCompanionApprovals));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "EndingsSeen",         "Endings Experienced"),
        Data.TotalEndingsSeen));
}


// ─────────────────────────────────────────────────────────────────────────────
// HELPERS
// ─────────────────────────────────────────────────────────────────────────────

FVStatDisplayRow UVPostGameStatsWidget::MakeRow(FText Category, FText Label, int32 Value)
{
    FVStatDisplayRow Row;
    Row.CategoryLabel = Category;
    Row.StatLabel     = Label;
    Row.Value         = Value;
    return Row;
}

FVStatDisplayRow UVPostGameStatsWidget::MakeNamedRow(
    FText Category, FText Label, int32 Value, FText NameValue)
{
    FVStatDisplayRow Row;
    Row.CategoryLabel = Category;
    Row.StatLabel     = Label;
    Row.Value         = Value;
    Row.NameValue     = NameValue;
    return Row;
}
