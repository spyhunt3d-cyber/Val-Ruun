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

    // Try the auto-save slot (3) first — it holds the most recently written stats.
    // Fall through manual slots if no auto-save exists yet (edge case: player never
    // saved manually and quit before the first auto-save fired).
    UVValdruunSaveGame* SaveData = SaveMgr->GetSlotSaveData(3);
    if (!SaveData) SaveData = SaveMgr->GetSlotSaveData(0);
    if (!SaveData) SaveData = SaveMgr->GetSlotSaveData(1);
    if (!SaveData) SaveData = SaveMgr->GetSlotSaveData(2);

    if (!SaveData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VPostGameStatsWidget::RefreshStats — no valid save slot found. "
                 "Stats screen will be empty."));
        return;
    }

    const FVPostGameStatsData& Data = SaveData->ProtagonistData.PostGameStats;

    // Build all sections in display order: Combat → Economy → Guild.
    // World and Story stats are derivable from other save fields (zone reveal,
    // null anchors, decision flags) — they are NOT stored in FVPostGameStatsData
    // per Phase 85 design note. Those sections are omitted here.
    TArray<FVStatDisplayRow> Rows;
    Rows.Reserve(20);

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

    // VSaveManager tracks live playtime in seconds via GetPlaytimeSeconds().
    // FVPostGameStatsData does not have a MinutesPlayed field.
    const int32 TotalMinutes = static_cast<int32>(SaveMgr->GetPlaytimeSeconds() / 60.0f);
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

    // Correct method is IsNewGamePlus() — there is no IsNewGamePlusActive().
    return NGPlusMgr && NGPlusMgr->IsNewGamePlus();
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
        NSLOCTEXT("VStats", "ArchonsDefeated",      "Archons Defeated"),
        Data.TotalArchonsDefeated));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "HighestCombo",         "Highest Combo Chain"),
        Data.HighestComboChain));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "NullShieldBreaks",    "Null Shields Broken"),
        Data.TotalBreaksLanded));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "TotalStaggers",        "Enemies Staggered"),
        Data.TotalStaggers));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "BurstPhases",         "Burst Phases Triggered"),
        Data.TotalBurstPhases));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "TimesDowned",          "Times Downed"),
        Data.TimesProtagonistDowned));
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

    // Show the priciest purchase as a named row (value + item display name).
    if (!Data.PriciesItemID.IsNone())
    {
        OutRows.Add(MakeNamedRow(Cat,
            NSLOCTEXT("VStats", "PriciestPurchase", "Priciest Purchase"),
            Data.PriciesItemGoldValue,
            FText::FromName(Data.PriciesItemID)));
    }
}

void UVPostGameStatsWidget::BuildGuildRows(
    const FVPostGameStatsData& Data, TArray<FVStatDisplayRow>& OutRows) const
{
    const FText Cat = NSLOCTEXT("VStats", "CatGuild", "Guild");

    // Guild quest counts are split by tier (F/E/D/C = Iron/Bronze/Silver/Gold).
    // There is no single TotalGuildQuestsCompleted field in FVPostGameStatsData.
    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "GuildQuestsF", "Iron Tier Quests"),
        Data.TotalGuildQuestsF));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "GuildQuestsE", "Bronze Tier Quests"),
        Data.TotalGuildQuestsE));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "GuildQuestsD", "Silver Tier Quests"),
        Data.TotalGuildQuestsD));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "GuildQuestsC", "Gold Tier Quests"),
        Data.TotalGuildQuestsC));

    OutRows.Add(MakeRow(Cat,
        NSLOCTEXT("VStats", "RumorsCollected", "Rumors Collected"),
        Data.RumorsCollected));
}

void UVPostGameStatsWidget::BuildWorldRows(
    const FVPostGameStatsData& /*Data*/, TArray<FVStatDisplayRow>& /*OutRows*/) const
{
    // World stats (zones visited, null anchors sealed, waystone uses) are derivable
    // from other save data structures (VMapRevealManager, VNullAnchorManager) and are
    // NOT stored in FVPostGameStatsData per Phase 85 design decision.
    // Blueprint may extend this section by reading those subsystems directly if needed.
}

void UVPostGameStatsWidget::BuildStoryRows(
    const FVPostGameStatsData& /*Data*/, TArray<FVStatDisplayRow>& /*OutRows*/) const
{
    // Story stats (decisions made, companion approvals, endings seen) are not
    // tracked in FVPostGameStatsData — they are derivable from VQuestManager flags
    // and VApprovalSystem at display time. Blueprint extends this if desired.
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
