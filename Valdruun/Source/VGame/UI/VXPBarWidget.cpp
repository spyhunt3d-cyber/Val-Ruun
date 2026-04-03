#include "VXPBarWidget.h"

// VGameConstants  -  CombatRewardsXPBarFillSeconds (1.2f): time to fill one full bar width.
#include "VGameConstants.h"


// =============================================================================
// INITIALIZE
// =============================================================================

void UVXPBarWidget::InitializeForCharacter(const FVCharacterXPData& InData)
{
    // Store the full snapshot for queries and level-up counting throughout the animation.
    CachedData = InData;
    bInitialized     = true;
    bAnimationComplete = false;
    LevelUpsSignaled   = 0;

    // Snap the bar to the pre-battle fill  -  the bar does NOT animate in from 0.
    // The animation begins from exactly where the character was before the fight.
    CurrentBarFill = FMath::Clamp(InData.StartNormalizedXP, 0.0f, 1.0f);

    // Determine the first fill target:
    //   - Level-up occurred: fill to 1.0 (the top of OldLevel) so the boundary event fires.
    //   - No level-up: fill directly from StartNormalizedXP to EndNormalizedXP.
    if (InData.NewLevel > InData.OldLevel)
    {
        TargetBarFill = 1.0f;
    }
    else
    {
        TargetBarFill = FMath::Clamp(InData.EndNormalizedXP, 0.0f, 1.0f);
    }

    // Notify Blueprint to configure portrait, name text, and level display,
    // and to play the row entry animation (slide in, fade in, etc.).
    OnXPBarDataReady(InData);
}


// =============================================================================
// TICK
// =============================================================================

void UVXPBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // Nothing to do if not initialized or already at the final state.
    if (!bInitialized || bAnimationComplete)
    {
        return;
    }

    // Fill rate: one full bar width per CombatRewardsXPBarFillSeconds (1.2 s).
    // This means each level boundary takes a consistent 1.2 s to fill through,
    // giving multi-level-up animations a satisfying rhythmic feel.
    const float FillSpeed = 1.0f / ValdruunConstants::CombatRewardsXPBarFillSeconds;
    CurrentBarFill = FMath::FInterpConstantTo(CurrentBarFill, TargetBarFill, InDeltaTime, FillSpeed);

    // Check whether the current target has been reached (with a small tolerance
    // to avoid floating-point oscillation on the last frame).
    if (FMath::IsNearlyEqual(CurrentBarFill, TargetBarFill, 0.001f))
    {
        // Snap to exact target to prevent creeping over the boundary.
        CurrentBarFill = TargetBarFill;

        const int32 TotalLevelUps = CachedData.NewLevel - CachedData.OldLevel;

        if (LevelUpsSignaled < TotalLevelUps)
        {
            // We have just filled through a level boundary.
            // Increment the counter, fire the crossing event, and reset the bar.
            LevelUpsSignaled++;
            const int32 CrossedLevel = CachedData.OldLevel + LevelUpsSignaled;
            OnLevelUpThresholdCrossed(CrossedLevel);
            CurrentBarFill = 0.0f;

            // Decide the next fill target:
            //   - More intermediate levels remain: fill 0.0 → 1.0 again.
            //   - This was the last boundary: fill 0.0 → EndNormalizedXP (partial).
            if (LevelUpsSignaled < TotalLevelUps)
            {
                TargetBarFill = 1.0f;
            }
            else
            {
                TargetBarFill = FMath::Clamp(CachedData.EndNormalizedXP, 0.0f, 1.0f);
            }
        }
        else
        {
            // We have reached the final fill target  -  the animation is complete.
            // Blueprint's OnXPBarAnimationComplete implementation should call
            // VCombatRewardsWidget::NotifyXPBarComplete(CachedData.CharacterID).
            bAnimationComplete = true;
            OnXPBarAnimationComplete();
        }
    }
}


// =============================================================================
// SKIP
// =============================================================================

void UVXPBarWidget::SkipToEnd()
{
    // Guard against double-skip or skip before initialization.
    if (!bInitialized || bAnimationComplete)
    {
        return;
    }

    // Fire all remaining level-up crossing events that haven't been fired yet.
    // Blueprint should play abbreviated level-up animations or suppress them entirely.
    const int32 TotalLevelUps = CachedData.NewLevel - CachedData.OldLevel;
    while (LevelUpsSignaled < TotalLevelUps)
    {
        LevelUpsSignaled++;
        const int32 CrossedLevel = CachedData.OldLevel + LevelUpsSignaled;
        OnLevelUpThresholdCrossed(CrossedLevel);
    }

    // Jump the bar directly to its final fill value.
    CurrentBarFill = FMath::Clamp(CachedData.EndNormalizedXP, 0.0f, 1.0f);
    bAnimationComplete = true;

    // Fire the completion event  -  Blueprint still needs to call NotifyXPBarComplete
    // so VCombatRewardsWidget can track that this bar is done.
    OnXPBarAnimationComplete();
}
