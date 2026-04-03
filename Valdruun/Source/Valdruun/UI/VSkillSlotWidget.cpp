#include "VSkillSlotWidget.h"
#include "../Classes/VSkillNode.h"
#include "../Classes/VSkillStateTracker.h"

// ─────────────────────────────────────────────────────────────────────────────
// INITIALIZATION
// ─────────────────────────────────────────────────────────────────────────────

void UVSkillSlotWidget::InitializeSlot(const FVSkillTrackerEntry& Entry,
                                       UVSkillStateTracker* Tracker)
{
    if (!Entry.NodeData)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillSlotWidget::InitializeSlot: Entry has null NodeData. Slot not initialized."));
        return;
    }

    // Store identity  -  NodeID never changes after init for this slot instance.
    CachedNodeID  = Entry.NodeData->NodeID;
    CachedEntry   = Entry;
    CachedTracker = Tracker;
    bIsInitialized = true;

    // Fire Blueprint hook to update all visual bindings in one go.
    const bool bShowCooldown = Entry.CurrentCooldown > 0;
    OnSlotDataReady(Entry.bAvailableThisTurn, bShowCooldown, Entry.CurrentCooldown);

    // Fire glow state so Blueprint starts the correct animation from the first frame.
    OnGlowStateChanged(ShouldShowSignatureGlow(), ShouldShowForbiddenGlow());
}

void UVSkillSlotWidget::RefreshSlotState()
{
    if (!bIsInitialized)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillSlotWidget::RefreshSlotState: Called before InitializeSlot(). No-op."));
        return;
    }

    if (!CachedTracker.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillSlotWidget::RefreshSlotState: CachedTracker is invalid. "
                 "Slot '%s' cannot refresh."),
            *CachedNodeID.ToString());
        return;
    }

    // Re-fetch the latest entry from the live tracker.
    bool bFound = false;
    CachedEntry = CachedTracker->GetSkillEntry(CachedNodeID, bFound);

    if (!bFound)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("VSkillSlotWidget::RefreshSlotState: NodeID '%s' no longer tracked. "
                 "Was ResetForNewBattle() called mid-menu?"),
            *CachedNodeID.ToString());
        return;
    }

    // Notify Blueprint of the updated state.
    const bool bShowCooldown = CachedEntry.CurrentCooldown > 0;
    OnSlotDataReady(CachedEntry.bAvailableThisTurn, bShowCooldown, CachedEntry.CurrentCooldown);
    OnGlowStateChanged(ShouldShowSignatureGlow(), ShouldShowForbiddenGlow());
}

// ─────────────────────────────────────────────────────────────────────────────
// CLICK / HOVER INPUT
// ─────────────────────────────────────────────────────────────────────────────

void UVSkillSlotWidget::NativeOnSlotClicked()
{
    if (!bIsInitialized)
    {
        return;
    }

    // Unavailable skills do not respond to clicks.
    // Blueprint should also set the button IsEnabled = false for visual consistency,
    // but this guard prevents the delegate from firing even if that was missed.
    if (!CachedEntry.bAvailableThisTurn)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("VSkillSlotWidget: Click on unavailable skill '%s' ignored."),
            *CachedNodeID.ToString());
        return;
    }

    OnSlotClicked.Broadcast(CachedNodeID);
}

void UVSkillSlotWidget::NativeOnSlotHovered()
{
    if (!bIsInitialized)
    {
        return;
    }
    OnSlotHovered.Broadcast(CachedNodeID);
}

void UVSkillSlotWidget::NativeOnSlotUnhovered()
{
    if (!bIsInitialized)
    {
        return;
    }
    OnSlotUnhovered.Broadcast(CachedNodeID);
}

// ─────────────────────────────────────────────────────────────────────────────
// PURE QUERIES
// ─────────────────────────────────────────────────────────────────────────────

FName UVSkillSlotWidget::GetNodeID() const
{
    return CachedNodeID;
}

bool UVSkillSlotWidget::IsAvailableThisTurn() const
{
    return CachedEntry.bAvailableThisTurn;
}

int32 UVSkillSlotWidget::GetCurrentCooldown() const
{
    return CachedEntry.CurrentCooldown;
}

FText UVSkillSlotWidget::GetUnavailableTooltipText() const
{
    if (CachedEntry.bAvailableThisTurn)
    {
        return FText::GetEmpty();
    }
    return BuildTooltipText(CachedEntry.UnavailableReason, CachedEntry);
}

bool UVSkillSlotWidget::ShouldShowSignatureGlow() const
{
    if (!CachedEntry.NodeData)
    {
        return false;
    }
    // Only glow when the skill is BOTH a Signature type AND available to use.
    // Showing the glow on a greyed-out slot would confuse the player.
    return CachedEntry.bAvailableThisTurn
        && CachedEntry.NodeData->NodeType == EVSkillNodeType::Signature;
}

bool UVSkillSlotWidget::ShouldShowForbiddenGlow() const
{
    if (!CachedEntry.NodeData)
    {
        return false;
    }
    // Only glow when the Forbidden skill is available to use.
    return CachedEntry.bAvailableThisTurn
        && CachedEntry.NodeData->NodeType == EVSkillNodeType::Forbidden;
}

FText UVSkillSlotWidget::GetMPCostText() const
{
    if (!CachedEntry.NodeData)
    {
        return FText::GetEmpty();
    }

    // Forbidden Techniques drain all remaining MP  -  show "All MP" instead of a number.
    if (CachedEntry.NodeData->IsAllMPSkill())
    {
        return NSLOCTEXT("VSkillSlot", "AllMP", "All MP");
    }

    // Zero MP cost = passive or free skill.
    if (CachedEntry.NodeData->MPCost <= 0.0f)
    {
        return FText::GetEmpty();
    }

    // Format as "12 MP"  -  round to int because fractional MP costs are never shown.
    return FText::Format(
        NSLOCTEXT("VSkillSlot", "MPCostFmt", "{0} MP"),
        FText::AsNumber(FMath::RoundToInt(CachedEntry.NodeData->MPCost)));
}

UTexture2D* UVSkillSlotWidget::GetSkillIcon() const
{
    if (!CachedEntry.NodeData)
    {
        return nullptr;
    }
    return CachedEntry.NodeData->SkillIcon;
}

FLinearColor UVSkillSlotWidget::GetSkillIconColor() const
{
    if (!CachedEntry.NodeData)
    {
        return FLinearColor::White;
    }
    return CachedEntry.NodeData->SkillIconColor;
}

FText UVSkillSlotWidget::GetSkillName() const
{
    if (!CachedEntry.NodeData)
    {
        return FText::GetEmpty();
    }
    return CachedEntry.NodeData->NodeName;
}

UTexture2D* UVSkillSlotWidget::GetGlowTexture() const
{
    if (!CachedEntry.NodeData)
    {
        return nullptr;
    }

    // Return the appropriate glow texture based on node type.
    // Glow textures are optional  -  Blueprint falls back to a procedural glow if null.
    switch (CachedEntry.NodeData->NodeType)
    {
    case EVSkillNodeType::Signature:
        return CachedEntry.NodeData->SignatureGlowTexture;
    case EVSkillNodeType::Forbidden:
        return CachedEntry.NodeData->ForbiddenGlowTexture;
    default:
        return nullptr;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// INTERNAL HELPERS
// ─────────────────────────────────────────────────────────────────────────────

FText UVSkillSlotWidget::BuildTooltipText(EVSkillUnavailableReason Reason,
                                          const FVSkillTrackerEntry& Entry)
{
    switch (Reason)
    {
    case EVSkillUnavailableReason::Available:
        return FText::GetEmpty();

    case EVSkillUnavailableReason::NotUnlocked:
        return NSLOCTEXT("VSkillSlot", "NotUnlocked", "Not Unlocked");

    case EVSkillUnavailableReason::IsPassive:
        return NSLOCTEXT("VSkillSlot", "IsPassive", "Passive  -  always active");

    case EVSkillUnavailableReason::OnCooldown:
        // Show the exact number of turns remaining so the player can plan ahead.
        return FText::Format(
            NSLOCTEXT("VSkillSlot", "OnCooldown", "On Cooldown ({0} turns)"),
            FText::AsNumber(Entry.CurrentCooldown));

    case EVSkillUnavailableReason::InsufficientMP:
        return NSLOCTEXT("VSkillSlot", "NoMP", "Not enough MP");

    case EVSkillUnavailableReason::LevelRequirementNotMet:
        // Include the required level so the player knows their target.
        if (Entry.NodeData)
        {
            return FText::Format(
                NSLOCTEXT("VSkillSlot", "LevelGate", "Requires Level {0}"),
                FText::AsNumber(Entry.NodeData->GetEffectiveMinLevel()));
        }
        return NSLOCTEXT("VSkillSlot", "LevelGateGeneric", "Level requirement not met");

    case EVSkillUnavailableReason::ActionSlotUsed:
        return NSLOCTEXT("VSkillSlot", "SlotUsed", "Action slot already used this turn");

    case EVSkillUnavailableReason::ForbiddenAlreadyUsed:
        return NSLOCTEXT("VSkillSlot", "ForbiddenUsed", "Forbidden Technique already used this battle");

    default:
        return NSLOCTEXT("VSkillSlot", "Unknown", "Unavailable");
    }
}
