// VCampRestWidget.cpp
//
// See VCampRestWidget.h for full design notes.
//
// Phase 108 — Camp Rest System

#include "VCampRestWidget.h"

// Camp rest subsystem — the only external dependency
#include "World/VCampRestSystem.h"

// Party member types for preview calculation
#include "Characters/VProtagonist.h"
#include "Characters/VCompanion.h"

// World iteration
#include "EngineUtils.h"

// Math — CeilToInt for HP/MP preview
#include "Math/UnrealMathUtility.h"


// ─────────────────────────────────────────────────────────────────────────────
// LIFECYCLE
// ─────────────────────────────────────────────────────────────────────────────

void UVCampRestWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // Cache the camp rest subsystem — needed for all queries and ConfirmRest().
    if (UGameInstance* GI = GetGameInstance())
    {
        CachedCampRestSystem = GI->GetSubsystem<UVCampRestSystem>();
    }

    if (!CachedCampRestSystem)
    {
        UE_LOG(LogTemp, Error, TEXT("[VCampRestWidget] UVCampRestSystem not available. "
            "Widget will not function correctly."));
        return;
    }

    // Bind to OnCampRestComplete so we know when the rest finishes.
    // The handler fires OnRestComplete BIE, then unbinds itself.
    CachedCampRestSystem->OnCampRestComplete.AddDynamic(
        this, &UVCampRestWidget::HandleCampRestComplete);

    // Notify Blueprint that data is ready to populate the UI rows.
    OnWidgetDataReady();
}

void UVCampRestWidget::NativeDestruct()
{
    // Always unbind before the widget is destroyed, even if the rest never completed.
    // Prevents a stale delegate callback after the widget has been GC'd.
    if (CachedCampRestSystem)
    {
        CachedCampRestSystem->OnCampRestComplete.RemoveDynamic(
            this, &UVCampRestWidget::HandleCampRestComplete);
    }

    Super::NativeDestruct();
}


// ─────────────────────────────────────────────────────────────────────────────
// BUTTON ACTIONS
// ─────────────────────────────────────────────────────────────────────────────

void UVCampRestWidget::ConfirmRest()
{
    if (!CachedCampRestSystem)
    {
        UE_LOG(LogTemp, Error, TEXT("[VCampRestWidget] ConfirmRest: no CampRestSystem."));
        return;
    }

    // Check again at confirm time — conditions may have changed since the widget opened
    // (e.g. a battle started while the menu was open).
    if (!CachedCampRestSystem->CanRest())
    {
        UE_LOG(LogTemp, Warning, TEXT("[VCampRestWidget] ConfirmRest: CanRest() returned false. "
            "Ignoring confirm."));
        return;
    }

    // Notify Blueprint to disable buttons and start the night-fade transition.
    OnRestConfirmed();

    // Begin the rest — restores HP/MP, rolls dawn encounter, broadcasts OnCampRestComplete.
    // Our HandleCampRestComplete binding will fire when it's done.
    CachedCampRestSystem->BeginCampRest();
}

void UVCampRestWidget::CancelRest()
{
    // Just remove the widget — no state to clean up since the rest hasn't started.
    RemoveFromParent();
}


// ─────────────────────────────────────────────────────────────────────────────
// DATA QUERIES
// ─────────────────────────────────────────────────────────────────────────────

TArray<FVCampRestMemberPreview> UVCampRestWidget::GetPartyRestPreview() const
{
    TArray<FVCampRestMemberPreview> Result;

    const float RestorePercent = GetRestorePercent();

    UWorld* World = GetWorld();
    if (!World)
    {
        return Result;
    }

    // Protagonist first — use TActorIterator.
    for (TActorIterator<AVProtagonist> It(World); It; ++It)
    {
        AVProtagonist* Proto = *It;
        if (!Proto) { continue; }

        FVCampRestMemberPreview Row;

        // Use CharacterName if set (post-character-creation), else a generic label.
        Row.DisplayName = Proto->CharacterName.IsEmpty()
            ? FText::FromString(TEXT("Protagonist"))
            : FText::FromString(Proto->CharacterName);

        Row.CurrentHP = Proto->BaseStats.CurrentHP;
        Row.MaxHP     = Proto->BaseStats.MaxHP;
        // Preview = current + restore amount, clamped to max.
        Row.PreviewHP = FMath::Min(
            Row.CurrentHP + FMath::CeilToInt(Row.MaxHP * RestorePercent),
            Row.MaxHP);

        Row.CurrentMP = Proto->BaseStats.CurrentMP;
        Row.MaxMP     = Proto->BaseStats.MaxMP;
        Row.PreviewMP = FMath::Min(
            Row.CurrentMP + FMath::CeilToInt(Row.MaxMP * RestorePercent),
            Row.MaxMP);

        Result.Add(Row);
        break; // One protagonist
    }

    // Companions.
    for (TActorIterator<AVCompanion> It(World); It; ++It)
    {
        AVCompanion* Companion = *It;
        if (!Companion) { continue; }

        FVCampRestMemberPreview Row;
        Row.DisplayName = FText::FromString(Companion->GetName());

        Row.CurrentHP = Companion->BaseStats.CurrentHP;
        Row.MaxHP     = Companion->BaseStats.MaxHP;
        Row.PreviewHP = FMath::Min(
            Row.CurrentHP + FMath::CeilToInt(Row.MaxHP * RestorePercent),
            Row.MaxHP);

        Row.CurrentMP = Companion->BaseStats.CurrentMP;
        Row.MaxMP     = Companion->BaseStats.MaxMP;
        Row.PreviewMP = FMath::Min(
            Row.CurrentMP + FMath::CeilToInt(Row.MaxMP * RestorePercent),
            Row.MaxMP);

        Result.Add(Row);
    }

    return Result;
}

float UVCampRestWidget::GetRestorePercent() const
{
    if (CachedCampRestSystem)
    {
        return CachedCampRestSystem->GetCurrentRestorePercent();
    }
    return 0.6f; // Normal fallback
}

float UVCampRestWidget::GetDawnEncounterChance() const
{
    if (CachedCampRestSystem)
    {
        return CachedCampRestSystem->GetCurrentDawnEncounterChance();
    }
    return 0.2f; // Normal fallback
}

bool UVCampRestWidget::IsRestAvailable() const
{
    return CachedCampRestSystem && CachedCampRestSystem->CanRest();
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HANDLERS
// ─────────────────────────────────────────────────────────────────────────────

void UVCampRestWidget::HandleCampRestComplete(bool bHadDawnEncounter, int32 GoldFound)
{
    // Unbind immediately — this handler should only fire once per widget lifetime.
    if (CachedCampRestSystem)
    {
        CachedCampRestSystem->OnCampRestComplete.RemoveDynamic(
            this, &UVCampRestWidget::HandleCampRestComplete);
    }

    // Pass the outcome to Blueprint for the dawn transition and encounter start.
    OnRestComplete(bHadDawnEncounter, GoldFound);
}
