#include "UI/VNarrativeChoicesLogWidget.h"
#include "Quests/VQuestManager.h"
#include "Items/VInventoryComponent.h"

// ─────────────────────────────────────────────────────────────────────────────
// STATIC DECISION MAP
//
// Maps each decision flag ID to its display title, chapter index, and the
// per-choice labels for each possible flag value. Hardcoded here because the
// GDD specifies exactly 6 major choices and their text is never data-driven.
// ─────────────────────────────────────────────────────────────────────────────

namespace
{
    // One entry in the static decision map.
    struct FDecisionMapEntry
    {
        FName  FlagID;
        FText  Title;
        int32  ChapterIndex;
        // Labels for flag values 0, 1, 2, 3 (any value beyond is labelled "Unknown").
        TArray<FText> ChoiceLabels;
    };

    // Returns the static decision map. Initialized on first call.
    // Using a function-static so FText construction is deferred until runtime.
    const TArray<FDecisionMapEntry>& GetDecisionMap()
    {
        static const TArray<FDecisionMapEntry> Map =
        {
            {
                FName("choice_miller_resolution"),
                NSLOCTEXT("VNarrativeLog", "MillerTitle",    "Missing Miller"),
                1,
                {
                    NSLOCTEXT("VNarrativeLog", "Miller_0", "Reported him to the guard."),
                    NSLOCTEXT("VNarrativeLog", "Miller_1", "Let him slip away as an informant."),
                    NSLOCTEXT("VNarrativeLog", "Miller_2", "Helped him escape the city.")
                }
            },
            {
                FName("choice_elder_bram_response"),
                NSLOCTEXT("VNarrativeLog", "BramTitle",      "Response to Elder Bram"),
                1,
                {
                    NSLOCTEXT("VNarrativeLog", "Bram_0", "Stayed silent."),
                    NSLOCTEXT("VNarrativeLog", "Bram_1", "Told him the truth."),
                    NSLOCTEXT("VNarrativeLog", "Bram_2", "Gave a half-truth to protect him.")
                }
            },
            {
                FName("choice_kaeleth_meeting"),
                NSLOCTEXT("VNarrativeLog", "KaelTitle",      "Kaeleth vor Cindar"),
                3,
                {
                    NSLOCTEXT("VNarrativeLog", "Kael_0", "Fought without hesitation."),
                    NSLOCTEXT("VNarrativeLog", "Kael_1", "Tried to reason with him."),
                    NSLOCTEXT("VNarrativeLog", "Kael_2", "Chose Path C — the True Path."),
                    NSLOCTEXT("VNarrativeLog", "Kael_3", "Walked away from the encounter.")
                }
            },
            {
                FName("choice_noxvael_dossier"),
                NSLOCTEXT("VNarrativeLog", "NoxTitle",       "Noxvael Dossier"),
                4,
                {
                    NSLOCTEXT("VNarrativeLog", "Nox_0", "Destroyed the documents."),
                    NSLOCTEXT("VNarrativeLog", "Nox_1", "Handed them to the Unveiled Network."),
                    NSLOCTEXT("VNarrativeLog", "Nox_2", "Kept them for yourself.")
                }
            },
            {
                FName("choice_archon_hunt_order"),
                NSLOCTEXT("VNarrativeLog", "ArchonTitle",    "Archon Hunt Order"),
                5,
                {
                    NSLOCTEXT("VNarrativeLog", "Archon_0", "Followed the Guild's orders."),
                    NSLOCTEXT("VNarrativeLog", "Archon_1", "Acted against the Guild's wishes."),
                    NSLOCTEXT("VNarrativeLog", "Archon_2", "Negotiated a compromise.")
                }
            },
            {
                FName("choice_cascade_approach"),
                NSLOCTEXT("VNarrativeLog", "CascadeTitle",   "The Cascade"),
                8,
                {
                    NSLOCTEXT("VNarrativeLog", "Cascade_0", "Shattered the final anchor alone."),
                    NSLOCTEXT("VNarrativeLog", "Cascade_1", "Trusted the companions to hold the line."),
                    NSLOCTEXT("VNarrativeLog", "Cascade_2", "Invoked the Sevenfold Motif.")
                }
            }
        };
        return Map;
    }

} // anonymous namespace


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVNarrativeChoicesLogWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (UGameInstance* GI = GetGameInstance())
    {
        CachedQuestMgr = GI->GetSubsystem<UVQuestManager>();
        if (!CachedQuestMgr)
        {
            UE_LOG(LogTemp, Error,
                TEXT("VNarrativeChoicesLogWidget::NativeConstruct — VQuestManager not found."));
        }
    }
}

void UVNarrativeChoicesLogWidget::NativeDestruct()
{
    CachedQuestMgr = nullptr;
    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// ACTIONS
// ─────────────────────────────────────────────────────────────────────────────

void UVNarrativeChoicesLogWidget::OpenChoicesLog(UVInventoryComponent* PlayerInv)
{
    TArray<FVNarrativeChoiceEntry> Entries;

    // Build one entry per decision in map order (chronological by ChapterIndex).
    for (const auto& MapEntry : GetDecisionMap())
    {
        Entries.Add(BuildChoiceEntry(CachedQuestMgr, MapEntry.FlagID));
    }

    // Determine True Ending eligibility: does the player hold Kael's Ember?
    // No spoiler text — we only reveal a sealed/unsealed visual state.
    const bool bTrueEndingEligible = PlayerInv
        && PlayerInv->HasItem(FName("item_kaels_ember"), 1);

    OnChoicesReady(Entries, bTrueEndingEligible);
}

void UVNarrativeChoicesLogWidget::CloseChoicesLog()
{
    OnChoicesLogClosed();
    // Blueprint calls RemoveFromParent after the close animation finishes.
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

FVNarrativeChoiceEntry UVNarrativeChoicesLogWidget::BuildChoiceEntry(
    UVQuestManager* QuestMgr, FName FlagID) const
{
    FVNarrativeChoiceEntry Entry;
    Entry.DecisionFlagID = FlagID;

    // Find the matching static map entry to get the title, chapter, and labels.
    const TArray<FDecisionMapEntry>& Map = GetDecisionMap();
    const FDecisionMapEntry* Found = Map.FindByPredicate(
        [&FlagID](const FDecisionMapEntry& E){ return E.FlagID == FlagID; });

    if (!Found)
    {
        // Guard against stale flag IDs — should not happen in shipping builds.
        Entry.DecisionTitle = FText::FromName(FlagID);
        Entry.ChoiceText    = NSLOCTEXT("VNarrativeLog", "UnknownFlag", "Unknown decision.");
        return Entry;
    }

    Entry.DecisionTitle = Found->Title;
    Entry.ChapterIndex  = Found->ChapterIndex;

    // Read the flag value from VQuestManager.
    if (!QuestMgr)
    {
        Entry.ChoiceText = NSLOCTEXT("VNarrativeLog", "NotDecided", "Not yet decided.");
        return Entry;
    }

    const int32 FlagValue = QuestMgr->GetFlag(FlagID);
    Entry.bFlagIsSet = QuestMgr->HasFlag(FlagID);

    if (!Entry.bFlagIsSet)
    {
        // Flag is unset — the decision point has not been reached yet in this playthrough.
        Entry.ChoiceText = NSLOCTEXT("VNarrativeLog", "NotDecided", "Not yet decided.");
        return Entry;
    }

    // Resolve the choice label from the per-value array.
    // FlagValue is expected to be 0-indexed from the choice list, but 0 means "unset"
    // in the flag convention, so we use the raw value for label lookup.
    const int32 LabelIndex = FMath::Clamp(FlagValue, 0, Found->ChoiceLabels.Num() - 1);
    Entry.ChoiceText = Found->ChoiceLabels.IsValidIndex(LabelIndex)
        ? Found->ChoiceLabels[LabelIndex]
        : NSLOCTEXT("VNarrativeLog", "UnknownChoice", "Choice recorded.");

    return Entry;
}
