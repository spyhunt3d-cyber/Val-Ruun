#include "VVeilboundDetectionSystem.h"

// Inventory — used to check for the Veilbound Identification Kit (Method 1).
#include "Items/VInventoryComponent.h"

// Skill tree — used to check for the Null Scent passive (Method 2).
#include "VSkillTree.h"

// Quest manager — used to write the ExposureFlag when an agent is exposed.
#include "Quests/VQuestManager.h"

// City standing — used to apply the ExposureStandingReward when an agent is exposed.
#include "Quests/VCityStanding.h"

#include "Engine/GameInstance.h"


// =============================================================================
// ITEM ID CONSTANTS
// ItemID for the Veilbound Identification Kit (Black Market, 600 UM).
// GDD § 8.1 — Black Market inventory.
// =============================================================================
namespace VeilboundItemIDs
{
    /** FName key used in VInventoryComponent for the Veilbound Identification Kit. */
    const FName VeilboundKit = FName("VeilboundIdentificationKit");
}

// =============================================================================
// SKILL NODE ID CONSTANTS
// NodeID for the Voidtracker Tier-3 Null Scent passive.
// Naming convention: "ClassName_T{Tier}_{ShortName}" (from VSkillNode.h).
// =============================================================================
namespace VeilboundSkillIDs
{
    /** NodeID for the Null Scent passive (Voidtracker Tier-3 skill tree node). */
    const FName NullScent = FName("Voidtracker_T3_NullScent");
}


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVVeilboundDetectionSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Register all Veilbound data assets that were assigned in the Blueprint
    // subclass defaults. VeilboundRegistry is built fresh each session.
    for (UVVeilboundData* Data : AllVeilboundData)
    {
        // RegisterVeilboundNPC logs a warning on bad assets — safe to call here.
        RegisterVeilboundNPC(Data);
    }
}


// =============================================================================
// REGISTRATION
// =============================================================================

void UVVeilboundDetectionSystem::RegisterVeilboundNPC(UVVeilboundData* Data)
{
    // Null check — AllVeilboundData array may have empty slots from the editor.
    if (!Data)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVVeilboundDetectionSystem::RegisterVeilboundNPC — null data asset skipped."));
        return;
    }

    // bIsVeilbound must be true; it is the designer-visible safety flag that
    // prevents a regular NPC asset from being accidentally registered here.
    if (!Data->bIsVeilbound)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVVeilboundDetectionSystem::RegisterVeilboundNPC — '%s' has bIsVeilbound=false. Skipped."),
            *Data->NPCID.ToString());
        return;
    }

    // NPCID must be set — unnamed NPCs cannot be looked up by dialogue.
    if (Data->NPCID.IsNone())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVVeilboundDetectionSystem::RegisterVeilboundNPC — Veilbound data asset has no NPCID set. Skipped."));
        return;
    }

    // Log a warning on duplicate registration but overwrite with the newer asset —
    // this can happen if a dynamically spawned NPC re-registers on reload.
    if (VeilboundRegistry.Contains(Data->NPCID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVVeilboundDetectionSystem::RegisterVeilboundNPC — '%s' already registered. Overwriting."),
            *Data->NPCID.ToString());
    }

    VeilboundRegistry.Add(Data->NPCID, Data);
}

bool UVVeilboundDetectionSystem::IsVeilboundRegistered(FName NPCID) const
{
    return VeilboundRegistry.Contains(NPCID);
}

UVVeilboundData* UVVeilboundDetectionSystem::GetVeilboundData(FName NPCID) const
{
    const TObjectPtr<UVVeilboundData>* Found = VeilboundRegistry.Find(NPCID);
    return Found ? Found->Get() : nullptr;
}


// =============================================================================
// DETECTION METHOD 1 — Veilbound Identification Kit
// =============================================================================

bool UVVeilboundDetectionSystem::IsKitDetectionActive(const UVInventoryComponent* Inventory) const
{
    // A null inventory means the protagonist hasn't been set up yet — not an error.
    if (!Inventory)
    {
        return false;
    }

    // Check for the "VeilboundIdentificationKit" key item (count >= 1).
    return Inventory->HasItem(VeilboundItemIDs::VeilboundKit, 1);
}


// =============================================================================
// DETECTION METHOD 2 — Null Scent (Voidtracker Tier-3 Passive)
// =============================================================================

bool UVVeilboundDetectionSystem::IsNullScentActive(const UVSkillTree* SkillTree) const
{
    // A null SkillTree means the protagonist has no Voidtracker skills — not an error.
    if (!SkillTree)
    {
        return false;
    }

    // The Null Scent passive becomes available when the Voidtracker Tier-3 node is unlocked.
    return SkillTree->IsNodeUnlocked(VeilboundSkillIDs::NullScent);
}

TArray<FName> UVVeilboundDetectionSystem::GetVeilboundNPCIDsInCity(FName CityID) const
{
    TArray<FName> Result;

    // Walk the registry and collect every NPC whose HomeCity matches.
    for (const TPair<FName, TObjectPtr<UVVeilboundData>>& Pair : VeilboundRegistry)
    {
        const UVVeilboundData* Data = Pair.Value.Get();
        if (Data && Data->HomeCity == CityID)
        {
            Result.Add(Pair.Key);
        }
    }

    return Result;
}


// =============================================================================
// DETECTION METHOD 3 — Cassin's Dossier (Story Revelation)
// =============================================================================

void UVVeilboundDetectionSystem::SetDossierRevealed()
{
    // Guard against double-firing (story system may call this more than once).
    if (bDossierRevealed)
    {
        return;
    }

    bDossierRevealed = true;

    // Notify VMapRevealManager and VMinimapWidget to refresh Veilbound markers.
    OnDossierRevealed.Broadcast();
}

bool UVVeilboundDetectionSystem::IsDossierRevealed() const
{
    return bDossierRevealed;
}


// =============================================================================
// COMBINED DETECTION QUERY
// =============================================================================

bool UVVeilboundDetectionSystem::IsVeilboundDetectable(
    FName NPCID,
    const UVInventoryComponent* Inventory,
    const UVSkillTree* SkillTree,
    FName CurrentCityID) const
{
    // Unregistered NPCs are never detectable — avoids false positives on regular NPCs.
    if (!VeilboundRegistry.Contains(NPCID))
    {
        return false;
    }

    // Method 3 — Dossier supersedes all other methods. Once revealed, all agents
    // are permanently identified regardless of kit or Null Scent status.
    if (bDossierRevealed)
    {
        return true;
    }

    // Method 1 — Kit active: portrait shimmer is shown for this NPC.
    if (IsKitDetectionActive(Inventory))
    {
        return true;
    }

    // Method 2 — Null Scent active AND the NPC is in the player's current city.
    if (IsNullScentActive(SkillTree))
    {
        const UVVeilboundData* Data = GetVeilboundData(NPCID);
        if (Data && Data->HomeCity == CurrentCityID)
        {
            return true;
        }
    }

    return false;
}


// =============================================================================
// EXPOSURE
// =============================================================================

bool UVVeilboundDetectionSystem::IsVeilboundExposed(FName NPCID) const
{
    return ExposedVeilboundIDs.Contains(NPCID);
}

void UVVeilboundDetectionSystem::ExposeVeilbound(FName NPCID)
{
    // Silently skip with a warning if the NPC isn't registered — prevents crashing
    // if a dialogue event fires before the detection system is fully initialized.
    if (!VeilboundRegistry.Contains(NPCID))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVVeilboundDetectionSystem::ExposeVeilbound — '%s' is not registered. No action taken."),
            *NPCID.ToString());
        return;
    }

    // Silently skip if the agent is already exposed — dialogue nodes may call this
    // more than once on repeat conversation entries.
    if (ExposedVeilboundIDs.Contains(NPCID))
    {
        return;
    }

    // --- Step 1: Mark as exposed. ---
    ExposedVeilboundIDs.Add(NPCID);

    const UVVeilboundData* Data = GetVeilboundData(NPCID);
    if (!Data)
    {
        // Registry found it but the asset is null — shouldn't happen, but guard anyway.
        UE_LOG(LogTemp, Error,
            TEXT("UVVeilboundDetectionSystem::ExposeVeilbound — '%s' registered but data asset is null."),
            *NPCID.ToString());
        return;
    }

    // --- Step 2: Write the exposure quest flag. ---
    // ExposureFlag == NAME_None means this is a background Scout with no story significance.
    if (!Data->ExposureFlag.IsNone())
    {
        UVQuestManager* QuestManager = GetGameInstance()->GetSubsystem<UVQuestManager>();
        if (QuestManager)
        {
            // Value 1 = "this agent has been exposed." VQuestManager's flag convention.
            QuestManager->SetFlag(Data->ExposureFlag, 1);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVVeilboundDetectionSystem::ExposeVeilbound — VQuestManager not found. Flag '%s' not written."),
                *Data->ExposureFlag.ToString());
        }
    }

    // --- Step 3: Apply the city standing reward. ---
    // ExposureStandingReward == 0 is valid for informant-flip paths where the player
    // is protecting the agent rather than reporting them.
    if (Data->ExposureStandingReward > 0)
    {
        UVCityStanding* CityStanding = GetGameInstance()->GetSubsystem<UVCityStanding>();
        if (CityStanding)
        {
            // Reward is applied to the NPC's HomeCity — where the exposure is politically meaningful.
            CityStanding->ModifyStanding(Data->HomeCity, Data->ExposureStandingReward);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVVeilboundDetectionSystem::ExposeVeilbound — VCityStanding not found. Standing reward not applied."));
        }
    }

    // --- Step 4: Fire the delegate so NPC Blueprints switch behaviour. ---
    // Listeners use Rank to pick the correct reaction branch:
    //   Scout / Cultist → frightened, may flee or attempt bribe
    //   Knight          → confrontational, may initiate combat
    //   Inquisitor      → hostile or escape attempt (e.g. Lord Caerus triggers dungeon boss event)
    OnVeilboundExposed.Broadcast(NPCID, Data->VeilboundRank);
}


// =============================================================================
// SAVE / LOAD SUPPORT
// =============================================================================

TArray<FName> UVVeilboundDetectionSystem::GetExposedNPCIDs() const
{
    // TSet → TArray for VSaveManager serialization.
    return ExposedVeilboundIDs.Array();
}

void UVVeilboundDetectionSystem::RestoreFromSaveData(
    const TArray<FName>& SavedExposedIDs,
    bool bSavedDossier)
{
    // Clear any state from a previous load before restoring.
    ExposedVeilboundIDs.Empty();

    // Rebuild the exposed set from the serialized array.
    for (const FName& ID : SavedExposedIDs)
    {
        ExposedVeilboundIDs.Add(ID);
    }

    // Restore dossier state without re-firing the delegate —
    // this is a load, not a new story event.
    bDossierRevealed = bSavedDossier;
}


// =============================================================================
// DETECTION METHOD 4 — GLIMMERBORN PASSIVE DETECTION (Phase 52)
// =============================================================================

void UVVeilboundDetectionSystem::EnablePassiveDetection()
{
    // Glimmerborn Phase 1: the protagonist can see all hidden/invisible entities.
    // Once enabled, passive detection persists for the session (never cleared).
    // Re-enabled on each session start by HalfRacePassiveManager::InitializePassives()
    // if the protagonist is a Glimmerborn half-race.
    if (bPassiveDetectionActive)
    {
        // Already enabled — no-op.
        return;
    }

    bPassiveDetectionActive = true;

    UE_LOG(LogTemp, Log,
        TEXT("UVVeilboundDetectionSystem: Glimmerborn passive detection enabled. "
             "All registered Veilbound entities are now detectable."));
}

bool UVVeilboundDetectionSystem::IsPassiveDetectionActive() const
{
    // Returns true if the Glimmerborn passive detection has been enabled.
    // When true, IsVeilboundDetectable() returns true for all registered Veilbound NPCs.
    return bPassiveDetectionActive;
}
