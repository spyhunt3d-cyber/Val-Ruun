#include "VCharacterPageWidget.h"
#include "VStatSheetWidget.h"
#include "VLandmarkProgressWidget.h"
#include "VActiveBuffPanelWidget.h"
#include "VSkillTreePreviewWidget.h"
#include "../Characters/VBaseCharacter.h"
#include "../Characters/VProtagonist.h"
#include "../Characters/VCompanion.h"
#include "../Characters/VHalfRaceComponent.h"
#include "../Classes/VClassBase.h"
#include "../Classes/VSkillTree.h"
#include "../Classes/VWeaponSkillTree.h"
#include "../VGameConstants.h"

// ─────────────────────────────────────────────────────────────────────────────
// SETUP
// ─────────────────────────────────────────────────────────────────────────────

void UVCharacterPageWidget::OpenForCharacter(AVBaseCharacter* Character,
                                               UVClassBase* ClassBase,
                                               UVSkillTree* ClassTree,
                                               UVWeaponSkillTree* WeaponTree1,
                                               UVWeaponSkillTree* WeaponTree2)
{
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VCharacterPageWidget::OpenForCharacter: Character is null. No-op."));
        return;
    }

    // Cache all references for later refreshes.
    CachedCharacter   = Character;
    CachedClassBase   = ClassBase;
    CachedClassTree   = ClassTree;
    CachedWeaponTree1 = WeaponTree1;
    CachedWeaponTree2 = WeaponTree2;
    bPageOpen         = true;

    // Default to the Stats tab on open.
    ActiveTab = EVCharacterPageTab::Stats;

    // ── Determine header data ─────────────────────────────────────────────────
    const int32 CharLevel    = Character->BaseStats.Level;
    const bool  bIsShadow    = GetIsShadowProtagonist(Character);

    // Get the character's display name for the header.
    FText CharacterName = FText::GetEmpty();
    if (const AVProtagonist* Protagonist = Cast<AVProtagonist>(Character))
    {
        CharacterName = bIsShadow
            ? NSLOCTEXT("VCharacterPage", "ShadowName", "???")
            : FText::FromString(Protagonist->CharacterName);
    }
    else if (const AVCompanion* Companion = Cast<AVCompanion>(Character))
    {
        if (Companion->CompanionDataAsset)
        {
            CharacterName = Companion->CompanionDataAsset->DisplayName;
        }
    }

    if (CharacterName.IsEmpty())
    {
        // Fallback for edge cases (e.g. non-protagonist/companion character).
        CharacterName = FText::FromString(Character->GetName());
    }

    // Notify Blueprint to build the layout and nested sub-widgets.
    // Blueprint should call AssignStatSheetWidget / etc. during this event.
    OnCharacterPageReady(CharacterName, CharLevel, bIsShadow);
}

void UVCharacterPageWidget::RefreshAllTabs()
{
    AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VCharacterPageWidget::RefreshAllTabs: "
                 "CachedCharacter is null. Call OpenForCharacter first."));
        return;
    }

    // Repopulate all four sub-widget tabs with fresh character data.
    PopulateTab(EVCharacterPageTab::Stats);
    PopulateTab(EVCharacterPageTab::Skills);
    PopulateTab(EVCharacterPageTab::Progression);
    PopulateTab(EVCharacterPageTab::Buffs);

    OnPageRefreshed(Character->BaseStats.Level);
}

void UVCharacterPageWidget::SwitchTab(EVCharacterPageTab NewTab)
{
    if (ActiveTab == NewTab)
    {
        return;  // Already on this tab  -  no-op.
    }

    const EVCharacterPageTab PreviousTab = ActiveTab;
    ActiveTab = NewTab;

    // Populate only the newly active tab so we don't do unnecessary work.
    PopulateTab(NewTab);

    OnTabChanged(NewTab, PreviousTab);
}

void UVCharacterPageWidget::ClosePage()
{
    bPageOpen = false;
    OnCharacterPageClosed();
}


// ─────────────────────────────────────────────────────────────────────────────
// SUB-WIDGET ASSIGNMENT
// ─────────────────────────────────────────────────────────────────────────────

void UVCharacterPageWidget::AssignStatSheetWidget(UVStatSheetWidget* InWidget)
{
    StatSheetWidget = InWidget;

    // Populate immediately if the page is already open.
    if (bPageOpen && InWidget)
    {
        PopulateTab(EVCharacterPageTab::Stats);
    }
}

void UVCharacterPageWidget::AssignLandmarkWidget(UVLandmarkProgressWidget* InWidget)
{
    LandmarkWidget = InWidget;

    if (bPageOpen && InWidget)
    {
        PopulateTab(EVCharacterPageTab::Progression);
    }
}

void UVCharacterPageWidget::AssignBuffPanelWidget(UVActiveBuffPanelWidget* InWidget)
{
    BuffPanelWidget = InWidget;

    if (bPageOpen && InWidget)
    {
        PopulateTab(EVCharacterPageTab::Buffs);
    }
}

void UVCharacterPageWidget::AssignSkillTreePreviewWidget(UVSkillTreePreviewWidget* InWidget)
{
    SkillTreePreviewWidget = InWidget;

    if (bPageOpen && InWidget)
    {
        PopulateTab(EVCharacterPageTab::Skills);
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// QUERIES
// ─────────────────────────────────────────────────────────────────────────────

EVCharacterPageTab UVCharacterPageWidget::GetActiveTab() const
{
    return ActiveTab;
}

bool UVCharacterPageWidget::IsPageOpen() const
{
    return bPageOpen;
}

FText UVCharacterPageWidget::GetCharacterRaceDisplayName() const
{
    const AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        return FText::GetEmpty();
    }

    // For the protagonist: read PrimaryRace from VHalfRaceComponent.
    // Map EVRaceType → localized name.
    const UVHalfRaceComponent* RaceComp =
        Character->FindComponentByClass<UVHalfRaceComponent>();
    if (RaceComp && RaceComp->IsInitialized())
    {
        switch (RaceComp->GetPrimaryRace())
        {
        case EVRaceType::Rimvael:    return NSLOCTEXT("VCharacterPage", "Race_Rimvael",   "Rimvael");
        case EVRaceType::Aethori:    return NSLOCTEXT("VCharacterPage", "Race_Aethori",   "Aethori");
        case EVRaceType::Maren:      return NSLOCTEXT("VCharacterPage", "Race_Maren",     "Maren");
        case EVRaceType::Embral:     return NSLOCTEXT("VCharacterPage", "Race_Embral",    "Embral");
        case EVRaceType::Dwarf:      return NSLOCTEXT("VCharacterPage", "Race_Dwarf",     "Dwarf");
        case EVRaceType::LuminaeFae: return NSLOCTEXT("VCharacterPage", "Race_LuminaeFae","Luminae Fae");
        case EVRaceType::Umbrel:     return NSLOCTEXT("VCharacterPage", "Race_Umbrel",    "Umbrel");
        case EVRaceType::Ferali:     return NSLOCTEXT("VCharacterPage", "Race_Ferali",    "Ferali");
        default: break;
        }
    }

    // Companions store race data in UVCompanionDisplayData (not UVCompanionData).
    // VCompanionDisplayData is assigned in Blueprint and isn't accessible from
    // VCharacterPageWidget directly without adding a VCompanionManager dependency.
    // Blueprint can read the race label from VCompanionDisplayData independently
    // and display it alongside the portrait  -  this C++ function covers protagonist only.
    return NSLOCTEXT("VCharacterPage", "Race_Unknown", "Unknown");
}

FText UVCharacterPageWidget::GetCharacterClassDisplayName() const
{
    if (CachedClassBase)
    {
        return CachedClassBase->ClassDisplayName;
    }
    return NSLOCTEXT("VCharacterPage", "Class_Unknown", "Unknown Class");
}

float UVCharacterPageWidget::GetXPBarNormalized() const
{
    const AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        return 0.0f;
    }

    const float XPToNext = Character->BaseStats.XPToNextLevel;
    if (XPToNext <= 0.0f)
    {
        // At max level  -  bar should show full or empty; we show full as convention.
        return 1.0f;
    }

    return FMath::Clamp(Character->BaseStats.CurrentXP / XPToNext, 0.0f, 1.0f);
}

FText UVCharacterPageWidget::GetXPProgressText() const
{
    const AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        return FText::GetEmpty();
    }

    // Format as "1240 / 2000 XP".
    return FText::Format(
        NSLOCTEXT("VCharacterPage", "XPProgressFmt", "{0} / {1} XP"),
        FText::AsNumber(FMath::RoundToInt(Character->BaseStats.CurrentXP)),
        FText::AsNumber(FMath::RoundToInt(Character->BaseStats.XPToNextLevel)));
}


// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

void UVCharacterPageWidget::PopulateTab(EVCharacterPageTab Tab)
{
    AVBaseCharacter* Character = CachedCharacter.Get();
    if (!Character)
    {
        return;
    }

    switch (Tab)
    {
    case EVCharacterPageTab::Stats:
        // Tab 1: Stat sheet  -  7 stats, growth grades, racial passives.
        if (StatSheetWidget)
        {
            StatSheetWidget->PopulateForCharacter(Character, CachedClassBase);
        }
        break;

    case EVCharacterPageTab::Skills:
        // Tab 2: Skill tree preview  -  class tree + weapon trees (read-only).
        if (SkillTreePreviewWidget)
        {
            SkillTreePreviewWidget->PopulateClassTree(
                Character, CachedClassBase, CachedClassTree.Get());
            SkillTreePreviewWidget->PopulateWeaponTrees(
                CachedWeaponTree1.Get(), CachedWeaponTree2.Get());
        }
        break;

    case EVCharacterPageTab::Progression:
        // Tab 3: Landmark timeline  -  Lv5/10/15/20/25/30 milestone display.
        if (LandmarkWidget)
        {
            LandmarkWidget->PopulateForCharacter(
                Character, CachedClassBase, CachedClassTree.Get());
        }
        break;

    case EVCharacterPageTab::Buffs:
        // Tab 4: Active buffs and status effects.
        if (BuffPanelWidget)
        {
            BuffPanelWidget->PopulateForCharacter(Character);
        }
        break;

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("VCharacterPageWidget::PopulateTab: Unknown tab value %d."),
            static_cast<int32>(Tab));
        break;
    }
}

bool UVCharacterPageWidget::GetIsShadowProtagonist(AVBaseCharacter* Character) const
{
    if (!Character)
    {
        return false;
    }

    // Only AVProtagonist can be in shadow state.
    const AVProtagonist* Protagonist = Cast<AVProtagonist>(Character);
    return Protagonist && Protagonist->bIsShadow;
}
