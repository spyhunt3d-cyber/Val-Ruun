#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../VTypes.h"
#include "VCharacterPageWidget.generated.h"

class AVBaseCharacter;
class UVClassBase;
class UVSkillTree;
class UVWeaponSkillTree;
class UVStatSheetWidget;
class UVLandmarkProgressWidget;
class UVActiveBuffPanelWidget;
class UVSkillTreePreviewWidget;


/**
 * Which of the four tabs is currently active in VCharacterPageWidget.
 * Phase 70.
 */
UENUM(BlueprintType)
enum class EVCharacterPageTab : uint8
{
    /** Tab 1 — Stat Sheet: 7 stats with bars, growth grades, racial passives. */
    Stats       UMETA(DisplayName = "Stats"),

    /** Tab 2 — Skill Trees: class tree + weapon tree(s), read-only preview. */
    Skills      UMETA(DisplayName = "Skills"),

    /** Tab 3 — Progression: landmark level timeline (Lv5/10/15/20/25/30). */
    Progression UMETA(DisplayName = "Progression"),

    /** Tab 4 — Buffs & Status: active buffs, debuffs, Nullrift corruption. */
    Buffs       UMETA(DisplayName = "Buffs & Status")
};


/**
 * UVCharacterPageWidget
 *
 * The master character page screen opened from the pause menu or exploration HUD.
 * NOT accessible during combat (VGameFlowManager controls open access).
 *
 * FOUR TABS:
 *   Tab 1 — Stats:       VStatSheetWidget + VStatBreakdownWidget sub-panel.
 *   Tab 2 — Skills:      VSkillTreePreviewWidget (class + weapon trees, read-only).
 *   Tab 3 — Progression: VLandmarkProgressWidget (Lv5/10/15/20/25/30 timeline).
 *   Tab 4 — Buffs:       VActiveBuffPanelWidget (positive buffs + status effects).
 *
 * ALWAYS-VISIBLE HEADER:
 *   Character portrait (Spine preview, left panel).
 *   Name, Race, Class, Level — shown on every tab.
 *   XP bar — shows current XP and progress to next level.
 *
 * SUB-WIDGET WIRING:
 *   C++ creates no sub-widgets. Blueprint creates and nests them in
 *   OnCharacterPageReady(). C++ calls PopulateForCharacter() on each
 *   sub-widget reference provided by Blueprint through the Assign* functions.
 *
 * USAGE PATTERN:
 *   1. AddToViewport at CharacterPageWidgetZOrder (60).
 *   2. Call OpenForCharacter(Character, ClassBase, ClassTree, WeaponTree1, WeaponTree2).
 *   3. Blueprint implements OnCharacterPageReady to set up sub-widget layout.
 *   4. Blueprint calls AssignStatSheetWidget / AssignLandmarkWidget / etc. to wire
 *      Blueprint sub-widget instances into C++ for data population.
 *
 * Phase 70.
 */
UCLASS(Abstract)
class VALDRUUN_API UVCharacterPageWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Open the character page for a specific character.
     * Call this after adding the widget to the viewport.
     *
     * Populates all sub-widgets (if assigned via Assign* functions) and fires
     * OnCharacterPageReady with the header data.
     *
     * @param Character      The character to display. Must not be null.
     * @param ClassBase      Class DataAsset for growth grades and node list.
     * @param ClassTree      Runtime class skill tree for unlock state.
     * @param WeaponTree1    Primary weapon skill tree (null if not equipped).
     * @param WeaponTree2    Secondary weapon skill tree (null if not equipped or Lv<5).
     */
    UFUNCTION(BlueprintCallable, Category = "Character Page")
    void OpenForCharacter(AVBaseCharacter* Character,
                          UVClassBase* ClassBase,
                          UVSkillTree* ClassTree,
                          UVWeaponSkillTree* WeaponTree1,
                          UVWeaponSkillTree* WeaponTree2);

    /**
     * Refresh all sub-widgets from the current character's state.
     * Call after a level-up, stat change, or status effect change while
     * the page is already open. Cheaper than re-calling OpenForCharacter.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Page")
    void RefreshAllTabs();

    /**
     * Switch to a different tab.
     * Fires OnTabChanged so Blueprint can animate the transition and
     * ensures the new tab's sub-widget is populated.
     *
     * @param NewTab  The tab to switch to.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Page")
    void SwitchTab(EVCharacterPageTab NewTab);

    /**
     * Close the character page.
     * Fires OnCharacterPageClosed. Blueprint plays the close animation and
     * calls RemoveFromParent when the animation ends.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Page")
    void ClosePage();


    // ─────────────────────────────────────────────────────────────────────
    // SUB-WIDGET ASSIGNMENT
    // Blueprint creates each sub-widget in OnCharacterPageReady and calls
    // these to register them with C++ for data population.
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Register the Tab 1 stat sheet sub-widget.
     * Call from Blueprint in OnCharacterPageReady.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Page|Sub-Widgets")
    void AssignStatSheetWidget(UVStatSheetWidget* InWidget);

    /**
     * Register the Tab 3 landmark progression sub-widget.
     * Call from Blueprint in OnCharacterPageReady.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Page|Sub-Widgets")
    void AssignLandmarkWidget(UVLandmarkProgressWidget* InWidget);

    /**
     * Register the Tab 4 active buff panel sub-widget.
     * Call from Blueprint in OnCharacterPageReady.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Page|Sub-Widgets")
    void AssignBuffPanelWidget(UVActiveBuffPanelWidget* InWidget);

    /**
     * Register the Tab 2 skill tree preview sub-widget.
     * Call from Blueprint in OnCharacterPageReady.
     */
    UFUNCTION(BlueprintCallable, Category = "Character Page|Sub-Widgets")
    void AssignSkillTreePreviewWidget(UVSkillTreePreviewWidget* InWidget);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the currently active tab. */
    UFUNCTION(BlueprintPure, Category = "Character Page")
    EVCharacterPageTab GetActiveTab() const;

    /**
     * Returns true if the widget has been populated via OpenForCharacter().
     * Blueprint can guard animation-start calls against this.
     */
    UFUNCTION(BlueprintPure, Category = "Character Page")
    bool IsPageOpen() const;

    /**
     * Returns the display name for the character's race.
     * Blueprint uses this in the always-visible header.
     */
    UFUNCTION(BlueprintPure, Category = "Character Page")
    FText GetCharacterRaceDisplayName() const;

    /**
     * Returns the display name for the character's class.
     * Blueprint uses this in the always-visible header.
     */
    UFUNCTION(BlueprintPure, Category = "Character Page")
    FText GetCharacterClassDisplayName() const;

    /**
     * Returns the current XP as a normalized fraction [0.0–1.0] for the XP bar fill.
     * Reads from the character's BaseStats (CurrentXP / XPToNextLevel).
     * Returns 0.0 if the character is at max level.
     */
    UFUNCTION(BlueprintPure, Category = "Character Page")
    float GetXPBarNormalized() const;

    /**
     * Returns a formatted string showing current XP progress, e.g. "1240 / 2000 XP".
     * Blueprint shows this below the XP bar.
     */
    UFUNCTION(BlueprintPure, Category = "Character Page")
    FText GetXPProgressText() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when OpenForCharacter() completes the initial data setup.
     * Blueprint should:
     *   1. Create and nest all four sub-widgets.
     *   2. Call AssignStatSheetWidget / AssignLandmarkWidget / etc. for each.
     *   3. Populate the always-visible header (portrait, name, race, class, level).
     *   4. Bind the XP bar to GetXPBarNormalized().
     *   5. Show the default tab (Stats).
     *
     * @param CharacterName   The character's display name.
     * @param CharLevel       Current level (e.g. 12).
     * @param bIsShadow       True if the protagonist is still unresolved (shadow form).
     *                        Blueprint shows a silhouette portrait and "???" name.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Character Page")
    void OnCharacterPageReady(const FText& CharacterName, int32 CharLevel, bool bIsShadow);

    /**
     * Fires when SwitchTab() changes the active tab.
     * Blueprint plays the tab switch animation and shows/hides the correct panel.
     *
     * @param NewTab      The tab the player switched to.
     * @param PreviousTab The tab that was active before.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Character Page")
    void OnTabChanged(EVCharacterPageTab NewTab, EVCharacterPageTab PreviousTab);

    /**
     * Fires when RefreshAllTabs() completes.
     * Blueprint may update the header (level display, XP bar) even if no tab change occurred.
     *
     * @param NewLevel  The character's current level after the refresh.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Character Page")
    void OnPageRefreshed(int32 NewLevel);

    /**
     * Fires when ClosePage() is called.
     * Blueprint plays the close animation and calls RemoveFromParent when done.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Character Page")
    void OnCharacterPageClosed();


private:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED DATA
    // ─────────────────────────────────────────────────────────────────────

    /** Cached character for RefreshAllTabs(). */
    UPROPERTY()
    TWeakObjectPtr<AVBaseCharacter> CachedCharacter;

    /** Cached class DataAsset for sub-widget population. */
    UPROPERTY()
    TObjectPtr<UVClassBase> CachedClassBase;

    /** Cached runtime class skill tree. */
    UPROPERTY()
    TWeakObjectPtr<UVSkillTree> CachedClassTree;

    /** Cached primary weapon skill tree. */
    UPROPERTY()
    TWeakObjectPtr<UVWeaponSkillTree> CachedWeaponTree1;

    /** Cached secondary weapon skill tree. */
    UPROPERTY()
    TWeakObjectPtr<UVWeaponSkillTree> CachedWeaponTree2;

    /** Currently active tab. */
    UPROPERTY()
    EVCharacterPageTab ActiveTab = EVCharacterPageTab::Stats;

    /** True once OpenForCharacter() has been called successfully. */
    bool bPageOpen = false;

    // ─────────────────────────────────────────────────────────────────────
    // SUB-WIDGET REFERENCES
    // Assigned by Blueprint after creation in OnCharacterPageReady.
    // ─────────────────────────────────────────────────────────────────────

    UPROPERTY()
    TObjectPtr<UVStatSheetWidget> StatSheetWidget;

    UPROPERTY()
    TObjectPtr<UVLandmarkProgressWidget> LandmarkWidget;

    UPROPERTY()
    TObjectPtr<UVActiveBuffPanelWidget> BuffPanelWidget;

    UPROPERTY()
    TObjectPtr<UVSkillTreePreviewWidget> SkillTreePreviewWidget;

    // ─────────────────────────────────────────────────────────────────────
    // INTERNAL HELPERS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the sub-widget for the currently active tab.
     * Called by SwitchTab() when the tab changes, and by RefreshAllTabs()
     * for all tabs simultaneously.
     *
     * @param Tab   The tab whose sub-widget should be refreshed.
     */
    void PopulateTab(EVCharacterPageTab Tab);

    /**
     * Determine whether this character is a shadow protagonist (pre-creation).
     * Used by OnCharacterPageReady to set bIsShadow correctly.
     * Returns false for companions and post-creation protagonists.
     */
    bool GetIsShadowProtagonist(AVBaseCharacter* Character) const;
};
