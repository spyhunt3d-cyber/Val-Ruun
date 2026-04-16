#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VGameConstants.h"   // NarrativeLogWidgetZOrder, NarrativeLogMaxEntries
#include "VNarrativeChoicesLogWidget.generated.h"

// Forward declarations — full includes in .cpp
class UVQuestManager;
class UVInventoryComponent;

// ─────────────────────────────────────────────────────────────────────────────
// DATA STRUCT
// ─────────────────────────────────────────────────────────────────────────────

/**
 * FVNarrativeChoiceEntry
 *
 * One entry in the "Your Story" narrative decisions log.
 * Built from VQuestManager::DecisionFlags and a static title/chapter map in C++.
 * Blueprint renders the entry as a read-only row with title, choice text, and chapter badge.
 *
 * WHY READ-ONLY
 * ─────────────
 * The GDD explicitly states: narrative choices are permanent and cannot be reversed.
 * This widget shows what was chosen — it is NOT an undo interface.
 */
USTRUCT(BlueprintType)
struct FVNarrativeChoiceEntry
{
    GENERATED_BODY()

    /**
     * Short title shown at the top of the row (e.g. "Missing Miller").
     * Hardcoded in C++ from the decision map — no DataAsset needed.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative Log")
    FText DecisionTitle;

    /**
     * The text of the choice the player actually made.
     * Resolved from the flag value using the decision-specific label table in .cpp.
     * Defaults to "Unknown" when the flag has no matching label.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative Log")
    FText ChoiceText;

    /**
     * The story chapter this decision was made in (0 = Prologue, 1–8 = chapters).
     * Blueprint uses this for chapter-badge rendering and chronological ordering.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative Log")
    int32 ChapterIndex = 0;

    /** The decision flag ID. Blueprint uses this for future tooltip lookup. */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative Log")
    FName DecisionFlagID;

    /**
     * True if the flag was set (non-zero value in DecisionFlags).
     * Unset entries still appear in the log but are shown as a "Not yet decided" placeholder.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative Log")
    bool bFlagIsSet = false;
};

// ─────────────────────────────────────────────────────────────────────────────
// WIDGET
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UVNarrativeChoicesLogWidget
 *
 * "Your Story" panel in the pause menu. Shows 6 major narrative decisions in
 * chronological chapter order, read-only. Opened from the pause menu's
 * "Your Story" button; closed via CloseChoicesLog().
 *
 * Also shows a True Ending seal icon whose state reflects whether the player
 * currently holds Kael's Ember (item_kaels_ember). No spoiler text is shown —
 * only the sealed/unsealed visual state of the Sevenfold sigil.
 *
 * DATA FLOW
 * ──────────
 * OpenChoicesLog() → reads 6 decision flags from VQuestManager → resolves labels
 *   from the static decision map → reads Kael's Ember state from VInventoryComponent
 *   → fires OnChoicesReady(Entries, bTrueEndingEligible).
 *
 * CloseChoicesLog() → fires OnChoicesLogClosed; Blueprint removes from viewport.
 *
 * Widget Z-order: NarrativeLogWidgetZOrder (60).
 * Phase 84 — Quest Journal, Narrative Log
 * GDD reference: §§ 11.2, 5.1 — Decision Flags, Quest System
 */
UCLASS(Abstract)
class VGAME_API UVNarrativeChoicesLogWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;


    // ─────────────────────────────────────────────────────────────────────
    // LIFECYCLE
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the log: read the 6 decision flags and True Ending state, then fire
     * OnChoicesReady. Must be called before AddToViewport.
     *
     * @param PlayerInv  The protagonist's inventory component, used to check
     *                   for Kael's Ember. Pass nullptr to skip the seal icon.
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative Log")
    void OpenChoicesLog(UVInventoryComponent* PlayerInv);

    /**
     * Close the log and fire OnChoicesLogClosed.
     * Blueprint plays the close animation then calls RemoveFromParent.
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative Log")
    void CloseChoicesLog();


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT EVENTS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fired by OpenChoicesLog() after all entries are resolved.
     * Blueprint renders the 6 rows and sets the seal icon state.
     *
     * @param Entries              All 6 narrative choice rows (may include unset placeholders).
     * @param bTrueEndingEligible  True = show unsealed sigil; False = sealed sigil.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Narrative Log")
    void OnChoicesReady(const TArray<FVNarrativeChoiceEntry>& Entries,
                        bool bTrueEndingEligible);

    /**
     * Fired by CloseChoicesLog().
     * Blueprint plays the close animation then calls RemoveFromParent.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Narrative Log")
    void OnChoicesLogClosed();


private:

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Build a FVNarrativeChoiceEntry for the given decision flag ID.
     * Reads the flag value from VQuestManager and resolves the label from the
     * static decision map. Returns a "not yet decided" placeholder if unset.
     */
    FVNarrativeChoiceEntry BuildChoiceEntry(UVQuestManager* QuestMgr,
                                             FName FlagID) const;

    // Cached quest manager reference — set in NativeConstruct.
    UPROPERTY()
    TObjectPtr<UVQuestManager> CachedQuestMgr;
};
