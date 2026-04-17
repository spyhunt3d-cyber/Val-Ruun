#include "VHUD.h"
#include "VBaseCharacter.h"
#include "VCombatComponent.h"
#include "VMomentumGauge.h"
#include "Core/VGameSpeedManager.h"
#include "Companions/VTacticalAdvisorSystem.h"   // Phase 72 — combat advisory
#include "World/VDifficultySubsystem.h"           // Phase 72 — Nullborn gate
#include "Engine/GameInstance.h"


// =============================================================================
// CONSTRUCTOR
// =============================================================================

AVHUD::AVHUD()
{
    // No initialization needed  -  all combat state is set via SetCombatContext().
}


// =============================================================================
// AHUD LIFECYCLE
// =============================================================================

void AVHUD::DrawHUD()
{
    Super::DrawHUD();

    // Only route draw calls when a combat context is active.
    // CachedParty is empty outside of combat  -  this is the fastest guard.
    if (CachedParty.Num() == 0)
    {
        return;
    }

    // Delegate all rendering to Blueprint implementable events.
    // C++ provides the data; Blueprint renders the visuals.
    DrawPartyBars();
    DrawBurstBars();
    DrawMomentumGauge();
    DrawTurnQueue();
    DrawEnemyShields();
    DrawStatusEffects();
}


// =============================================================================
// COMBAT SETUP
// =============================================================================

void AVHUD::SetCombatContext(const TArray<AVBaseCharacter*>& PartyMembers,
                              const TArray<AVBaseCharacter*>& Enemies,
                              const TArray<AVBaseCharacter*>& SortedTurnQueue,
                              UVMomentumGauge* SharedMomentumGauge)
{
    // Always clear first so stale delegates from a previous battle don't leak.
    ClearCombatContext();

    // Cache party members, skipping any null entries.
    for (AVBaseCharacter* Member : PartyMembers)
    {
        if (Member)
        {
            CachedParty.Add(Member);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("AVHUD::SetCombatContext  -  A null party member was passed. Skipping."));
        }
    }

    // Cache enemies.
    for (AVBaseCharacter* Enemy : Enemies)
    {
        if (Enemy)
        {
            CachedEnemies.Add(Enemy);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("AVHUD::SetCombatContext  -  A null enemy was passed. Skipping."));
        }
    }

    // Cache the pre-sorted turn queue.
    for (AVBaseCharacter* Combatant : SortedTurnQueue)
    {
        if (Combatant)
        {
            CachedTurnQueue.Add(Combatant);
        }
    }

    // Bind the OnTurnBegun delegate from every combatant's VCombatComponent.
    // This keeps ActiveTurnIndex current so DrawTurnQueue() always highlights correctly.
    for (TObjectPtr<AVBaseCharacter>& Combatant : CachedTurnQueue)
    {
        if (!Combatant)
        {
            continue;
        }

        UVCombatComponent* Combat = Combatant->CombatComponent;
        if (Combat)
        {
            Combat->OnTurnBegun.AddDynamic(this, &AVHUD::HandleTurnBegun);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("AVHUD::SetCombatContext  -  '%s' has no VCombatComponent. "
                     "Turn queue highlight will not update for this character."),
                *Combatant->DisplayName.ToString());
        }
    }

    // Bind the momentum gauge delegate for live gauge updates.
    if (SharedMomentumGauge)
    {
        CachedMomentumGauge = SharedMomentumGauge;
        SharedMomentumGauge->OnMomentumChanged.AddDynamic(
            this, &AVHUD::HandleMomentumChanged);

        // Sync the cached percent immediately so the gauge shows the correct
        // value on the very first frame before any momentum event fires.
        CachedMomentumPercent = SharedMomentumGauge->GetMomentumPercent();
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVHUD::SetCombatContext  -  SharedMomentumGauge is null. "
                 "Momentum gauge will not update during this battle."));
    }

    UE_LOG(LogTemp, Log,
        TEXT("AVHUD: Combat context set  -  %d party member(s), %d enemy(ies), "
             "%d in turn queue."),
        CachedParty.Num(), CachedEnemies.Num(), CachedTurnQueue.Num());
}

void AVHUD::ClearCombatContext()
{
    // Unbind turn delegates from all combatants in the turn queue.
    // We unbind from the queue list (not party/enemies separately) so we
    // don't miss any combatant whose CombatComponent was bound.
    for (TObjectPtr<AVBaseCharacter>& Combatant : CachedTurnQueue)
    {
        if (!Combatant)
        {
            continue;
        }

        UVCombatComponent* Combat = Combatant->CombatComponent;
        if (Combat)
        {
            Combat->OnTurnBegun.RemoveDynamic(this, &AVHUD::HandleTurnBegun);
        }
    }

    // Unbind the momentum gauge.
    if (CachedMomentumGauge.IsValid())
    {
        CachedMomentumGauge->OnMomentumChanged.RemoveDynamic(
            this, &AVHUD::HandleMomentumChanged);
    }

    // Clear all cached state.
    CachedParty.Empty();
    CachedEnemies.Empty();
    CachedTurnQueue.Empty();
    CachedMomentumGauge.Reset();
    CachedMomentumPercent = 0.0f;
    ActiveTurnIndex       = 0;

    // Notify Blueprint so it can hide the combat HUD overlay.
    OnCombatEnded();

    UE_LOG(LogTemp, Log, TEXT("AVHUD: Combat context cleared."));
}


// =============================================================================
// ELEMENT COLOR LOOKUP
// =============================================================================

FLinearColor AVHUD::GetElementColor(EVElementType Element)
{
    // All colors are taken from art direction § 4 (authoritative hex table).
    // Converting hex to linear: each channel = hex_value / 255.0f.
    // Note: FLinearColor stores values in linear space; these approximate the
    // sRGB hex values. For exact sRGB matching use FLinearColor::FromSRGBColor.
    switch (Element)
    {
    case EVElementType::Ice:
        return FLinearColor(0.659f, 0.831f, 0.941f);   // #A8D4F0

    case EVElementType::Fire:
        return FLinearColor(0.910f, 0.439f, 0.188f);   // #E87030

    case EVElementType::Water:
        return FLinearColor(0.188f, 0.565f, 0.659f);   // #3090A8

    case EVElementType::Earth:
        return FLinearColor(0.565f, 0.376f, 0.188f);   // #906030

    case EVElementType::Air:
        return FLinearColor(0.847f, 0.910f, 0.941f);   // #D8E8F0

    case EVElementType::Light:
        return FLinearColor(0.941f, 0.847f, 0.282f);   // #F0D848

    case EVElementType::Shadow:
        return FLinearColor(0.290f, 0.157f, 0.439f);   // #4A2870

    case EVElementType::Null:
        return FLinearColor(0.894f, 0.878f, 0.878f);   // #E4E0E0

    case EVElementType::None:
    default:
        // Non-elemental / physical attacks render white (no tint).
        return FLinearColor::White;
    }
}


// =============================================================================
// PRIVATE DELEGATE HANDLERS
// =============================================================================

void AVHUD::HandleTurnBegun(AVBaseCharacter* Character)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVHUD::HandleTurnBegun  -  Received null character."));
        return;
    }

    // Walk the cached turn queue to find the new active index.
    for (int32 i = 0; i < CachedTurnQueue.Num(); ++i)
    {
        if (CachedTurnQueue[i] == Character)
        {
            ActiveTurnIndex = i;

            UE_LOG(LogTemp, Verbose,
                TEXT("AVHUD: Turn begun for '%s'  -  ActiveTurnIndex = %d."),
                *Character->DisplayName.ToString(), ActiveTurnIndex);

            return;
        }
    }

    // The character was not found in the queue  -  log for debugging.
    // This can happen if a combatant joined mid-battle without calling SetCombatContext.
    UE_LOG(LogTemp, Warning,
        TEXT("AVHUD::HandleTurnBegun  -  Character '%s' not found in CachedTurnQueue. "
             "ActiveTurnIndex not updated. Re-call SetCombatContext if combatants changed."),
        *Character->DisplayName.ToString());
}

void AVHUD::HandleMomentumChanged(float NewValue, float MaxValue)
{
    // Guard against division by zero  -  MaxValue should always be MomentumGaugeMax (100),
    // but we check to be safe.
    if (MaxValue <= 0.0f)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AVHUD::HandleMomentumChanged  -  MaxValue is <= 0. "
                 "CachedMomentumPercent set to 0."));
        CachedMomentumPercent = 0.0f;
        return;
    }

    CachedMomentumPercent = NewValue / MaxValue;
}


// =============================================================================
// COMBAT ADVISORY — Phase 72
// =============================================================================

void AVHUD::ShowCombatAdvisory(FName ZoneID)
{
    // Guard: don't stack advisories.
    if (bAdvisoryShowing)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AVHUD::ShowCombatAdvisory  -  Advisory already showing. Ignoring new request for zone '%s'."),
            *ZoneID.ToString());
        return;
    }

    if (ZoneID.IsNone())
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AVHUD::ShowCombatAdvisory  -  ZoneID is None. Skipping advisory."));
        return;
    }

    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return;
    }

    // ── Nullborn gate ─────────────────────────────────────────────────────
    // On Nullborn (Hard) difficulty the advisory is suppressed — players at
    // that difficulty level are expected to know zone threats from memory.
    UVDifficultySubsystem* DiffSys = GI->GetSubsystem<UVDifficultySubsystem>();
    if (DiffSys && DiffSys->GetCurrentDifficulty() == EVDifficulty::Nullborn)
    {
        UE_LOG(LogTemp, Log,
            TEXT("AVHUD::ShowCombatAdvisory  -  Nullborn difficulty active. "
                 "Advisory suppressed for zone '%s'."),
            *ZoneID.ToString());
        return;
    }

    // ── Fetch advisory from VTacticalAdvisorSystem ────────────────────────
    UVTacticalAdvisorSystem* Advisor = GI->GetSubsystem<UVTacticalAdvisorSystem>();
    if (!Advisor)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AVHUD::ShowCombatAdvisory  -  VTacticalAdvisorSystem not found. "
                 "Advisory skipped for zone '%s'."),
            *ZoneID.ToString());
        return;
    }

    // If the zone has no ThreatData (safe city, hub area), skip silently.
    if (!Advisor->GetZoneThreatData(ZoneID))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AVHUD::ShowCombatAdvisory  -  No ThreatData for zone '%s'. "
                 "Advisory skipped (safe zone)."),
            *ZoneID.ToString());
        return;
    }

    // Build a zone-level advisory: VTacticalAdvisorSystem provides per-enemy advisory
    // via GetCombatAdvisory(Enemy), but for zone entry we create a zone-context stub
    // so Blueprint can query VTacticalAdvisorSystem directly for zone threat info.
    FVCombatAdvisory Advisory;
    Advisory.bIsValid = true;   // Signals to Blueprint that there IS threat data.

    bAdvisoryShowing = true;

    UE_LOG(LogTemp, Log,
        TEXT("AVHUD: Showing combat advisory for zone '%s'."),
        *ZoneID.ToString());

    // Notify Blueprint to create/populate and animate in the VCombatAdvisoryWidget.
    OnShowCombatAdvisory(Advisory);
}

void AVHUD::DismissCombatAdvisory()
{
    if (!bAdvisoryShowing)
    {
        return;
    }

    bAdvisoryShowing = false;

    UE_LOG(LogTemp, Verbose, TEXT("AVHUD: Combat advisory dismissed."));

    // Notify Blueprint to animate the VCombatAdvisoryWidget out.
    OnDismissCombatAdvisory();
}


// =============================================================================
// GAME SPEED TOGGLE (Phase 33 Patch B)
// =============================================================================

void AVHUD::ToggleCombatSpeed()
{
    // Read VGameSpeedManager from the game instance subsystem.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return;
    }

    UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
    if (!SpeedMgr)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("AVHUD::ToggleCombatSpeed  -  VGameSpeedManager not found."));
        return;
    }

    // If a locked moment is active (Burst Phase, boss transition, etc.),
    // the speed button should be dimmed in Blueprint and this call is a no-op.
    if (SpeedMgr->IsSpeedLocked())
    {
        return;
    }

    // Cycle 1× → 1.5× → 2× → 3× → 1× (wraps).
    // Read the raw multiplier (not effective, in case a lock is transiently active).
    const float Current = SpeedMgr->GetRawMultiplier(EVGameSpeedContext::Combat);

    float Next = 1.0f;
    if      (FMath::IsNearlyEqual(Current, 1.0f, 0.01f))  Next = 1.5f;
    else if (FMath::IsNearlyEqual(Current, 1.5f, 0.01f))  Next = 2.0f;
    else if (FMath::IsNearlyEqual(Current, 2.0f, 0.01f))  Next = 3.0f;
    // else: 3× or any other value → wrap back to 1×

    SpeedMgr->SetSpeedMultiplier(EVGameSpeedContext::Combat, Next);

    // Let Blueprint update the speed button label.
    OnCombatSpeedChanged(SpeedMgr->GetEffectiveMultiplier(EVGameSpeedContext::Combat));
}

float AVHUD::GetCurrentCombatSpeed() const
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return 1.0f;
    }

    UVGameSpeedManager* SpeedMgr = GI->GetSubsystem<UVGameSpeedManager>();
    if (!SpeedMgr)
    {
        return 1.0f;
    }

    return SpeedMgr->GetEffectiveMultiplier(EVGameSpeedContext::Combat);
}

FText AVHUD::GetCombatSpeedLabelText() const
{
    const float Speed = GetCurrentCombatSpeed();

    // Format as "1×", "1.5×", "2×", "3×".
    // Use fixed strings rather than FText::AsNumber to avoid locale-specific decimals.
    if      (FMath::IsNearlyEqual(Speed, 1.0f, 0.01f))  return NSLOCTEXT("VHUD", "Speed1x",   "1\u00D7");
    else if (FMath::IsNearlyEqual(Speed, 1.5f, 0.01f))  return NSLOCTEXT("VHUD", "Speed15x",  "1.5\u00D7");
    else if (FMath::IsNearlyEqual(Speed, 2.0f, 0.01f))  return NSLOCTEXT("VHUD", "Speed2x",   "2\u00D7");
    else if (FMath::IsNearlyEqual(Speed, 3.0f, 0.01f))  return NSLOCTEXT("VHUD", "Speed3x",   "3\u00D7");
    else
    {
        // Unexpected value  -  show it numerically as a fallback.
        return FText::Format(NSLOCTEXT("VHUD", "SpeedFmt", "{0}\u00D7"),
                             FText::AsNumber(Speed));
    }
}
