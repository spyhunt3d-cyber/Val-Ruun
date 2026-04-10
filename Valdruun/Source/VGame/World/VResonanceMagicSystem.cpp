#include "World/VResonanceMagicSystem.h"
#include "World/VNullAnchorManager.h"
#include "World/VLeyLineSubsystem.h"
#include "World/VNullAnchorData.h"
#include "Items/VInventoryComponent.h"
#include "Characters/VBaseCharacter.h"
#include "Combat/VDamageCalculator.h"
#include "VGameConstants.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVResonanceMagicSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    // No data assets to register — all configuration lives in VGameConstants.
    // Subsystem references are fetched lazily per call (see GetNullAnchorManager()).
}

void UVResonanceMagicSystem::Deinitialize()
{
    // Nothing to clean up currently. Included as the standard lifecycle hook for
    // future serialization support (e.g. tracking disc-use history for achievements).
    Super::Deinitialize();
}


// =============================================================================
// NULL ANCHOR WEAKENING
// =============================================================================

bool UVResonanceMagicSystem::WeakenAnchor(FName AnchorID,
                                           UVInventoryComponent* PlayerInventory,
                                           int32 DiscCountToUse)
{
    // Guard: precondition check before any state changes.
    if (!CanWeakenAnchor(AnchorID, PlayerInventory, DiscCountToUse))
    {
        // CanWeakenAnchor already logs specific failure reasons.
        return false;
    }

    // ── Step 1: Advance anchor to PartiallyWeakened via VNullAnchorManager ──
    // This halves the anchor's NullriftOutputRate (AnchorWeakenedOutputMultiplier).
    // The base effect is always the same regardless of disc count.
    UVNullAnchorManager* AnchorManager = GetNullAnchorManager();
    if (!AnchorManager)
    {
        return false;
    }
    AnchorManager->SetAnchorState(AnchorID, EVAnchorState::PartiallyWeakened);

    // ── Step 2: Extra-disc bonus — immediate zone cleanse ───────────────────
    // Each disc beyond the first cleanses ResonanceDiscExtraCleansePerDisc (0.10)
    // of Nullrift from the anchor's zone. Multiple discs = faster area recovery.
    const int32 ExtraDiscs = DiscCountToUse - 1;
    if (ExtraDiscs > 0)
    {
        const FName ZoneID = GetAnchorZoneID(AnchorID);
        if (!ZoneID.IsNone())
        {
            UVLeyLineSubsystem* LeyLine = GetLeyLineSubsystem();
            if (LeyLine)
            {
                // Apply the per-extra-disc cleanse amount for each additional disc.
                const float TotalBonus = ExtraDiscs
                    * ValdruunConstants::ResonanceDiscExtraCleansePerDisc;
                LeyLine->CleanseZone(ZoneID, TotalBonus);
            }
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVResonanceMagicSystem::WeakenAnchor — anchor '%s' returned "
                     "NAME_None for ZoneID; extra-disc cleanse skipped."),
                *AnchorID.ToString());
        }
    }

    // ── Step 3: Consume discs from inventory ────────────────────────────────
    // VInventoryComponent::RemoveItem handles the stack decrement and broadcasts
    // OnItemStackChanged so the HUD updates automatically.
    PlayerInventory->RemoveItem(ValdruunConstants::ResonanceDiscItemID, DiscCountToUse);

    // ── Step 4: Broadcast delegate for VFX and audio ────────────────────────
    // VResonanceDiscComponent listens to play the Sevenfold motif fragment.
    // AVNullAnchorActor listens to play OnResonanceDiscUsed() visual event.
    OnAnchorWeakened.Broadcast(AnchorID, DiscCountToUse);

    return true;
}

bool UVResonanceMagicSystem::CanWeakenAnchor(FName AnchorID,
                                              const UVInventoryComponent* PlayerInventory,
                                              int32 DiscCountToUse) const
{
    // Require valid inventory and at least 1 disc requested.
    if (!PlayerInventory || DiscCountToUse < 1)
    {
        return false;
    }

    // Player must have enough discs in inventory.
    if (!PlayerInventory->HasItem(ValdruunConstants::ResonanceDiscItemID, DiscCountToUse))
    {
        return false;
    }

    // Anchor must be in the Discovered state — the one state where weakening applies.
    // Unknown/Located: player hasn't found it yet (disc use not offered).
    // PartiallyWeakened or beyond: already used, double-use blocked.
    UVNullAnchorManager* AnchorManager = GetNullAnchorManager();
    if (!AnchorManager)
    {
        return false;
    }

    const EVAnchorState State = AnchorManager->GetAnchorState(AnchorID);
    return State == EVAnchorState::Discovered;
}


// =============================================================================
// RIFTBORN PASSIVE — NULLRIFT STACK SUPPRESSION
// =============================================================================

float UVResonanceMagicSystem::GetNullriftStackAccumulationMultiplier(
    const UVInventoryComponent* Inventory) const
{
    // Without inventory or without a disc, no reduction is active.
    if (!Inventory)
    {
        return 1.0f;
    }

    // Having any Resonance Disc in inventory activates the passive aura.
    // The disc's mere presence resonates against Nullrift corruption — the player
    // doesn't need to use it. This makes exploring Riftborn-heavy zones safer
    // if the player is preserving discs for anchor weakening.
    if (Inventory->HasItem(ValdruunConstants::ResonanceDiscItemID))
    {
        return 1.0f - ValdruunConstants::ResonanceDiscNullriftStackReduction;
    }

    return 1.0f;
}


// =============================================================================
// NULLHUNTER SKILL GATES
// =============================================================================

int32 UVResonanceMagicSystem::GetDiscCount(const UVInventoryComponent* Inventory) const
{
    // Returns 0 if null — safe to call regardless of game state.
    if (!Inventory)
    {
        return 0;
    }
    return Inventory->GetItemCount(ValdruunConstants::ResonanceDiscItemID);
}

bool UVResonanceMagicSystem::HasDiscEquipped(const UVInventoryComponent* Inventory) const
{
    // VethranBolt and ResonanceLock require exactly 1 disc but do not consume it.
    // The disc acts as a catalyst — its resonant field amplifies the skill.
    return GetDiscCount(Inventory) >= 1;
}

bool UVResonanceMagicSystem::CanUseVethranCascade(
    const UVInventoryComponent* Inventory) const
{
    // All discs discharge on use, so the player is trading anchor-weakening
    // resources for combat power. VethranCascadeMinDiscCount = 2.
    return GetDiscCount(Inventory) >= ValdruunConstants::VethranCascadeMinDiscCount;
}

FVDamageResult UVResonanceMagicSystem::ExecuteVethranCascade(
    UVInventoryComponent* PlayerInventory,
    AVBaseCharacter* Attacker,
    AVBaseCharacter* Target)
{
    // Guard: validate all pointers and precondition.
    if (!PlayerInventory || !Attacker || !Target)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVResonanceMagicSystem::ExecuteVethranCascade — null pointer "
                 "passed; returning zero damage result."));
        return FVDamageResult{};
    }

    const int32 DiscCount = GetDiscCount(PlayerInventory);
    if (DiscCount < ValdruunConstants::VethranCascadeMinDiscCount)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVResonanceMagicSystem::ExecuteVethranCascade — player has %d "
                 "discs but %d required. Returning zero damage result."),
            DiscCount, ValdruunConstants::VethranCascadeMinDiscCount);
        return FVDamageResult{};
    }

    // ── Step 1: Build True Damage params ────────────────────────────────────
    // Start from the Resonance template — bIsTrueDamage is pre-set to true.
    // SkillMultiplier = DiscCount × VethranCascadeMultiplierPerDisc (2.0).
    // All discs resonating together multiplies the output — more sacrifice, more power.
    FVDamageParams Params = MakeResonanceDamageParams();
    // Use GetStatWithModifiers() — includes all active buff/debuff modifiers.
    // BaseStats are the raw numbers; VBaseCharacter's comment explicitly forbids
    // using them directly for gameplay math.
    Params.AttackerStats   = Attacker->GetStatWithModifiers();
    Params.DefenderStats   = Target->GetStatWithModifiers();
    Params.SkillMultiplier = static_cast<float>(DiscCount)
                             * ValdruunConstants::VethranCascadeMultiplierPerDisc;
    Params.bIsPhysical     = false;  // Resonance cascade is a magical discharge, not melee

    // ── Step 2: Resolve damage via the central calculator ───────────────────
    // True Damage skips the DefenseReduction step in CalculateDamage.
    // Result.bWasTrueDamage = true, which Blueprint reads to show "RESONANCE" label.
    FVDamageResult Result = UVDamageCalculator::CalculateDamage(Params);

    // ── Step 3: Consume all discs from inventory ─────────────────────────────
    // Discs "discharge" — they are spent in the cascade and removed from inventory.
    // This is the tradeoff: sacrificing all anchor-weakening resources for one hit.
    PlayerInventory->RemoveItem(ValdruunConstants::ResonanceDiscItemID, DiscCount);

    // ── Step 4: Broadcast so VFX and audio respond ───────────────────────────
    // Blueprint combat widget shows all discs shattering in sync with the hit.
    OnVethranCascade.Broadcast(DiscCount);

    return Result;
}


// =============================================================================
// TRUE DAMAGE HELPER
// =============================================================================

FVDamageParams UVResonanceMagicSystem::MakeResonanceDamageParams()
{
    FVDamageParams Params;
    // Mark as True Damage — VDamageCalculator skips the DefenseReduction step.
    Params.bIsTrueDamage   = true;
    // Resonance Magic is non-elemental. It does not align to any kingdom element —
    // it is the force that predates and underlies all nine elemental networks.
    Params.AttackElement   = EVElementType::None;
    // Default to 1.0 — callers override this for the specific skill being used.
    Params.SkillMultiplier = 1.0f;
    return Params;
}


// =============================================================================
// PRIVATE HELPERS
// =============================================================================

FName UVResonanceMagicSystem::GetAnchorZoneID(FName AnchorID) const
{
    // Retrieve the DataAsset for this anchor to read its ZoneID.
    // Returns NAME_None if the anchor is not registered.
    UVNullAnchorManager* AnchorManager = GetNullAnchorManager();
    if (!AnchorManager)
    {
        return NAME_None;
    }

    const UVNullAnchorData* Data = AnchorManager->GetAnchorData(AnchorID);
    if (!Data)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVResonanceMagicSystem::GetAnchorZoneID — no data for anchor '%s'."),
            *AnchorID.ToString());
        return NAME_None;
    }

    return Data->ZoneID;
}

UVNullAnchorManager* UVResonanceMagicSystem::GetNullAnchorManager() const
{
    // Fetch fresh each call — not cached. GameInstanceSubsystems are stable for
    // the session; the pattern avoids storing TWeakObjectPtr to a sibling subsystem.
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVResonanceMagicSystem::GetNullAnchorManager — GameInstance is null."));
        return nullptr;
    }

    UVNullAnchorManager* Manager = GI->GetSubsystem<UVNullAnchorManager>();
    if (!Manager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVResonanceMagicSystem::GetNullAnchorManager — "
                 "UVNullAnchorManager subsystem not found."));
    }
    return Manager;
}

UVLeyLineSubsystem* UVResonanceMagicSystem::GetLeyLineSubsystem() const
{
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        return nullptr;
    }

    UVLeyLineSubsystem* Subsystem = GI->GetSubsystem<UVLeyLineSubsystem>();
    if (!Subsystem)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVResonanceMagicSystem::GetLeyLineSubsystem — "
                 "UVLeyLineSubsystem subsystem not found."));
    }
    return Subsystem;
}
