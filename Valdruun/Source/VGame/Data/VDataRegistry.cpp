#include "VDataRegistry.h"

#include "Kismet/GameplayStatics.h"

// Data asset types for map building — full includes required in .cpp only.
// VDataRegistry.h forward-declares all of these to keep compile times low.
#include "Items/VItemData.h"
#include "Items/VWeaponData.h"
#include "Items/VArmorData.h"   // Phase 102 — body armor and accessory DataAssets
#include "Classes/VSkillNode.h"
#include "Quests/VQuestData.h"
#include "AI/VEnemyData.h"
#include "NPC/VNPCData.h"
#include "World/VZoneData.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVDataRegistry::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Build all lookup maps from the designer-assigned asset arrays.
    // BP_DataRegistry populates AllXxxAssets in its Blueprint defaults.
    BuildAllMaps();

    // Validate counts against expected values from the data definition headers.
    ValidateAssetCounts();
}

void UVDataRegistry::Deinitialize()
{
    // Clear maps to avoid holding stale pointers after the game instance ends.
    ItemMap.Empty();
    ArmorMap.Empty();      // Phase 102
    AccessoryMap.Empty();  // Phase 102
    WeaponMap.Empty();
    SkillMap.Empty();
    QuestMap.Empty();
    EnemyMap.Empty();
    NPCMap.Empty();
    ZoneMap.Empty();

    bIsFullyLoaded = false;

    Super::Deinitialize();
}


// =============================================================================
// STATIC ACCESSOR
// =============================================================================

UVDataRegistry* UVDataRegistry::Get(const UObject* WorldContextObject)
{
    if (!IsValid(WorldContextObject))
    {
        return nullptr;
    }

    // Retrieve the UGameInstance from the world context and get the subsystem.
    const UWorld* World = WorldContextObject->GetWorld();
    if (!IsValid(World))
    {
        return nullptr;
    }

    const UGameInstance* GameInstance = World->GetGameInstance();
    if (!IsValid(GameInstance))
    {
        return nullptr;
    }

    return GameInstance->GetSubsystem<UVDataRegistry>();
}


// =============================================================================
// ITEM LOOKUP
// =============================================================================

UVItemData* UVDataRegistry::GetItem(FName ItemID) const
{
    // Look up the item in the indexed map. Returns nullptr and logs on miss.
    const TObjectPtr<UVItemData>* Found = ItemMap.Find(ItemID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVDataRegistry::GetItem — ItemID '%s' not found in registry."), *ItemID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVItemData*> UVDataRegistry::GetAllItems() const
{
    TArray<UVItemData*> Result;
    Result.Reserve(ItemMap.Num());
    for (const auto& Pair : ItemMap)
    {
        if (IsValid(Pair.Value))
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}


// =============================================================================
// ARMOR LOOKUP  (Phase 102)
// =============================================================================

UVArmorData* UVDataRegistry::GetArmor(FName ArmorID) const
{
    // Look up body armor by ItemID. Logs a warning on miss — callers must null-check.
    const TObjectPtr<UVArmorData>* Found = ArmorMap.Find(ArmorID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVDataRegistry::GetArmor — ArmorID '%s' not found in registry. "
                 "Assign DA_Armor_%s in BP_DataRegistry."),
            *ArmorID.ToString(), *ArmorID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVArmorData*> UVDataRegistry::GetAllArmor() const
{
    // Return all valid entries from ArmorMap (body armor only — no accessories).
    TArray<UVArmorData*> Result;
    Result.Reserve(ArmorMap.Num());
    for (const auto& Pair : ArmorMap)
    {
        if (IsValid(Pair.Value))
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}

TArray<UVArmorData*> UVDataRegistry::GetArmorByMaxLevel(int32 MaxLevel) const
{
    // Filter armor to pieces the player can currently equip.
    // Useful for shops that gate stock by zone chapter level.
    TArray<UVArmorData*> Result;
    for (const auto& Pair : ArmorMap)
    {
        if (IsValid(Pair.Value) && Pair.Value->RequiredLevel <= MaxLevel)
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}


// =============================================================================
// ACCESSORY LOOKUP  (Phase 102)
// =============================================================================

UVArmorData* UVDataRegistry::GetAccessory(FName AccessoryID) const
{
    // Look up an accessory by ItemID. Logs a warning on miss — callers must null-check.
    const TObjectPtr<UVArmorData>* Found = AccessoryMap.Find(AccessoryID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVDataRegistry::GetAccessory — AccessoryID '%s' not found in registry. "
                 "Assign DA_Accessory_%s in BP_DataRegistry."),
            *AccessoryID.ToString(), *AccessoryID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVArmorData*> UVDataRegistry::GetAllAccessories() const
{
    // Return all valid entries from AccessoryMap (accessories only — no body armor).
    TArray<UVArmorData*> Result;
    Result.Reserve(AccessoryMap.Num());
    for (const auto& Pair : AccessoryMap)
    {
        if (IsValid(Pair.Value))
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}

TArray<UVArmorData*> UVDataRegistry::GetAccessoriesByMaxLevel(int32 MaxLevel) const
{
    // Filter accessories to pieces the player can currently equip.
    TArray<UVArmorData*> Result;
    for (const auto& Pair : AccessoryMap)
    {
        if (IsValid(Pair.Value) && Pair.Value->RequiredLevel <= MaxLevel)
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}


// =============================================================================
// WEAPON LOOKUP
// =============================================================================

UVWeaponData* UVDataRegistry::GetWeapon(FName WeaponAssetID) const
{
    const TObjectPtr<UVWeaponData>* Found = WeaponMap.Find(WeaponAssetID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVDataRegistry::GetWeapon — WeaponAssetID '%s' not found in registry."), *WeaponAssetID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVWeaponData*> UVDataRegistry::GetWeaponsByType(EVWeaponType WeaponType) const
{
    TArray<UVWeaponData*> Result;
    for (const auto& Pair : WeaponMap)
    {
        if (IsValid(Pair.Value) && Pair.Value->WeaponType == WeaponType)
        {
            Result.Add(Pair.Value);
        }
    }
    // Sort by tier for consistent ordering (Iron < Bronze < Silver < Gold < Resonant).
    Result.Sort([](const UVWeaponData& A, const UVWeaponData& B)
    {
        return static_cast<uint8>(A.WeaponTier) < static_cast<uint8>(B.WeaponTier);
    });
    return Result;
}

TArray<UVWeaponData*> UVDataRegistry::GetAllWeapons() const
{
    TArray<UVWeaponData*> Result;
    Result.Reserve(WeaponMap.Num());
    for (const auto& Pair : WeaponMap)
    {
        if (IsValid(Pair.Value))
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}


// =============================================================================
// SKILL NODE LOOKUP
// =============================================================================

UVSkillNode* UVDataRegistry::GetSkill(FName NodeID) const
{
    const TObjectPtr<UVSkillNode>* Found = SkillMap.Find(NodeID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVDataRegistry::GetSkill — NodeID '%s' not found in registry."), *NodeID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVSkillNode*> UVDataRegistry::GetClassSkillNodes(EVClassType ClassType) const
{
    // Class nodes are tagged with their class type in UVSkillNode::ClassOwner.
    // Return in tier order for consistent skill tree display.
    TArray<UVSkillNode*> Result;
    for (const auto& Pair : SkillMap)
    {
        if (IsValid(Pair.Value) && Pair.Value->ClassOwner == ClassType)
        {
            Result.Add(Pair.Value);
        }
    }
    Result.Sort([](const UVSkillNode& A, const UVSkillNode& B)
    {
        return A.Tier < B.Tier;
    });
    return Result;
}

TArray<UVSkillNode*> UVDataRegistry::GetWeaponSkillNodes(EVWeaponType WeaponType) const
{
    // Weapon skill nodes are tagged with their weapon type in UVSkillNode::WeaponOwner.
    TArray<UVSkillNode*> Result;
    for (const auto& Pair : SkillMap)
    {
        if (IsValid(Pair.Value) && Pair.Value->WeaponOwner == WeaponType)
        {
            Result.Add(Pair.Value);
        }
    }
    Result.Sort([](const UVSkillNode& A, const UVSkillNode& B)
    {
        return A.Tier < B.Tier;
    });
    return Result;
}


// =============================================================================
// QUEST LOOKUP
// =============================================================================

UVQuestData* UVDataRegistry::GetQuest(FName QuestID) const
{
    const TObjectPtr<UVQuestData>* Found = QuestMap.Find(QuestID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVDataRegistry::GetQuest — QuestID '%s' not found in registry."), *QuestID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVQuestData*> UVDataRegistry::GetGuildCommissions(int32 MinRank) const
{
    // Return all guild commissions accessible at or below the given rank.
    // MinRank=1 returns Iron-tier only; MinRank=5 returns all including Black Board.
    TArray<UVQuestData*> Result;
    for (const auto& Pair : QuestMap)
    {
        if (IsValid(Pair.Value)
            && Pair.Value->bIsGuildCommission
            && Pair.Value->MinUnveiledRank <= MinRank)
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}

TArray<UVQuestData*> UVDataRegistry::GetBlackBoardQuests() const
{
    // Return only Black Mark (rank 5) Black Board quests.
    TArray<UVQuestData*> Result;
    for (const auto& Pair : QuestMap)
    {
        if (IsValid(Pair.Value)
            && Pair.Value->bIsGuildCommission
            && Pair.Value->bRequiresBlackMarketAccess)
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}


// =============================================================================
// ENEMY LOOKUP
// =============================================================================

UVEnemyData* UVDataRegistry::GetEnemy(FName EnemyID) const
{
    const TObjectPtr<UVEnemyData>* Found = EnemyMap.Find(EnemyID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVDataRegistry::GetEnemy — EnemyID '%s' not found in registry."), *EnemyID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVEnemyData*> UVDataRegistry::GetEnemiesByTier(EVEnemyTier Tier) const
{
    TArray<UVEnemyData*> Result;
    for (const auto& Pair : EnemyMap)
    {
        if (IsValid(Pair.Value) && Pair.Value->Tier == Tier)
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}


// =============================================================================
// NPC LOOKUP
// =============================================================================

UVNPCData* UVDataRegistry::GetNPC(FName NPCID) const
{
    const TObjectPtr<UVNPCData>* Found = NPCMap.Find(NPCID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVDataRegistry::GetNPC — NPCID '%s' not found in registry."), *NPCID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVNPCData*> UVDataRegistry::GetNPCsByCity(FName CityID) const
{
    // Return all NPCs whose HomeCity matches the given city ID.
    // City IDs come from VCityIDs namespace (VAllZonesData.h).
    TArray<UVNPCData*> Result;
    for (const auto& Pair : NPCMap)
    {
        if (IsValid(Pair.Value) && Pair.Value->HomeCity == CityID)
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}


// =============================================================================
// ZONE LOOKUP
// =============================================================================

UVZoneData* UVDataRegistry::GetZone(FName ZoneID) const
{
    const TObjectPtr<UVZoneData>* Found = ZoneMap.Find(ZoneID);
    if (!Found || !IsValid(*Found))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVDataRegistry::GetZone — ZoneID '%s' not found in registry."), *ZoneID.ToString());
        return nullptr;
    }
    return *Found;
}

TArray<UVZoneData*> UVDataRegistry::GetAllOverworldZones() const
{
    TArray<UVZoneData*> Result;
    for (const auto& Pair : ZoneMap)
    {
        if (IsValid(Pair.Value) && !Pair.Value->bIsDungeon)
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}

TArray<UVZoneData*> UVDataRegistry::GetAllDungeonZones() const
{
    TArray<UVZoneData*> Result;
    for (const auto& Pair : ZoneMap)
    {
        if (IsValid(Pair.Value) && Pair.Value->bIsDungeon)
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}

TArray<UVZoneData*> UVDataRegistry::GetZonesByKingdom(EVKingdom Kingdom) const
{
    TArray<UVZoneData*> Result;
    for (const auto& Pair : ZoneMap)
    {
        if (IsValid(Pair.Value) && Pair.Value->Kingdom == Kingdom)
        {
            Result.Add(Pair.Value);
        }
    }
    return Result;
}


// =============================================================================
// VALIDATION
// =============================================================================

void UVDataRegistry::ValidateRegistry() const
{
    // Per GDD QA checklist: "verify VDataTableRegistry successfully loads all
    // registered DataTable assets at startup; log errors for any missing asset
    // references before gameplay begins."

    bool bAllValid = true;

    auto CheckCount = [&bAllValid](int32 Actual, int32 Expected, const TCHAR* TypeName)
    {
        if (Actual < Expected)
        {
            UE_LOG(LogTemp, Error,
                TEXT("UVDataRegistry: %s count mismatch — registered %d, expected at least %d. "
                     "Assign missing assets in BP_DataRegistry."),
                TypeName, Actual, Expected);
            bAllValid = false;
        }
        else
        {
            UE_LOG(LogTemp, Log,
                TEXT("UVDataRegistry: %s OK — %d assets registered."), TypeName, Actual);
        }
    };

    CheckCount(ItemMap.Num(),      ExpectedItemCount,         TEXT("Items"));
    CheckCount(ArmorMap.Num(),     ExpectedArmorMinCount,     TEXT("Armor"));       // Phase 102
    CheckCount(AccessoryMap.Num(), ExpectedAccessoryMinCount, TEXT("Accessories")); // Phase 102
    CheckCount(WeaponMap.Num(),    ExpectedWeaponMinCount,    TEXT("Weapons"));
    CheckCount(SkillMap.Num(),     ExpectedSkillCount,        TEXT("Skills"));
    CheckCount(QuestMap.Num(),     ExpectedQuestMinCount,     TEXT("Quests"));
    CheckCount(EnemyMap.Num(),     ExpectedEnemyMinCount,     TEXT("Enemies"));
    CheckCount(NPCMap.Num(),       ExpectedNPCMinCount,       TEXT("NPCs"));
    CheckCount(ZoneMap.Num(),      ExpectedZoneCount,         TEXT("Zones"));

    if (bAllValid)
    {
        UE_LOG(LogTemp, Log, TEXT("UVDataRegistry: All registry validation checks passed."));
    }
}

bool UVDataRegistry::IsFullyLoaded() const
{
    return bIsFullyLoaded;
}


// =============================================================================
// INTERNAL MAP BUILDERS
// =============================================================================

void UVDataRegistry::BuildAllMaps()
{
    // Build each map type in sequence. Order doesn't matter.
    BuildItemMap();
    BuildArmorMap();       // Phase 102 — body armor
    BuildAccessoryMap();   // Phase 102 — accessories
    BuildWeaponMap();
    BuildSkillMap();
    BuildQuestMap();
    BuildEnemyMap();
    BuildNPCMap();
    BuildZoneMap();

    bIsFullyLoaded = true;
}

void UVDataRegistry::BuildItemMap()
{
    ItemMap.Empty(AllItemAssets.Num());
    for (const TObjectPtr<UVItemData>& Asset : AllItemAssets)
    {
        if (!IsValid(Asset))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Null entry in AllItemAssets — check BP_DataRegistry."));
            continue;
        }
        if (ItemMap.Contains(Asset->ItemID))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Duplicate ItemID '%s' in AllItemAssets."), *Asset->ItemID.ToString());
            continue;
        }
        ItemMap.Add(Asset->ItemID, Asset);
    }
}

void UVDataRegistry::BuildWeaponMap()
{
    WeaponMap.Empty(AllWeaponAssets.Num());
    for (const TObjectPtr<UVWeaponData>& Asset : AllWeaponAssets)
    {
        if (!IsValid(Asset))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Null entry in AllWeaponAssets."));
            continue;
        }
        // Weapon key = DisplayName as FName (unique per asset since name includes tier).
        const FName Key = FName(*Asset->DisplayName.ToString());
        if (WeaponMap.Contains(Key))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Duplicate weapon key '%s'."), *Key.ToString());
            continue;
        }
        WeaponMap.Add(Key, Asset);
    }
}

void UVDataRegistry::BuildSkillMap()
{
    SkillMap.Empty(AllSkillAssets.Num());
    for (const TObjectPtr<UVSkillNode>& Asset : AllSkillAssets)
    {
        if (!IsValid(Asset))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Null entry in AllSkillAssets."));
            continue;
        }
        if (SkillMap.Contains(Asset->NodeID))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Duplicate NodeID '%s'."), *Asset->NodeID.ToString());
            continue;
        }
        SkillMap.Add(Asset->NodeID, Asset);
    }
}

void UVDataRegistry::BuildQuestMap()
{
    QuestMap.Empty(AllQuestAssets.Num());
    for (const TObjectPtr<UVQuestData>& Asset : AllQuestAssets)
    {
        if (!IsValid(Asset))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Null entry in AllQuestAssets."));
            continue;
        }
        if (QuestMap.Contains(Asset->QuestID))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Duplicate QuestID '%s'."), *Asset->QuestID.ToString());
            continue;
        }
        QuestMap.Add(Asset->QuestID, Asset);
    }
}

void UVDataRegistry::BuildEnemyMap()
{
    EnemyMap.Empty(AllEnemyAssets.Num());
    for (const TObjectPtr<UVEnemyData>& Asset : AllEnemyAssets)
    {
        if (!IsValid(Asset))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Null entry in AllEnemyAssets."));
            continue;
        }
        if (EnemyMap.Contains(Asset->EnemyID))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Duplicate EnemyID '%s'."), *Asset->EnemyID.ToString());
            continue;
        }
        EnemyMap.Add(Asset->EnemyID, Asset);
    }
}

void UVDataRegistry::BuildNPCMap()
{
    NPCMap.Empty(AllNPCAssets.Num());
    for (const TObjectPtr<UVNPCData>& Asset : AllNPCAssets)
    {
        if (!IsValid(Asset))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Null entry in AllNPCAssets."));
            continue;
        }
        if (NPCMap.Contains(Asset->NPCID))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Duplicate NPCID '%s'."), *Asset->NPCID.ToString());
            continue;
        }
        NPCMap.Add(Asset->NPCID, Asset);
    }
}

void UVDataRegistry::BuildZoneMap()
{
    ZoneMap.Empty(AllZoneAssets.Num());
    for (const TObjectPtr<UVZoneData>& Asset : AllZoneAssets)
    {
        if (!IsValid(Asset))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Null entry in AllZoneAssets."));
            continue;
        }
        if (ZoneMap.Contains(Asset->ZoneID))
        {
            UE_LOG(LogTemp, Warning, TEXT("UVDataRegistry: Duplicate ZoneID '%s'."), *Asset->ZoneID.ToString());
            continue;
        }
        ZoneMap.Add(Asset->ZoneID, Asset);
    }
}

// =============================================================================
// ARMOR + ACCESSORY MAP BUILDERS  (Phase 102)
// =============================================================================

void UVDataRegistry::BuildArmorMap()
{
    // Index AllArmorAssets into ArmorMap keyed by UVArmorData::ItemID.
    // ValidSlot check is skipped here — designers are responsible for putting only
    // Armor-slot assets into AllArmorAssets in BP_DataRegistry.
    ArmorMap.Empty(AllArmorAssets.Num());
    for (const TObjectPtr<UVArmorData>& Asset : AllArmorAssets)
    {
        if (!IsValid(Asset))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVDataRegistry: Null entry in AllArmorAssets — check BP_DataRegistry."));
            continue;
        }
        if (ArmorMap.Contains(Asset->ItemID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVDataRegistry: Duplicate ArmorID '%s' in AllArmorAssets."),
                *Asset->ItemID.ToString());
            continue;
        }
        ArmorMap.Add(Asset->ItemID, Asset);
    }
}

void UVDataRegistry::BuildAccessoryMap()
{
    // Index AllAccessoryAssets into AccessoryMap keyed by UVArmorData::ItemID.
    // Same pattern as BuildArmorMap — separate map so GetAllArmor() and
    // GetAllAccessories() remain distinct without needing a ValidSlot filter at query time.
    AccessoryMap.Empty(AllAccessoryAssets.Num());
    for (const TObjectPtr<UVArmorData>& Asset : AllAccessoryAssets)
    {
        if (!IsValid(Asset))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVDataRegistry: Null entry in AllAccessoryAssets — check BP_DataRegistry."));
            continue;
        }
        if (AccessoryMap.Contains(Asset->ItemID))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("UVDataRegistry: Duplicate AccessoryID '%s' in AllAccessoryAssets."),
                *Asset->ItemID.ToString());
            continue;
        }
        AccessoryMap.Add(Asset->ItemID, Asset);
    }
}


void UVDataRegistry::ValidateAssetCounts() const
{
    // Same logic as ValidateRegistry() — called automatically on Initialize().
    ValidateRegistry();
}
