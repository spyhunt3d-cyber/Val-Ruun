#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../Classes/VSkillStateTracker.h"  // FVSkillTrackerEntry, EVSkillUnavailableReason
#include "VSkillSlotWidget.generated.h"

// Forward declarations — full headers in the .cpp.
class UVSkillNode;
class UVSkillStateTracker;

// Fires when the player clicks this slot to confirm skill selection.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnSkillSlotClicked, FName, NodeID);

// Fires when the player hovers over this slot (mouse/gamepad focus).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnSkillSlotHovered, FName, NodeID);

// Fires when the player moves hover away from this slot.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVOnSkillSlotUnhovered, FName, NodeID);

/**
 * UVSkillSlotWidget
 *
 * A single skill entry in the in-combat skill menu.
 * One instance per skill listed in VInCombatSkillMenuWidget.
 *
 * VISUAL STATES (Blueprint implements these from the BlueprintImplementableEvents)
 * ─────────────────────────────────────────────────────────────────────────────────
 * Available:        Full-color icon, name, MP cost — selectable
 * Greyed/Locked:    Desaturated, reason tooltip on hover (e.g. "On Cooldown: 2 turns")
 * Signature glow:   Amber pulsing border — skill type is EVSkillNodeType::Signature
 *                   AND the skill is available this turn
 * Forbidden glow:   Red pulsing border — skill type is EVSkillNodeType::Forbidden
 *                   AND the skill is available this turn (MP > 0, not yet used)
 * Cooldown overlay: A counter badge showing CurrentCooldown turns remaining
 *                   Displayed whenever CurrentCooldown > 0
 *
 * USAGE
 * ──────
 * 1. VInCombatSkillMenuWidget creates one VSkillSlotWidget per tracked skill.
 * 2. Calls InitializeSlot(Entry, Tracker) once per skill.
 * 3. When the player confirms their skill choice in the menu, Blueprint calls
 *    NativeOnSlotClicked() which broadcasts OnSlotClicked(NodeID).
 * 4. VInCombatSkillMenuWidget binds OnSlotClicked to its own SelectSkill() path.
 *
 * Phase 35.
 */
UCLASS(Abstract)
class VALDRUUN_API UVSkillSlotWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────
    // DELEGATES
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Fires when the player clicks (or gamepad-confirms) this slot.
     * VInCombatSkillMenuWidget binds this to its SelectSkill() path.
     */
    UPROPERTY(BlueprintAssignable, Category = "Skill Slot")
    FVOnSkillSlotClicked OnSlotClicked;

    /**
     * Fires when the player hovers over this slot.
     * VInCombatSkillMenuWidget binds this to HandleSkillHovered().
     */
    UPROPERTY(BlueprintAssignable, Category = "Skill Slot")
    FVOnSkillSlotHovered OnSlotHovered;

    /**
     * Fires when the player moves hover away from this slot.
     * VInCombatSkillMenuWidget binds this to HandleSkillUnhovered().
     */
    UPROPERTY(BlueprintAssignable, Category = "Skill Slot")
    FVOnSkillSlotUnhovered OnSlotUnhovered;


    // ─────────────────────────────────────────────────────────────────────
    // INITIALIZATION
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Populate this slot from a skill tracker entry.
     * Call once per skill when VInCombatSkillMenuWidget opens the skill menu.
     *
     * Fires OnSlotDataReady so Blueprint can update the icon, name, MP cost,
     * and all visual state flags in one pass.
     *
     * @param Entry    The full skill tracker state from UVSkillStateTracker.
     * @param Tracker  Weak reference to the tracker for live re-queries.
     *                 VInCombatSkillMenuWidget passes its cached tracker ref.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Slot")
    void InitializeSlot(const FVSkillTrackerEntry& Entry,
                        UVSkillStateTracker* Tracker);

    /**
     * Refresh the slot's visual state without re-initializing identity.
     * Call this after a skill is used (NotifySkillUsed fires) so the slot
     * immediately greys out or shows an updated cooldown number.
     *
     * Reads the current state from the cached Tracker.
     * No-op if InitializeSlot() was never called (logs a warning).
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Slot")
    void RefreshSlotState();


    // ─────────────────────────────────────────────────────────────────────
    // CLICK / HOVER INPUT
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Call this from the Blueprint button's OnClicked event to trigger the
     * OnSlotClicked delegate. Does nothing if the skill is unavailable —
     * unavailable slots do not respond to clicks (greyed-out UMG buttons
     * should also be set to IsEnabled = false in Blueprint for consistency).
     *
     * BlueprintCallable so Blueprint button can call it directly.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Slot")
    void NativeOnSlotClicked();

    /**
     * Call this from the Blueprint button's OnHovered event.
     * Broadcasts OnSlotHovered so VInCombatSkillMenuWidget shows the hover preview.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Slot")
    void NativeOnSlotHovered();

    /**
     * Call this from the Blueprint button's OnUnhovered event.
     * Broadcasts OnSlotUnhovered.
     */
    UFUNCTION(BlueprintCallable, Category = "Skill Slot")
    void NativeOnSlotUnhovered();


    // ─────────────────────────────────────────────────────────────────────
    // PURE QUERIES (Blueprint reads these to drive visual binding)
    // ─────────────────────────────────────────────────────────────────────

    /** Returns the NodeID of the skill this slot represents. Empty if not initialized. */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    FName GetNodeID() const;

    /** True if the skill is usable this turn (no cooldown, enough MP, slot open). */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    bool IsAvailableThisTurn() const;

    /** Returns the cooldown remaining (0 = ready). Blueprint drives the counter badge. */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    int32 GetCurrentCooldown() const;

    /**
     * Returns a human-readable tooltip explaining why the skill is unavailable.
     * E.g. "On Cooldown: 2 turns", "Not enough MP", "Already used this battle".
     * Returns an empty FText when the skill is available.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    FText GetUnavailableTooltipText() const;

    /**
     * True when this slot should show the amber Signature glow.
     * Condition: NodeType == Signature AND bAvailableThisTurn.
     * Glow disappears when the skill is greyed out to avoid confusing the player.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    bool ShouldShowSignatureGlow() const;

    /**
     * True when this slot should show the red Forbidden glow.
     * Condition: NodeType == Forbidden AND bAvailableThisTurn.
     */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    bool ShouldShowForbiddenGlow() const;

    /**
     * Returns the MP cost text to display: "12 MP" for normal skills, "All MP"
     * for Forbidden Techniques, empty FText for passives (MPCost == 0).
     */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    FText GetMPCostText() const;

    /** Returns the skill icon texture (UVSkillNode::SkillIcon). Null if not set. */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    UTexture2D* GetSkillIcon() const;

    /** Returns the icon tint color (UVSkillNode::SkillIconColor). White if not set. */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    FLinearColor GetSkillIconColor() const;

    /** Returns the display name of the skill (UVSkillNode::NodeName). */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    FText GetSkillName() const;

    /**
     * Returns the correct glow texture for this slot:
     *   Signature: UVSkillNode::SignatureGlowTexture
     *   Forbidden: UVSkillNode::ForbiddenGlowTexture
     *   Other: nullptr (no glow overlay)
     */
    UFUNCTION(BlueprintPure, Category = "Skill Slot")
    UTexture2D* GetGlowTexture() const;


    // ─────────────────────────────────────────────────────────────────────
    // BLUEPRINT HOOKS
    // ─────────────────────────────────────────────────────────────────────

    /**
     * Called after InitializeSlot() or RefreshSlotState() has updated all
     * cached data. Blueprint should:
     *   - Set the icon texture and color
     *   - Set the skill name text
     *   - Set the MP cost text
     *   - Enable/disable the click button (bIsAvailable)
     *   - Show or hide the cooldown badge (bShowCooldown, CooldownCount)
     *   - Apply greyed-out visual if !bIsAvailable
     *
     * @param bIsAvailable  True if the skill can be used this turn.
     * @param bShowCooldown True if a cooldown counter badge should be shown.
     * @param CooldownCount Turns remaining (only meaningful when bShowCooldown).
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Slot")
    void OnSlotDataReady(bool bIsAvailable, bool bShowCooldown, int32 CooldownCount);

    /**
     * Called when the visual glow state changes (e.g. skill went from available
     * to unavailable mid-combat due to action slot being spent).
     * Blueprint plays the glow on/off animation here.
     *
     * @param bShowSignatureGlow  True = show amber Signature aura.
     * @param bShowForbiddenGlow  True = show red Forbidden aura.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Skill Slot")
    void OnGlowStateChanged(bool bShowSignatureGlow, bool bShowForbiddenGlow);


private:

    // ─────────────────────────────────────────────────────────────────────
    // CACHED STATE (populated by InitializeSlot, updated by RefreshSlotState)
    // ─────────────────────────────────────────────────────────────────────

    /** The NodeID this slot represents. Empty until InitializeSlot() is called. */
    UPROPERTY()
    FName CachedNodeID;

    /** The latest tracker entry data for this skill. Updated by RefreshSlotState(). */
    UPROPERTY()
    FVSkillTrackerEntry CachedEntry;

    /**
     * Weak reference to the VSkillStateTracker that owns this skill's state.
     * Used by RefreshSlotState() to re-query live data without storing a full copy.
     */
    UPROPERTY()
    TWeakObjectPtr<UVSkillStateTracker> CachedTracker;

    /** True after InitializeSlot() has been called at least once. */
    bool bIsInitialized = false;

    /**
     * Build the human-readable tooltip text for a given unavailability reason.
     * Centralizes all "reason → text" mapping so Blueprint never hardcodes these strings.
     *
     * @param Reason  The reason the skill cannot be used.
     * @param Entry   The tracker entry for this skill (used to read cooldown count).
     * @return        NSLOCTEXT-wrapped FText describing the reason.
     */
    static FText BuildTooltipText(EVSkillUnavailableReason Reason,
                                  const FVSkillTrackerEntry& Entry);
};
