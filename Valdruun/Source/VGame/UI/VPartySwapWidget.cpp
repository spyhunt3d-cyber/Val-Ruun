#include "UI/VPartySwapWidget.h"
#include "UI/VCompanionCardWidget.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VCompanionDisplayData.h"
#include "Companions/VTacticalAdvisorSystem.h"   // Phase 72 — zone advisory context
#include "VGameConstants.h"
#include "Engine/GameInstance.h"


// ─────────────────────────────────────────────────────────────────────────────
// UVPartySwapWidget  -  Open / Close
// ─────────────────────────────────────────────────────────────────────────────

void UVPartySwapWidget::OpenSwapScreen()
{
    // Validate that the card widget class has been set in the Blueprint subclass.
    if (!IsValid(CompanionCardWidgetClass))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPartySwapWidget::OpenSwapScreen  -  CompanionCardWidgetClass is not set. "
                 "Assign it in the BP_VPartySwapWidget class defaults."));
        return;
    }

    const UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPartySwapWidget::OpenSwapScreen  -  GameInstance is null."));
        return;
    }

    UVCompanionManager* CompMgr = GI->GetSubsystem<UVCompanionManager>();
    if (!IsValid(CompMgr))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPartySwapWidget::OpenSwapScreen  -  VCompanionManager subsystem not found."));
        return;
    }

    // Snapshot the current active party  -  used to diff on Confirm and revert on Cancel.
    OriginalActiveParty = CompMgr->GetActiveParty();
    PendingActiveParty  = OriginalActiveParty;

    // Reset selection state from any previous open.
    bHasPendingSelection = false;
    SelectedCompanionID  = NAME_None;
    AllCards.Empty();

    // Build card lists for the Blueprint event.
    TArray<UVCompanionCardWidget*> ActiveCards;
    TArray<UVCompanionCardWidget*> BenchCards;

    // Define the full ordered list of all 8 companion IDs (GDD § 12, in recruitment order).
    // All companion IDs must match VCompanionIDs namespace.
    // We iterate this full list so unrecruited companions always appear in the bench panel.
    const TArray<FName> AllCompanionIDs =
    {
        FName("Keth"),
        FName("Seriva"),
        FName("Voss"),
        FName("Sylara"),
        FName("Cassin"),
        FName("Talvara"),
        FName("Essa"),
        FName("Davan")
    };

    // Build cards for each companion in recruitment order.
    for (const FName& CID : AllCompanionIDs)
    {
        // Determine the card state for this companion.
        EVCompanionCardState State;
        if (CompMgr->IsInParty(CID))
        {
            State = EVCompanionCardState::Active;
        }
        else if (CompMgr->IsRecruited(CID))
        {
            State = EVCompanionCardState::Benched;
        }
        else
        {
            State = EVCompanionCardState::Unrecruited;
        }

        UVCompanionCardWidget* Card = CreateCompanionCard(CID, State);
        if (!IsValid(Card))
        {
            // Error already logged in CreateCompanionCard. Continue to show other companions.
            continue;
        }

        // Register in the card lookup map for fast state updates after swaps.
        AllCards.Add(CID, Card);

        // Bind the card's click delegate back to this widget so HandleCardClicked()
        // is called whenever the player clicks any card.
        Card->OnCardClicked.AddDynamic(this, &UVPartySwapWidget::HandleCardClicked);

        // Sort into active vs bench lists for the Blueprint event parameter.
        if (State == EVCompanionCardState::Active)
        {
            ActiveCards.Add(Card);
        }
        else
        {
            BenchCards.Add(Card);
        }
    }

    // Notify Blueprint with the built card arrays so it can place them in the UI panels.
    OnSwapScreenOpened(ActiveCards, BenchCards);
}

void UVPartySwapWidget::ConfirmSwap()
{
    const UGameInstance* GI = GetGameInstance();
    if (!IsValid(GI))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPartySwapWidget::ConfirmSwap  -  GameInstance is null. Swap not applied."));
        return;
    }

    UVCompanionManager* CompMgr = GI->GetSubsystem<UVCompanionManager>();
    if (!IsValid(CompMgr))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPartySwapWidget::ConfirmSwap  -  VCompanionManager not found. Swap not applied."));
        return;
    }

    // Diff PendingActiveParty against OriginalActiveParty.
    // Companions in Original but not in Pending must be removed.
    // Companions in Pending but not in Original must be added.
    // This avoids redundant calls and handles the case where nothing changed.

    // Remove companions who were in the original party but aren't in the pending party.
    for (const FName& OriginalID : OriginalActiveParty)
    {
        if (!PendingActiveParty.Contains(OriginalID))
        {
            CompMgr->RemoveFromParty(OriginalID);
        }
    }

    // Add companions who are in the pending party but weren't in the original party.
    for (const FName& PendingID : PendingActiveParty)
    {
        if (!OriginalActiveParty.Contains(PendingID))
        {
            CompMgr->AddToParty(PendingID);
        }
    }

    // Fire Blueprint event so it can run the "confirm" animation and close the screen.
    OnSwapConfirmed();

    CloseSwapScreen();
}

void UVPartySwapWidget::CancelSwap()
{
    // No changes to apply  -  just close and notify Blueprint.
    OnSwapCancelled();

    CloseSwapScreen();
}


// ─────────────────────────────────────────────────────────────────────────────
// UVPartySwapWidget  -  Swap Interaction
// ─────────────────────────────────────────────────────────────────────────────

void UVPartySwapWidget::HandleCardClicked(FName ClickedCompanionID)
{
    // Look up the clicked card to check if it can participate in a swap.
    TObjectPtr<UVCompanionCardWidget>* ClickedCardPtr = AllCards.Find(ClickedCompanionID);
    if (!ClickedCardPtr || !IsValid(*ClickedCardPtr))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVPartySwapWidget::HandleCardClicked  -  No card found for companion '%s'."),
            *ClickedCompanionID.ToString());
        return;
    }

    const UVCompanionCardWidget* ClickedCard = *ClickedCardPtr;

    // Unrecruited cards cannot participate in swaps  -  ignore clicks on them.
    if (!ClickedCard->CanBeSwapped())
    {
        return;
    }

    if (!bHasPendingSelection)
    {
        // FIRST CLICK  -  select this card.
        bHasPendingSelection = true;
        SelectedCompanionID  = ClickedCompanionID;

        // Update the card's visual selection state.
        if (UVCompanionCardWidget* MutableCard = *ClickedCardPtr)
        {
            MutableCard->SetSelected(true);
        }

        // Notify Blueprint to highlight the card (selection ring etc.).
        OnCardSelected(ClickedCompanionID);
    }
    else
    {
        // SECOND CLICK  -  attempt the swap between the selected card and this one.
        if (ClickedCompanionID == SelectedCompanionID)
        {
            // Clicking the already-selected card deselects it.
            ClearSelection();
            return;
        }

        // Perform the swap in the pending state.
        TrySwapCompanions(SelectedCompanionID, ClickedCompanionID);

        // Clear selection after the swap so the player starts fresh for next move.
        ClearSelection();
    }
}

void UVPartySwapWidget::HandleDragDrop(FName DraggedCompanionID,
                                        FName TargetCompanionID,
                                        bool bDroppedOnEmptySlot)
{
    // Empty active slot drop  -  move the dragged companion to that slot if possible.
    if (bDroppedOnEmptySlot)
    {
        // Pass NAME_None as the target, TrySwapCompanions handles empty-slot logic.
        TrySwapCompanions(DraggedCompanionID, NAME_None);
        return;
    }

    // Normal companion-on-companion drop  -  swap them.
    if (!TargetCompanionID.IsNone())
    {
        TrySwapCompanions(DraggedCompanionID, TargetCompanionID);
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// UVPartySwapWidget  -  Zone Intelligence Context (Phase 72)
// ─────────────────────────────────────────────────────────────────────────────

void UVPartySwapWidget::SetZoneAdvisoryContext(FName ZoneID)
{
    // Cache the zone so GetAdvisoryZoneID() can be read after this call
    // and during OpenSwapScreen() when card suitability is evaluated.
    AdvisoryZoneID = ZoneID;

    if (ZoneID.IsNone())
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVPartySwapWidget::SetZoneAdvisoryContext  -  ZoneID is None. "
                 "Advisory badges will be hidden on all companion cards."));
        OnAdvisoryContextUnavailable();
        return;
    }

    // Fetch recommendations from VTacticalAdvisorSystem.
    const UGameInstance* GI = GetGameInstance();
    UVTacticalAdvisorSystem* Advisor = GI
        ? GI->GetSubsystem<UVTacticalAdvisorSystem>()
        : nullptr;

    if (!Advisor)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVPartySwapWidget::SetZoneAdvisoryContext  -  VTacticalAdvisorSystem not found. "
                 "Advisory context unavailable."));
        OnAdvisoryContextUnavailable();
        return;
    }

    // If the zone has no ThreatData (safe city, hub), suppress advisory display.
    if (!Advisor->GetZoneThreatData(ZoneID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("UVPartySwapWidget::SetZoneAdvisoryContext  -  No ThreatData for zone '%s'. "
                 "Advisory context unavailable (safe zone)."),
            *ZoneID.ToString());
        OnAdvisoryContextUnavailable();
        return;
    }

    // Zone has threat data — fetch companion recommendations and fire the context event.
    const TArray<FVCompanionRecommendation> Recommendations =
        Advisor->GetRecommendedCompanions(ZoneID);

    UE_LOG(LogTemp, Log,
        TEXT("UVPartySwapWidget::SetZoneAdvisoryContext  -  Advisory context set for zone '%s'. "
             "%d companion recommendation(s)."),
        *ZoneID.ToString(), Recommendations.Num());

    OnAdvisoryContextSet(ZoneID, Recommendations);
}


// ─────────────────────────────────────────────────────────────────────────────
// UVPartySwapWidget  -  State Queries
// ─────────────────────────────────────────────────────────────────────────────

bool UVPartySwapWidget::HasPendingChanges() const
{
    // Compare PendingActiveParty with OriginalActiveParty.
    // Order doesn't matter  -  we check containment both ways.
    if (PendingActiveParty.Num() != OriginalActiveParty.Num())
    {
        return true;
    }

    for (const FName& PendingID : PendingActiveParty)
    {
        if (!OriginalActiveParty.Contains(PendingID))
        {
            return true;
        }
    }

    return false;
}


// ─────────────────────────────────────────────────────────────────────────────
// UVPartySwapWidget  -  Internal Helpers
// ─────────────────────────────────────────────────────────────────────────────

UVCompanionCardWidget* UVPartySwapWidget::CreateCompanionCard(FName InCompanionID,
                                                               EVCompanionCardState InCardState)
{
    if (!IsValid(CompanionCardWidgetClass))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPartySwapWidget::CreateCompanionCard  -  CompanionCardWidgetClass not set."));
        return nullptr;
    }

    // Retrieve the display data asset for this companion.
    TObjectPtr<UVCompanionDisplayData>* DisplayDataPtr = DisplayDataAssets.Find(InCompanionID);
    UVCompanionDisplayData* DisplayData = (DisplayDataPtr ? DisplayDataPtr->Get() : nullptr);

    if (!IsValid(DisplayData))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPartySwapWidget::CreateCompanionCard  -  No DisplayData asset found for '%s'. "
                 "Assign it in DisplayDataAssets on BP_VPartySwapWidget."),
            *InCompanionID.ToString());
        // Still create the card  -  it will show an empty state rather than crashing.
    }

    // CreateWidget<> allocates the widget. It will be placed in the UMG hierarchy by Blueprint.
    UVCompanionCardWidget* Card = CreateWidget<UVCompanionCardWidget>(this, CompanionCardWidgetClass);
    if (!IsValid(Card))
    {
        UE_LOG(LogTemp, Error,
            TEXT("UVPartySwapWidget::CreateCompanionCard  -  CreateWidget failed for companion '%s'."),
            *InCompanionID.ToString());
        return nullptr;
    }

    // Initialize the card now that it's created.
    Card->InitializeCard(InCompanionID, DisplayData, InCardState);

    return Card;
}

void UVPartySwapWidget::TrySwapCompanions(FName CompanionA, FName CompanionB)
{
    // Determine current states for both companions in the PENDING party,
    // not the live VCompanionManager (changes haven't been confirmed yet).
    const bool bAIsActive  = PendingActiveParty.Contains(CompanionA);
    const bool bBIsActive  = CompanionB.IsNone() ? false : PendingActiveParty.Contains(CompanionB);
    const bool bBIsEmpty   = CompanionB.IsNone(); // Empty active slot was the drop target.

    // ── Scenario: A is Benched, B is an empty active slot ─────────────────
    if (!bAIsActive && bBIsEmpty)
    {
        // Only possible if the party has fewer than MaxActiveCompanions companions.
        if (PendingActiveParty.Num() < ValdruunConstants::MaxActiveCompanions)
        {
            PendingActiveParty.Add(CompanionA);

            // Update card state: A moves from bench to active.
            if (TObjectPtr<UVCompanionCardWidget>* CardA = AllCards.Find(CompanionA))
            {
                if (IsValid(*CardA))
                {
                    (*CardA)->SetCardState(EVCompanionCardState::Active);
                }
            }

            OnPendingSwapOccurred(CompanionA, NAME_None);
        }
        // If the party is already full, do nothing (the player must remove someone first).
        return;
    }

    // ── Scenario: A is Active, B is an empty slot  -  should not happen (no empty slot) ─
    // (If A is active and B is empty, it means someone dragged to a region with no companion,
    //  which is not a valid operation in the current layout. Ignore it.)
    if (bAIsActive && bBIsEmpty)
    {
        return;
    }

    // ── Scenario: A is Active, B is Benched → B takes A's slot; A goes to bench ────────
    if (bAIsActive && !bBIsActive)
    {
        PendingActiveParty.Remove(CompanionA);
        PendingActiveParty.Add(CompanionB);

        if (TObjectPtr<UVCompanionCardWidget>* CardA = AllCards.Find(CompanionA))
        {
            if (IsValid(*CardA)) { (*CardA)->SetCardState(EVCompanionCardState::Benched); }
        }
        if (TObjectPtr<UVCompanionCardWidget>* CardB = AllCards.Find(CompanionB))
        {
            if (IsValid(*CardB)) { (*CardB)->SetCardState(EVCompanionCardState::Active); }
        }

        OnPendingSwapOccurred(CompanionA, CompanionB);
        return;
    }

    // ── Scenario: A is Benched, B is Active → A takes B's slot; B goes to bench ─────────
    if (!bAIsActive && bBIsActive)
    {
        PendingActiveParty.Remove(CompanionB);
        PendingActiveParty.Add(CompanionA);

        if (TObjectPtr<UVCompanionCardWidget>* CardA = AllCards.Find(CompanionA))
        {
            if (IsValid(*CardA)) { (*CardA)->SetCardState(EVCompanionCardState::Active); }
        }
        if (TObjectPtr<UVCompanionCardWidget>* CardB = AllCards.Find(CompanionB))
        {
            if (IsValid(*CardB)) { (*CardB)->SetCardState(EVCompanionCardState::Benched); }
        }

        OnPendingSwapOccurred(CompanionA, CompanionB);
        return;
    }

    // ── Scenario: Both are Active → swap their visual slots (both stay active) ───────────
    // PendingActiveParty is order-independent for party membership; the slot positions
    // are a Blueprint/visual concern. We just fire the event  -  card positions are
    // handled by Blueprint's OnPendingSwapOccurred() animation.
    if (bAIsActive && bBIsActive)
    {
        // No change to PendingActiveParty membership  -  both stay in it.
        // Only visual slot positions change; Blueprint handles the animation.
        OnPendingSwapOccurred(CompanionA, CompanionB);
        return;
    }

    // ── Scenario: Both are Benched ────────────────────────────────────────────────────────
    // If the party isn't full: move A to an active slot (A is the initiator).
    // If the party IS full: no-op (player must remove an active companion first).
    if (!bAIsActive && !bBIsActive)
    {
        if (PendingActiveParty.Num() < ValdruunConstants::MaxActiveCompanions)
        {
            PendingActiveParty.Add(CompanionA);

            if (TObjectPtr<UVCompanionCardWidget>* CardA = AllCards.Find(CompanionA))
            {
                if (IsValid(*CardA)) { (*CardA)->SetCardState(EVCompanionCardState::Active); }
            }

            OnPendingSwapOccurred(CompanionA, NAME_None);
        }
    }
}

void UVPartySwapWidget::ClearSelection()
{
    if (!bHasPendingSelection)
    {
        return;
    }

    // Deselect the card that was highlighted.
    if (!SelectedCompanionID.IsNone())
    {
        if (TObjectPtr<UVCompanionCardWidget>* CardPtr = AllCards.Find(SelectedCompanionID))
        {
            if (IsValid(*CardPtr))
            {
                (*CardPtr)->SetSelected(false);
            }
        }
    }

    bHasPendingSelection = false;
    SelectedCompanionID  = NAME_None;

    // Notify Blueprint to clear any selection highlight visuals.
    OnSelectionCleared();
}

void UVPartySwapWidget::CloseSwapScreen()
{
    // Unbind card click delegates before removal to avoid stale callbacks.
    for (auto& Pair : AllCards)
    {
        if (IsValid(Pair.Value))
        {
            Pair.Value->OnCardClicked.RemoveAll(this);
        }
    }

    AllCards.Empty();

    // Remove this widget from the viewport. Blueprint's OnSwapConfirmed or
    // OnSwapCancelled event handlers may also call RemoveFromParent  -  that's safe,
    // as RemoveFromParent is idempotent.
    RemoveFromParent();
}
