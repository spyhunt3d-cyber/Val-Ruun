#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../VTypes.h"
#include "VSkillTreePreviewWidget.generated.h"

class AVBaseCharacter;
class UVClassBase;
class UVSkillTree;
class UVWeaponSkillTree;
class UVSkillNode;


/**
 * Display data for one skill node in the preview tree.
 * VSkillTreePreviewWidget builds one of these per node and fires them to
 * Blueprint so it can render the node card without holding a raw pointer.
 *
 * Phase 70.
 */
USTRUCT(BlueprintType)
struct FVSkillNodePreviewData
{
    GENERATED_BODY()

    /** The node's unique ID (used to look up unlock state). */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    FName NodeID;

    /** Display name of the skill (e.g. "Cleave Strike"). */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    FText NodeName;

    /** Short description shown in the hover tooltip. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    FText NodeDescription;

    /** Tier 1–5 — controls layout position in the vertical tree. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    int32 NodeTier = 1;

    /** SP cost to unlock this node. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    int32 SPCost = 1;

    /** True if this character has already unlocked this node. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bIsUnlocked = false;

    /**
     * True if this node is currently unlockable (prerequisites met, level met,
     * SP available). Blueprint can show an "unlock available" indicator.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    bool bCanUnlockNow = false;

    /** The node's type: Standard / Signature / Forbidden / Mastery. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    EVSkillNodeType NodeType = EVSkillNodeType::Standard;

    /**
     * The minimum level required to unlock this node.
     * Respects GetEffectiveMinLevel() — Signature=16, Forbidden=25.
     * Blueprint shows a lock icon with this level when bCanUnlockNow is false.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    int32 EffectiveMinLevel = 1;

    /** Skill icon texture (from Patch J VSkillNode::SkillIcon). Null = Blueprint fallback. */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    TObjectPtr<UTexture2D> SkillIcon;

    /** Icon tint color (from Patch J VSkillNode::SkillIconColor). */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    FLinearColor SkillIconColor = FLinearColor::White;

    /**
     * Prerequisites node IDs — nodes in this list must be unlocked before
     * this node can be unlocked. Blueprint uses these for drawing connection lines.
     */
    UPROPERTY(BlueprintReadOnly, Category = "Skill Preview")
    TArray<FName> PrerequisiteNodeIDs;
};


/**
 * Which tab is currently visible in VSkillTreePreviewWidget.
 * Phase 70.
 */
UENUM(BlueprintType)
enum class EVSkillPreviewTab : uint8
{
    ClassTree       UMETA(DisplayName = "Class Skill Tree"),
    WeaponSlot1     UMETA(DisplayName = "Weapon Slot 1"),
    WeaponSlot2     UMETA(DisplayName = "Weapon Slot 2 (Lv5+)")
};


/**
 * UVSkillTreePreviewWidget
 *
 * The content of Tab 2 in VCharacterPageWidget.
 * Shows the character's class skill tree and weapon skill tree(s) in read-only mode.
 * The player cannot spend SP from this panel — they use VSkillTreeWidget for that.
 *
 * THREE TABS:
 *   Tab 1 — Class Tree:   All 8 class nodes across 5 tiers.
 *   Tab 2 — Weapon Slot 1: The primary weapon's 5 nodes.
 *   Tab 3 — Weapon Slot 2: The secondary weapon's 5 nodes (hidden until Lv5).
 *
 * LOCKED NODE VISUALS:
 *   Standard locked:   Greyed out + SP cost badge.
 *   Signature locked:  Amber lock icon + "Requires Level 16" label.
 *   Forbidden locked:  Red lock icon + "Requires Level 25" label + vague hint.
 *   Mastery locked:    Standard grey + SP cost.
 *
 * SECOND WEAPON TAB GATE:
 *   Below Level 5 — tab is shown but disabled with a "Unlocks at Level 5" message.
 *   Level 5+       — tab is enabled and shows the weapon tree.
 *
 * Phase 70.
 */
UCLASS(Abstract)
class VALDRUUN_API UVSkillTreePreviewWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // SETUP
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate the class skill tree tab.
     * Call when the character page tab opens or after a skill is unlocked.
     *
     * @param Character   The character to show trees for. Must not be null.
     * @param ClassBase   The class DataAsset (for node definitions).
     * @param ClassTree   The runtime skill tree (for unlock state).
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Tree Preview")
    void PopulateClassTree(AVBaseCharacter* Character,
                           UVClassBase* ClassBase,
                           UVSkillTree* ClassTree);

    /**
     * Populate the weapon skill tree tabs (Slot 1 and/or Slot 2).
     * Pass null for either WeaponTree parameter if that weapon slot is empty.
     * Call after PopulateClassTree(), and again whenever a weapon is changed.
     *
     * @param WeaponTree1  Primary weapon's skill tree. Null = slot empty.
     * @param WeaponTree2  Secondary weapon's skill tree. Null = slot empty or below Lv5.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Tree Preview")
    void PopulateWeaponTrees(UVWeaponSkillTree* WeaponTree1,
                             UVWeaponSkillTree* WeaponTree2);

    /**
     * Switch which tab is visible.
     * Fires OnTabChanged with the new tab's node data.
     *
     * @param NewTab  The tab to switch to.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Tree Preview")
    void SetActiveTab(EVSkillPreviewTab NewTab);


    // ─────────────────────────────────────────────────────────────────────
    // QUERIES
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the currently visible tab. */
    UFUNCTION(BlueprintPure, Category = "Skill Tree Preview")
    EVSkillPreviewTab GetActiveTab() const;

    /**
     * Returns true if the character meets the level requirement for a second
     * weapon slot (SecondWeaponSlotLevel = 5). Used by Blueprint to show the
     * slot 2 tab as enabled or disabled.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Tree Preview")
    bool IsSecondWeaponSlotUnlocked() const;

    /**
     * Returns total SP spent across all unlocked nodes in the class tree.
     * Blueprint shows this as "X / 28 SP spent" in the class tab header.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Tree Preview")
    int32 GetClassTreeSPSpent() const;

    /**
     * Returns the total possible SP cost for the full class tree (always 28).
     * Used alongside GetClassTreeSPSpent() for the progress label.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Tree Preview")
    int32 GetClassTreeSPTotal() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires after PopulateClassTree() builds all 8 nodes.
     * Blueprint creates one node card widget per entry, laid out in 5 tiers.
     *
     * @param ClassNodes   Array of 8 FVSkillNodePreviewData in tier order.
     * @param ClassName    Localized class name for the tab header.
     * @param CharLevel    Current character level (for lock comparisons in Blueprint).
     * @param AvailableSP  Unspent SP available for unlocking.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Tree Preview")
    void OnClassTreeReady(const TArray<FVSkillNodePreviewData>& ClassNodes,
                          const FText& ClassName, int32 CharLevel, int32 AvailableSP);

    /**
     * Fires after PopulateWeaponTrees() builds the weapon node data.
     * Blueprint creates one node card per entry per weapon slot.
     *
     * @param Slot1Nodes          Weapon Slot 1 nodes. Empty if weapon not equipped.
     * @param Slot2Nodes          Weapon Slot 2 nodes. Empty if weapon not equipped.
     * @param bSlot2Locked        True if the character is below SecondWeaponSlotLevel (5).
     *                            Blueprint shows a "Unlocks at Level 5" overlay on the tab.
     * @param Slot1WeaponName     Display name of the Slot 1 weapon type. Empty if none.
     * @param Slot2WeaponName     Display name of the Slot 2 weapon type. Empty if none.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Tree Preview")
    void OnWeaponTreesReady(const TArray<FVSkillNodePreviewData>& Slot1Nodes,
                            const TArray<FVSkillNodePreviewData>& Slot2Nodes,
                            bool bSlot2Locked,
                            const FText& Slot1WeaponName,
                            const FText& Slot2WeaponName);

    /**
     * Fires when SetActiveTab() changes the visible tab.
     * Blueprint plays the tab switch animation and brings the correct panel forward.
     *
     * @param NewTab  The newly active tab.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Tree Preview")
    void OnTabChanged(EVSkillPreviewTab NewTab);


private:

    /** Cached character level for SP-available and slot-unlock queries. */
    UPROPERTY()
    int32 CachedCharLevel = 0;

    /** Cached unspent SP for bCanUnlockNow on node entries. */
    UPROPERTY()
    int32 CachedAvailableSP = 0;

    /** Cached class tree for unlock state queries. */
    UPROPERTY()
    TWeakObjectPtr<UVSkillTree> CachedClassTree;

    /** Currently visible tab. */
    UPROPERTY()
    EVSkillPreviewTab ActiveTab = EVSkillPreviewTab::ClassTree;

    /**
     * Build FVSkillNodePreviewData for one UVSkillNode.
     * Uses the class tree's unlock state and the character's level/SP to
     * fill bIsUnlocked, bCanUnlockNow, and EffectiveMinLevel.
     *
     * @param Node      The node DataAsset to build display data from.
     * @param ClassTree The runtime tree for unlock state (may be null).
     * @param CharLevel The character's current level.
     * @param AvailableSP The character's unspent SP.
     * @return          Fully populated preview struct ready for Blueprint.
     */
    static FVSkillNodePreviewData BuildClassNodePreview(UVSkillNode* Node,
                                                         UVSkillTree* ClassTree,
                                                         int32 CharLevel,
                                                         int32 AvailableSP);

    /**
     * Build FVSkillNodePreviewData for one UVSkillNode in a weapon tree.
     * Similar to BuildClassNodePreview but uses UVWeaponSkillTree for unlock state.
     *
     * @param Node        The node DataAsset.
     * @param WeaponTree  The per-character weapon tree (may be null).
     * @param CharLevel   The character's current level.
     * @param AvailableSP The character's unspent SP.
     * @return            Populated preview struct.
     */
    static FVSkillNodePreviewData BuildWeaponNodePreview(UVSkillNode* Node,
                                                          UVWeaponSkillTree* WeaponTree,
                                                          int32 CharLevel,
                                                          int32 AvailableSP);
};
