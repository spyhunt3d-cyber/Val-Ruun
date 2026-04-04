#include "VCombatRewardsWidget.h"

// VGameConstants  -  CombatRewardsGoldCountUpSeconds (1.5f), CombatRewardsSectionStaggerSeconds (0.3f),
// CombatRewardsSkipHoldSeconds (1.0f), CombatRewardsXPBarFillSeconds (1.2f).
#include "VGameConstants.h"


// =============================================================================
// LIFECYCLE
// =============================================================================

void UVCombatRewardsWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache VExperienceManager to avoid repeated subsystem lookups in CanDismiss().
    // CanDismiss() is polled every frame while the player holds the confirm button,
    // so we want this to be a fast pointer dereference rather than a subsystem search.
    UGameInstance* GI = GetGameInstance();
    if (GI)
    {
        CachedExpManager = GI->GetSubsystem<UVExperienceManager>();
        if (!CachedExpManager)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVCombatRewardsWidget::NativeConstruct  -  VExperienceManager subsystem not found. "
                     "Level-up dismiss gate in CanDismiss() will not function. "
                     "Ensure VExperienceManager is a registered UGameInstanceSubsystem."));
        }
    }
}

void UVCombatRewardsWidget::NativeDestruct()
{
    // Clear cached pointer to prevent stale access if the subsystem outlives this widget.
    CachedExpManager = nullptr;

    Super::NativeDestruct();
}


// =============================================================================
// ENTRY POINT
// =============================================================================

void UVCombatRewardsWidget::ShowRewardsScreen(const FVBattleStats& Stats,
                                               const TArray<FVLootResult>& LootResults,
                                               const TArray<FVCharacterXPData>& XPData)
{
    // Cache battle data for use throughout the section reveal sequence.
    CachedStats       = Stats;
    CachedLootResults = LootResults;

    // Separate XP data into active and benched groups (both receive 100% XP via BenchXPMultiplier).
    // The battle manager Blueprint marks bIsActive based on whether the character was
    // in the four-person active party (protagonist + up to 3 companions).
    ActiveXPData.Empty();
    BenchXPData.Empty();
    for (const FVCharacterXPData& CharData : XPData)
    {
        if (CharData.bIsActive)
        {
            ActiveXPData.Add(CharData);
        }
        else
        {
            BenchXPData.Add(CharData);
        }
    }

    // Sum gold and Unveiled Marks across all enemy loot results.
    // These are the targets for the count-up animations.
    CachedTotalGold = 0;
    CachedTotalUnveiledMarks = 0;
    for (const FVLootResult& Result : LootResults)
    {
        CachedTotalGold          += Result.GoldDropped;
        CachedTotalUnveiledMarks += Result.UnveiledMarksDropped;
    }

    // Reset all animation state from any prior screen run.
    CurrentSection         = EVRewardsSection::Victory;
    bAllSectionsComplete   = false;
    bSectionTimerRunning   = false;
    SectionStaggerCountdown = 0.0f;
    DisplayGold            = 0;
    bGoldCountUpActive     = false;
    GoldCountUpElapsed     = 0.0f;
    ActiveXPBarsCompleted  = 0;
    BenchXPBarsCompleted   = 0;
    SkipHoldProgress       = 0.0f;
    bSkipTriggered         = false;

    // Notify Blueprint to play the victory fanfare, show the header, and set up the screen.
    OnRewardsScreenOpened(Stats);

    // Reveal the Victory section and begin the stagger timer so Items follows shortly after.
    OnSectionRevealed(EVRewardsSection::Victory);
    StartSectionStagger();
}


// =============================================================================
// TICK
// =============================================================================

void UVCombatRewardsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Section stagger countdown  -  fires AdvanceSection when it expires.
    if (bSectionTimerRunning)
    {
        SectionStaggerCountdown -= InDeltaTime;
        if (SectionStaggerCountdown <= 0.0f)
        {
            bSectionTimerRunning = false;
            AdvanceSection();
        }
    }

    // Gold count-up  -  ticks independently of the section stagger.
    if (bGoldCountUpActive)
    {
        TickGoldCountUp(InDeltaTime);
    }
}


// =============================================================================
// PLAYER INPUT
// =============================================================================

void UVCombatRewardsWidget::NotifySkipHeld(float DeltaTime)
{
    // No-op if skip was already triggered or there is nothing left to skip.
    if (bSkipTriggered || bAllSectionsComplete)
    {
        return;
    }

    SkipHoldProgress += DeltaTime;

    // Trigger skip once the hold threshold is reached.
    if (SkipHoldProgress >= ValdruunConstants::CombatRewardsSkipHoldSeconds)
    {
        SkipAllAnimations();
    }
}

void UVCombatRewardsWidget::NotifySkipReleased()
{
    // Reset progress so the player must re-hold from zero.
    SkipHoldProgress = 0.0f;
}

void UVCombatRewardsWidget::TryDismiss()
{
    // Silently ignore dismiss requests while animations are still running
    // or while the player is confirming a level-up widget.
    if (!CanDismiss())
    {
        return;
    }

    // Tell Blueprint to play the close animation, then call RemoveFromParent().
    OnDismissConfirmed();
}

void UVCombatRewardsWidget::NotifyXPBarComplete(FName CharacterID)
{
    // Determine which group this character belongs to by scanning both arrays.
    const bool bFoundInActive = ActiveXPData.ContainsByPredicate(
        [CharacterID](const FVCharacterXPData& D) { return D.CharacterID == CharacterID; });

    if (bFoundInActive)
    {
        ActiveXPBarsCompleted++;

        UE_LOG(LogTemp, Verbose,
            TEXT("UVCombatRewardsWidget::NotifyXPBarComplete  -  active bar complete: '%s' (%d of %d)."),
            *CharacterID.ToString(), ActiveXPBarsCompleted, ActiveXPData.Num());

        // When all active bars finish, start the stagger before the bench section.
        if (AreAllActiveXPBarsComplete())
        {
            StartSectionStagger();
        }
    }
    else
    {
        // Verify the character is actually in the bench group before counting it.
        const bool bFoundInBench = BenchXPData.ContainsByPredicate(
            [CharacterID](const FVCharacterXPData& D) { return D.CharacterID == CharacterID; });

        if (!bFoundInBench)
        {
            // Unknown CharacterID  -  log a warning and take no action.
            UE_LOG(LogTemp, Warning,
                TEXT("UVCombatRewardsWidget::NotifyXPBarComplete  -  CharacterID '%s' not found in "
                     "active or bench XP data. Ignoring. Check that the battle manager Blueprint "
                     "provides correct CharacterIDs matching VExperienceManager registry keys."),
                *CharacterID.ToString());
            return;
        }

        BenchXPBarsCompleted++;

        UE_LOG(LogTemp, Verbose,
            TEXT("UVCombatRewardsWidget::NotifyXPBarComplete  -  bench bar complete: '%s' (%d of %d)."),
            *CharacterID.ToString(), BenchXPBarsCompleted, BenchXPData.Num());

        // When all bench bars finish, start the stagger before the battle stats section.
        if (AreAllBenchXPBarsComplete())
        {
            StartSectionStagger();
        }
    }
}


// =============================================================================
// QUERIES
// =============================================================================

bool UVCombatRewardsWidget::CanDismiss() const
{
    // All sections must have finished animating in.
    if (!bAllSectionsComplete)
    {
        return false;
    }

    // Block dismiss if a level-up confirmation widget is currently showing.
    // VExperienceManager queues level-up widgets automatically; the player must
    // confirm each before the rewards screen can be closed.
    if (CachedExpManager && CachedExpManager->IsDisplayingLevelUp())
    {
        return false;
    }

    return true;
}

float UVCombatRewardsWidget::GetSkipHoldProgress() const
{
    // Normalize into [0.0, 1.0] for Blueprint to drive a progress bar indicator.
    return FMath::Clamp(
        SkipHoldProgress / ValdruunConstants::CombatRewardsSkipHoldSeconds,
        0.0f,
        1.0f);
}


// =============================================================================
// SECTION MANAGEMENT
// =============================================================================

void UVCombatRewardsWidget::AdvanceSection()
{
    // Step forward to the next section.
    CurrentSection = GetNextSection(CurrentSection);

    // Notify Blueprint so it can animate the panel in.
    OnSectionRevealed(CurrentSection);

    // Handle section-specific startup logic.
    switch (CurrentSection)
    {
    case EVRewardsSection::Items:
        // Fire the items event (Blueprint builds the loot list rows),
        // then begin the stagger to the Gold section.
        OnItemsReady(CachedLootResults);
        StartSectionStagger();
        break;

    case EVRewardsSection::Gold:
        // Start the count-up animation. When it completes, StartSectionStagger fires.
        StartGoldCountUp();
        break;

    case EVRewardsSection::UnveiledMarks:
        // If no marks were earned this battle, skip immediately to XPActive.
        if (CachedTotalUnveiledMarks == 0)
        {
            UE_LOG(LogTemp, Verbose,
                TEXT("UVCombatRewardsWidget::AdvanceSection  -  0 Unveiled Marks earned, "
                     "skipping UnveiledMarks section."));
        }
        // Whether marks > 0 or == 0, start the stagger in both cases.
        // (When == 0, the section was already revealed briefly  -  this is intentional
        // so OnSectionRevealed fires consistently for debugging; Blueprint hides the panel.)
        StartSectionStagger();
        break;

    case EVRewardsSection::XPActive:
        if (ActiveXPData.Num() == 0)
        {
            // No active XP data  -  this should not happen in normal play but guard against it.
            UE_LOG(LogTemp, Warning,
                TEXT("UVCombatRewardsWidget::AdvanceSection  -  ActiveXPData is empty. "
                     "Skipping XPActive section. Ensure the battle manager Blueprint "
                     "provides at least the protagonist's XP data."));
            StartSectionStagger();
        }
        else
        {
            // Fire the event so Blueprint creates VXPBarWidget instances for each active character.
            // Section advances via NotifyXPBarComplete calls when all bars finish  -  no stagger timer.
            OnActiveXPBarsReady(ActiveXPData);
        }
        break;

    case EVRewardsSection::XPBench:
        if (BenchXPData.Num() == 0)
        {
            // No benched companions  -  skip directly to battle stats.
            UE_LOG(LogTemp, Verbose,
                TEXT("UVCombatRewardsWidget::AdvanceSection  -  BenchXPData is empty "
                     "(all party slots active or no companions). Skipping XPBench section."));
            StartSectionStagger();
        }
        else
        {
            // Fire the event so Blueprint creates bench bar widgets.
            // Section advances via NotifyXPBarComplete calls when all bench bars finish.
            OnBenchXPBarsReady(BenchXPData);
        }
        break;

    case EVRewardsSection::BattleStats:
        // Display the stats panel and stagger to the Complete section.
        OnBattleStatsReady(CachedStats);
        StartSectionStagger();
        break;

    case EVRewardsSection::Complete:
        // All sections have been revealed  -  mark complete and enable dismissal.
        bAllSectionsComplete = true;
        OnReadyToDismiss();
        break;

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("UVCombatRewardsWidget::AdvanceSection  -  unhandled section value %d."),
            static_cast<int32>(CurrentSection));
        break;
    }
}

void UVCombatRewardsWidget::StartSectionStagger()
{
    // Start the countdown; NativeTick calls AdvanceSection when it expires.
    bSectionTimerRunning    = true;
    SectionStaggerCountdown = ValdruunConstants::CombatRewardsSectionStaggerSeconds;
}

EVRewardsSection UVCombatRewardsWidget::GetNextSection(EVRewardsSection Section)
{
    // Ordered mapping  -  each section steps to the next in the reveal sequence.
    switch (Section)
    {
    case EVRewardsSection::Victory:       return EVRewardsSection::Items;
    case EVRewardsSection::Items:         return EVRewardsSection::Gold;
    case EVRewardsSection::Gold:          return EVRewardsSection::UnveiledMarks;
    case EVRewardsSection::UnveiledMarks: return EVRewardsSection::XPActive;
    case EVRewardsSection::XPActive:      return EVRewardsSection::XPBench;
    case EVRewardsSection::XPBench:       return EVRewardsSection::BattleStats;
    case EVRewardsSection::BattleStats:   return EVRewardsSection::Complete;
    default:                              return EVRewardsSection::Complete;
    }
}


// =============================================================================
// GOLD COUNT-UP
// =============================================================================

void UVCombatRewardsWidget::StartGoldCountUp()
{
    DisplayGold        = 0;
    GoldCountUpElapsed = 0.0f;

    if (CachedTotalGold == 0)
    {
        // Nothing to count  -  fire the completion event immediately and move on.
        UE_LOG(LogTemp, Verbose,
            TEXT("UVCombatRewardsWidget::StartGoldCountUp  -  0 gold earned, skipping count-up."));
        OnGoldCountUpComplete(0);
        StartSectionStagger();
        return;
    }

    // Start the count-up; TickGoldCountUp drives it each frame.
    bGoldCountUpActive = true;
}

void UVCombatRewardsWidget::TickGoldCountUp(float DeltaTime)
{
    GoldCountUpElapsed += DeltaTime;

    // Lerp from 0 to CachedTotalGold linearly over CombatRewardsGoldCountUpSeconds (1.5 s).
    // Alpha = how far through the count-up duration we are, clamped to [0, 1].
    const float Alpha = FMath::Clamp(
        GoldCountUpElapsed / ValdruunConstants::CombatRewardsGoldCountUpSeconds,
        0.0f,
        1.0f);

    // Round to an integer for the display  -  counts smooth whole numbers (100, 101, 102...).
    DisplayGold = FMath::RoundToInt(FMath::Lerp(0.0f, static_cast<float>(CachedTotalGold), Alpha));

    if (Alpha >= 1.0f)
    {
        // Snap to the exact final value (avoids floating-point rounding on the last frame).
        DisplayGold        = CachedTotalGold;
        bGoldCountUpActive = false;

        // Notify Blueprint that the count-up finished (Blueprint plays a "ding" animation).
        OnGoldCountUpComplete(CachedTotalGold);

        // Begin the stagger delay before revealing the UnveiledMarks section.
        StartSectionStagger();
    }
}


// =============================================================================
// SKIP
// =============================================================================

void UVCombatRewardsWidget::SkipAllAnimations()
{
    if (bSkipTriggered)
    {
        return;
    }
    bSkipTriggered = true;

    // Stop any in-progress timers so they don't fire AdvanceSection after skip.
    bSectionTimerRunning = false;
    bGoldCountUpActive   = false;

    // Snap gold to its final value so Blueprint shows the correct amount.
    DisplayGold = CachedTotalGold;

    // Mark all XP bars as complete so the section advance checks pass cleanly.
    ActiveXPBarsCompleted = ActiveXPData.Num();
    BenchXPBarsCompleted  = BenchXPData.Num();

    // Jump directly to Complete, bypassing all remaining sections.
    CurrentSection       = EVRewardsSection::Complete;
    bAllSectionsComplete = true;

    // Tell Blueprint to jump all panels to their final visible state and call
    // SkipToEnd() on each VXPBarWidget instance it created.
    OnSkipAnimationsTriggered();

    // Enable the dismiss prompt immediately.
    OnReadyToDismiss();
}


// =============================================================================
// HELPERS
// =============================================================================

bool UVCombatRewardsWidget::AreAllActiveXPBarsComplete() const
{
    // Guard: if there are no active bars (shouldn't happen in normal play),
    // treat as incomplete to avoid silently skipping the section.
    return ActiveXPData.Num() > 0 && ActiveXPBarsCompleted >= ActiveXPData.Num();
}

bool UVCombatRewardsWidget::AreAllBenchXPBarsComplete() const
{
    // Same guard as active bars. If BenchXPData is empty, the section was
    // skipped in AdvanceSection and this check will never be called.
    return BenchXPData.Num() > 0 && BenchXPBarsCompleted >= BenchXPData.Num();
}
