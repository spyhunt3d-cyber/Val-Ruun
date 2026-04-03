#include "VFormationWidget.h"

#include "VGameConstants.h"
#include "Spawning/VEncounterData.h"
#include "VFormationSlotWidget.h"
#include "Companions/VCompanionManager.h"
#include "Companions/VCompanionDisplayData.h"
#include "Characters/VBaseCharacter.h"
#include "Characters/VProtagonist.h"
#include "Progression/VExperienceManager.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"


// =============================================================================
// SCREEN LIFECYCLE
// =============================================================================

void UVFormationWidget::OpenFormationScreen(UVEncounterData* EncounterData)
{
    // Cache the encounter reference (may be null when opened from pause menu).
    CachedEncounterData = EncounterData;

    // Start with no selection and focus on the protagonist column in Vanguard.
    SelectedColumn = INDEX_NONE;
    FocusedRow     = EVBattleRow::Vanguard;
    FocusedColumn  = 0;
    bScreenReady   = false;

    // Initialize the slot grid storage.  We support up to FormationRowCount ×
    // FormationPartySize = 9 slots. Pre-fill with nullptr so GetSlotWidget()
    // can safely index into the array before all slots are registered.
    SlotGrid.SetNum(
        ValdruunConstants::FormationRowCount * ValdruunConstants::FormationPartySize);

    // Read the active party and build PendingFormation from their current rows.
    BuildFormationFromActiveParty();

    bScreenReady = true;

    // Notify Blueprint to create and position all 9 slot widgets, then call
    // RegisterSlotWidget() for each one.  Blueprint should also call
    // RefreshSlotsForColumn() (or individually SetOccupant/ClearOccupant) after
    // registration to show the portrait cards.
    OnFormationScreenOpened(PendingFormation);
}

void UVFormationWidget::ConfirmFormation()
{
    if (!bScreenReady)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFormationWidget::ConfirmFormation  -  screen not ready. "
                    "Call OpenFormationScreen first."));
        return;
    }

    // Write the pending row assignments onto the character actors.
    CommitFormationToCharacters();

    // Let VEncounterManager (or the pause-menu Blueprint) know it can proceed.
    OnFormationConfirmed.Broadcast();
}

void UVFormationWidget::SkipFormation()
{
    // Apply the GDD default layout so the encounter still has valid rows,
    // even if the player never touched the formation screen.
    ApplyDefaultFormation();

    // Write those defaults to the character actors.
    CommitFormationToCharacters();

    OnFormationSkipped.Broadcast();
}

void UVFormationWidget::CancelFormation()
{
    // Cancel does NOT commit  -  we discard PendingFormation and leave
    // character BattleRow fields untouched.
    ClearSelection();
    OnFormationCancelled.Broadcast();
}


// =============================================================================
// GRID SLOT REGISTRATION
// =============================================================================

void UVFormationWidget::RegisterSlotWidget(
    UVFormationSlotWidget* InSlot, EVBattleRow Row, int32 Column)
{
    if (!InSlot)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFormationWidget::RegisterSlotWidget  -  null slot passed "
                    "(Row=%d, Col=%d). Ignoring."),
               static_cast<int32>(Row), Column);
        return;
    }

    if (Column < 0 || Column >= ValdruunConstants::FormationPartySize)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFormationWidget::RegisterSlotWidget  -  column %d out of range [0, %d). "
                    "Ignoring."),
               Column, ValdruunConstants::FormationPartySize);
        return;
    }

    // Compute the flat array index: Row 0 (Vanguard) × PartySize + Column.
    const int32 GridIndex =
        (static_cast<int32>(Row) * ValdruunConstants::FormationPartySize) + Column;

    if (!SlotGrid.IsValidIndex(GridIndex))
    {
        UE_LOG(LogTemp, Error,
               TEXT("VFormationWidget::RegisterSlotWidget  -  grid index %d out of range "
                    "(Row=%d, Col=%d). SlotGrid.Num()=%d."),
               GridIndex, static_cast<int32>(Row), Column, SlotGrid.Num());
        return;
    }

    // Initialize the slot's identity so it knows its own coordinates.
    InSlot->InitializeSlot(Row, Column);

    // Bind to the slot's click delegate so this widget handles all swap logic.
    InSlot->OnSlotClicked.AddDynamic(this, &UVFormationWidget::HandleSlotClicked);

    SlotGrid[GridIndex] = InSlot;

    // Populate it immediately based on PendingFormation.
    RefreshSlotsForColumn(Column);
}


// =============================================================================
// INTERACTION  -  CLICK PATH
// =============================================================================

void UVFormationWidget::HandleSlotClicked(EVBattleRow Row, int32 Column, FName CharacterID)
{
    if (!bScreenReady)
    {
        return;
    }

    // Case 1: The clicked slot is already selected  -  deselect it.
    if (SelectedColumn == Column && SelectedRow == Row)
    {
        ClearSelection();
        return;
    }

    // Case 2: A slot is already selected in the SAME column  -  attempt a row move.
    if (SelectedColumn == Column && SelectedColumn != INDEX_NONE)
    {
        // Move the character from the selected row to the clicked row.
        // If the target row is occupied, the two characters swap.
        MoveCharacterToRow(Column, SelectedRow, Row);
        ClearSelection();
        return;
    }

    // Case 3: Nothing is selected yet, and the clicked slot is occupied  -  select it.
    if (SelectedColumn == INDEX_NONE && CharacterID != NAME_None)
    {
        ClearSelection();   // safety  -  ensures no stale selection state

        SelectedColumn = Column;
        SelectedRow    = Row;

        UVFormationSlotWidget* Slot = GetSlotWidget(Row, Column);
        if (Slot)
        {
            Slot->SetSelected(true);
        }
        return;
    }

    // Case 4: A slot in a different column was clicked. Columns are fixed per
    // character (protagonist is always column 0, companions keep their column).
    // Cross-column swaps are not allowed  -  do nothing.
    if (SelectedColumn != INDEX_NONE && SelectedColumn != Column)
    {
        UE_LOG(LogTemp, Verbose,
               TEXT("VFormationWidget::HandleSlotClicked  -  cross-column click ignored "
                    "(selected col %d, clicked col %d). Columns are fixed."),
               SelectedColumn, Column);
        return;
    }

    // Case 5: Clicked an empty slot with nothing selected  -  ignore.
}

void UVFormationWidget::HandleDragDrop(
    int32 Column, EVBattleRow SourceRow, EVBattleRow TargetRow)
{
    if (!bScreenReady)
    {
        return;
    }

    if (SourceRow == TargetRow)
    {
        // Dropped back onto the same row  -  no change needed.
        return;
    }

    if (Column < 0 || Column >= ValdruunConstants::FormationPartySize)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFormationWidget::HandleDragDrop  -  column %d out of range."),
               Column);
        return;
    }

    // Drag-and-drop is just a row move  -  same logic as the click path.
    MoveCharacterToRow(Column, SourceRow, TargetRow);
    ClearSelection();
}


// =============================================================================
// INTERACTION  -  DIRECTIONAL INPUT
// =============================================================================

void UVFormationWidget::MoveFocusByDelta(int32 DeltaRow, int32 DeltaColumn)
{
    // Compute new row index with wrap-around.
    const int32 NumRows    = ValdruunConstants::FormationRowCount;
    const int32 NumColumns = ValdruunConstants::FormationPartySize;

    const int32 CurrentRowIndex = static_cast<int32>(FocusedRow);
    const int32 NewRowIndex     = ((CurrentRowIndex + DeltaRow) % NumRows + NumRows) % NumRows;

    // Wrap column with the same pattern.
    const int32 NewColumn =
        ((FocusedColumn + DeltaColumn) % NumColumns + NumColumns) % NumColumns;

    FocusedRow    = static_cast<EVBattleRow>(NewRowIndex);
    FocusedColumn = NewColumn;

    // Notify Blueprint to move the focus ring.
    OnFocusCellChanged(FocusedRow, FocusedColumn);
}

void UVFormationWidget::ConfirmFocusedSlot()
{
    if (!bScreenReady)
    {
        return;
    }

    // Get the occupant ID at the focused cell so HandleSlotClicked has
    // accurate information about whether the slot is occupied.
    const int32 EntryIndex = GetEntryIndexForColumn(FocusedColumn);
    FName OccupantID = NAME_None;

    if (EntryIndex != INDEX_NONE &&
        PendingFormation[EntryIndex].AssignedRow == FocusedRow)
    {
        OccupantID = PendingFormation[EntryIndex].CharacterID;
    }

    HandleSlotClicked(FocusedRow, FocusedColumn, OccupantID);
}


// =============================================================================
// PRIVATE  -  FORMATION BUILDING
// =============================================================================

void UVFormationWidget::BuildFormationFromActiveParty()
{
    PendingFormation.Empty();

    // ── Protagonist (always column 0) ──────────────────────────────────────
    // The protagonist is accessed via the Player Controller's possessed pawn.
    APlayerController* PC = GetOwningPlayer();
    if (!PC)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VFormationWidget::BuildFormationFromActiveParty  -  no PlayerController. "
                    "Cannot build formation."));
        ApplyDefaultFormation();
        return;
    }

    AVProtagonist* Protagonist = Cast<AVProtagonist>(PC->GetPawn());
    if (!Protagonist)
    {
        UE_LOG(LogTemp, Error,
               TEXT("VFormationWidget::BuildFormationFromActiveParty  -  pawn is not "
                    "AVProtagonist. Cannot build formation."));
        ApplyDefaultFormation();
        return;
    }

    FVFormationEntry ProtagonistEntry;
    ProtagonistEntry.CharacterID     = FName("Protagonist");
    ProtagonistEntry.bIsProtagonist  = true;

    // DisplayName: shadow protagonists have no name yet; use a placeholder.
    if (Protagonist->bIsShadow)
    {
        ProtagonistEntry.DisplayName = NSLOCTEXT("Formation", "ShadowName", "???");
    }
    else
    {
        ProtagonistEntry.DisplayName = Protagonist->DisplayName;
    }

    // Portrait: null for shadow state  -  Blueprint shows silhouette placeholder.
    ProtagonistEntry.PortraitTexture = nullptr;

    // Current row assignment and class from the protagonist.
    // VProtagonist stores the chosen class as ChosenClass (set during character creation).
    ProtagonistEntry.AssignedRow    = Protagonist->BattleRow;
    ProtagonistEntry.CharacterClass = Protagonist->ChosenClass;

    PendingFormation.Add(ProtagonistEntry);

    // ── Active Companions (columns 1 and 2) ────────────────────────────────
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        // Protagonist-only party  -  already added above.
        return;
    }

    UVCompanionManager* CompMgr =
        GI->GetSubsystem<UVCompanionManager>();

    if (!CompMgr)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFormationWidget::BuildFormationFromActiveParty  -  "
                    "VCompanionManager not found. Formation will show protagonist only."));
        return;
    }

    UVExperienceManager* ExpMgr =
        GI->GetSubsystem<UVExperienceManager>();

    // Build one entry per active companion (max FormationPartySize - 1 = 2).
    const TArray<FName> ActiveParty = CompMgr->GetActiveParty();
    const int32 MaxCompanions =
        FMath::Min(ActiveParty.Num(),
                   ValdruunConstants::FormationPartySize - 1);   // -1 for protagonist

    for (int32 i = 0; i < MaxCompanions; ++i)
    {
        const FName CompanionID = ActiveParty[i];

        FVFormationEntry CompEntry;
        CompEntry.CharacterID    = CompanionID;
        CompEntry.bIsProtagonist = false;

        // Get display data for portrait and class type.
        UVCompanionDisplayData* DisplayData =
            CompMgr->GetCompanionDisplayData(CompanionID);

        if (DisplayData)
        {
            CompEntry.DisplayName    = DisplayData->DisplayName;
            CompEntry.CharacterClass = DisplayData->Class;

            // Use the "neutral" portrait key for the formation screen.
            UTexture2D* Portrait = DisplayData->PortraitTextures.Contains("neutral")
                ? DisplayData->PortraitTextures["neutral"].Get()
                : nullptr;
            CompEntry.PortraitTexture = Portrait;
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("VFormationWidget::BuildFormationFromActiveParty  -  no display "
                        "data for companion '%s'. Name and portrait will be empty."),
                   *CompanionID.ToString());
            CompEntry.DisplayName = FText::FromName(CompanionID);
        }

        // Get the companion actor's current BattleRow if registered.
        if (ExpMgr)
        {
            AVBaseCharacter* CompActor =
                ExpMgr->GetRegisteredCharacter(CompanionID);
            if (CompActor)
            {
                CompEntry.AssignedRow = CompActor->BattleRow;
            }
            else
            {
                // Companion actor not registered  -  use default row for their column.
                // Companion 0 → Mid, Companion 1 → Rearguard (GDD default formation).
                CompEntry.AssignedRow = (i == 0)
                    ? EVBattleRow::Mid
                    : EVBattleRow::Rearguard;
            }
        }

        PendingFormation.Add(CompEntry);
    }
}

void UVFormationWidget::ApplyDefaultFormation()
{
    // GDD § 3.3 default: Protagonist=Vanguard, Companion0=Mid, Companion1=Rearguard.
    // If PendingFormation is empty (error state), we still write the defaults so
    // CommitFormationToCharacters() has something valid to read.

    for (int32 i = 0; i < PendingFormation.Num(); ++i)
    {
        switch (i)
        {
            case 0:
                PendingFormation[i].AssignedRow = EVBattleRow::Vanguard;
                break;
            case 1:
                PendingFormation[i].AssignedRow = EVBattleRow::Mid;
                break;
            case 2:
                PendingFormation[i].AssignedRow = EVBattleRow::Rearguard;
                break;
            default:
                PendingFormation[i].AssignedRow = EVBattleRow::Rearguard;
                break;
        }
    }
}

void UVFormationWidget::CommitFormationToCharacters()
{
    UGameInstance* GI = GetGameInstance();
    UVExperienceManager* ExpMgr =
        GI ? GI->GetSubsystem<UVExperienceManager>() : nullptr;

    APlayerController* PC = GetOwningPlayer();

    for (const FVFormationEntry& Entry : PendingFormation)
    {
        if (Entry.bIsProtagonist)
        {
            // Write directly to the protagonist pawn.
            if (PC)
            {
                AVProtagonist* Protagonist = Cast<AVProtagonist>(PC->GetPawn());
                if (Protagonist)
                {
                    Protagonist->BattleRow = Entry.AssignedRow;
                }
            }
        }
        else
        {
            // Write to the companion actor via the experience registry.
            if (ExpMgr)
            {
                AVBaseCharacter* CompActor =
                    ExpMgr->GetRegisteredCharacter(Entry.CharacterID);
                if (CompActor)
                {
                    CompActor->BattleRow = Entry.AssignedRow;
                }
                else
                {
                    UE_LOG(LogTemp, Warning,
                           TEXT("VFormationWidget::CommitFormationToCharacters  -  "
                                "companion '%s' not registered in VExperienceManager. "
                                "BattleRow not written."),
                           *Entry.CharacterID.ToString());
                }
            }
        }
    }
}


// =============================================================================
// PRIVATE  -  ROW MOVEMENT
// =============================================================================

void UVFormationWidget::MoveCharacterToRow(
    int32 Column, EVBattleRow FromRow, EVBattleRow ToRow)
{
    const int32 MovingIndex = GetEntryIndexForColumn(Column);
    if (MovingIndex == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFormationWidget::MoveCharacterToRow  -  no party member in column %d."),
               Column);
        return;
    }

    // Verify the moving character is actually in FromRow.
    if (PendingFormation[MovingIndex].AssignedRow != FromRow)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("VFormationWidget::MoveCharacterToRow  -  column %d character "
                    "is in row %d, not expected row %d. Move cancelled."),
               Column,
               static_cast<int32>(PendingFormation[MovingIndex].AssignedRow),
               static_cast<int32>(FromRow));
        return;
    }

    const FName MovedID = PendingFormation[MovingIndex].CharacterID;
    FName SwappedID     = NAME_None;

    // Check if any other character in the same column occupies ToRow.
    // (In this grid model each column has at most one character, but the column
    // is shared across all 3 rows  -  so "occupied" means AssignedRow == ToRow.)
    // Note: PendingFormation is indexed by party slot, not by row, so we just
    // check if the same MovingIndex already occupies ToRow; if not, the target
    // is empty (only one character per column in our model).
    //
    // Since each column has exactly one character, the destination row is always
    // empty  -  there is no swap possible within a column.  The character simply
    // moves from one row to another.  Cross-column swaps are blocked by
    // HandleSlotClicked (different column → ignored).

    PendingFormation[MovingIndex].AssignedRow = ToRow;

    UE_LOG(LogTemp, Verbose,
           TEXT("VFormationWidget: '%s' moved from row %d to row %d in column %d."),
           *MovedID.ToString(),
           static_cast<int32>(FromRow),
           static_cast<int32>(ToRow),
           Column);

    // Refresh the entire column's slot widgets to reflect the new row assignment.
    RefreshSlotsForColumn(Column);

    // Notify Blueprint for the slide animation.
    OnFormationRowChanged(MovedID, FromRow, ToRow, SwappedID);
}

void UVFormationWidget::RefreshSlotsForColumn(int32 Column)
{
    // Find which party member belongs to this column and what row they're in.
    const int32 EntryIndex = GetEntryIndexForColumn(Column);

    // Walk all three rows and either set the occupant or clear the slot.
    for (int32 RowInt = 0;
         RowInt < ValdruunConstants::FormationRowCount;
         ++RowInt)
    {
        const EVBattleRow RowEnum = static_cast<EVBattleRow>(RowInt);
        UVFormationSlotWidget* Slot = GetSlotWidget(RowEnum, Column);

        if (!Slot)
        {
            // Slot not yet registered (Blueprint hasn't called RegisterSlotWidget
            // for this cell yet). Skip  -  it will populate itself on registration.
            continue;
        }

        if (EntryIndex != INDEX_NONE &&
            PendingFormation[EntryIndex].AssignedRow == RowEnum)
        {
            // This row is where the character lives  -  show them.
            Slot->SetOccupant(PendingFormation[EntryIndex]);
        }
        else
        {
            // This row is empty for this column  -  show the placeholder card.
            Slot->ClearOccupant();
        }
    }
}


// =============================================================================
// PRIVATE  -  HELPERS
// =============================================================================

UVFormationSlotWidget* UVFormationWidget::GetSlotWidget(
    EVBattleRow Row, int32 Column) const
{
    const int32 GridIndex =
        (static_cast<int32>(Row) * ValdruunConstants::FormationPartySize) + Column;

    if (!SlotGrid.IsValidIndex(GridIndex))
    {
        return nullptr;
    }

    return SlotGrid[GridIndex].Get();
}

int32 UVFormationWidget::GetEntryIndexForColumn(int32 Column) const
{
    // PendingFormation is ordered by party slot: index 0 = protagonist (column 0),
    // index 1 = companion 1 (column 1), index 2 = companion 2 (column 2).
    // So the entry index equals the column index  -  if that entry exists.
    if (Column >= 0 && Column < PendingFormation.Num())
    {
        return Column;
    }

    return INDEX_NONE;
}

void UVFormationWidget::ClearSelection()
{
    if (SelectedColumn == INDEX_NONE)
    {
        return;
    }

    // Deselect the previously selected slot widget.
    UVFormationSlotWidget* PreviousSlot =
        GetSlotWidget(SelectedRow, SelectedColumn);
    if (PreviousSlot)
    {
        PreviousSlot->SetSelected(false);
    }

    SelectedColumn = INDEX_NONE;
}


// =============================================================================
// STATIC  -  CLASS RECOMMENDATION LOOKUP
// =============================================================================

EVBattleRow UVFormationWidget::GetRecommendedRowForClass(EVClassType ClassType)
{
    // Delegate to the slot widget's identical implementation so the recommendation
    // logic lives in one place. VFormationWidget exposes this as a BlueprintPure
    // for Blueprint row-header badge highlighting.
    return UVFormationSlotWidget::GetRecommendedRowForClass(ClassType);
}
