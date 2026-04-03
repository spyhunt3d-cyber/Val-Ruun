#include "VCurrencyManager.h"

// Inventory component  -  authoritative source of gold and Unveiled Marks.
#include "Items/VInventoryComponent.h"

// Save manager  -  called to mark state as dirty after each transaction.
#include "Save/VSaveManager.h"

// UE5 helpers.
#include "Engine/GameInstance.h"


// =============================================================================
// SUBSYSTEM LIFECYCLE
// =============================================================================

void UVCurrencyManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Cache VSaveManager so NotifySaveManager() doesn't call GetSubsystem
    // on every single gold transaction.
    UGameInstance* GI = GetGameInstance();
    CachedSaveManager = GI ? GI->GetSubsystem<UVSaveManager>() : nullptr;

    if (!CachedSaveManager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyManager::Initialize  -  VSaveManager not found. "
                 "Currency transactions will not mark save data as dirty."));
    }

    UE_LOG(LogTemp, Log,
        TEXT("UVCurrencyManager::Initialize  -  ready. Waiting for "
             "RegisterInventoryComponent() from VProtagonist."));
}

void UVCurrencyManager::Deinitialize()
{
    // Release the inventory reference so nothing holds a dangling pointer.
    CachedInventory = nullptr;
    CachedSaveManager = nullptr;

    Super::Deinitialize();
}


// =============================================================================
// REGISTRATION
// =============================================================================

void UVCurrencyManager::RegisterInventoryComponent(UVInventoryComponent* InInventory)
{
    if (!InInventory)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyManager::RegisterInventoryComponent  -  null inventory passed. "
                 "No currency operations will function until a valid inventory is registered."));
        return;
    }

    CachedInventory = TWeakObjectPtr<UVInventoryComponent>(InInventory);

    UE_LOG(LogTemp, Log,
        TEXT("UVCurrencyManager::RegisterInventoryComponent  -  inventory registered. "
             "Gold: %d, Unveiled Marks: %d."),
        InInventory->GetGold(), InInventory->GetUnveiledMarks());
}

void UVCurrencyManager::UnregisterInventoryComponent()
{
    UE_LOG(LogTemp, Log,
        TEXT("UVCurrencyManager::UnregisterInventoryComponent  -  clearing inventory reference."));

    CachedInventory = nullptr;
}


// =============================================================================
// GOLD  -  ADD / SPEND / QUERY
// =============================================================================

void UVCurrencyManager::AddGold(int32 Amount)
{
    // Adding zero or a negative amount is meaningless  -  guard it.
    if (Amount <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyManager::AddGold  -  Amount (%d) must be > 0. No-op."),
            Amount);
        return;
    }

    if (!HasInventory(TEXT("AddGold")))
    {
        return;
    }

    UVInventoryComponent* Inv = CachedInventory.Get();

    // Snapshot the balance before the change so we can compute the delta.
    const int32 OldGold = Inv->GetGold();

    // Delegate the actual change to VInventoryComponent  -  it is the
    // authoritative store for the save system.
    Inv->AddGold(Amount);

    const int32 NewGold = Inv->GetGold();
    const int32 Delta   = NewGold - OldGold;

    UE_LOG(LogTemp, Verbose,
        TEXT("UVCurrencyManager::AddGold  -  +%d gold. Total: %d."),
        Delta, NewGold);

    // Notify the UI so VCurrencyWidget can update its display and pulse.
    OnGoldChanged.Broadcast(NewGold, Delta);

    // Mark save data dirty  -  the auto-save will capture this on its next cycle.
    NotifySaveManager();
}

bool UVCurrencyManager::SpendGold(int32 Amount)
{
    // Spending zero or negative gold is a logic error  -  reject it.
    if (Amount <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyManager::SpendGold  -  Amount (%d) must be > 0. No-op."),
            Amount);
        return false;
    }

    if (!HasInventory(TEXT("SpendGold")))
    {
        return false;
    }

    UVInventoryComponent* Inv = CachedInventory.Get();

    // Guard  -  never allow the balance to go negative.
    if (!Inv->HasGold(Amount))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyManager::SpendGold  -  player cannot afford %d gold "
                 "(has %d). Transaction rejected."),
            Amount, Inv->GetGold());
        return false;
    }

    const int32 OldGold = Inv->GetGold();

    // Delegate to VInventoryComponent for the actual deduction.
    const bool bSuccess = Inv->SpendGold(Amount);

    if (!bSuccess)
    {
        // HasGold passed but SpendGold failed  -  this is an inventory bug.
        UE_LOG(LogTemp, Error,
            TEXT("UVCurrencyManager::SpendGold  -  SpendGold failed even though "
                 "HasGold returned true. This is a VInventoryComponent bug."));
        return false;
    }

    const int32 NewGold = Inv->GetGold();
    const int32 Delta   = NewGold - OldGold;    // Negative value.

    UE_LOG(LogTemp, Verbose,
        TEXT("UVCurrencyManager::SpendGold  -  spent %d gold. Total: %d."),
        Amount, NewGold);

    // Broadcast with a negative delta so VCurrencyWidget can style a spend
    // differently from an add (e.g., flash red vs pulse gold).
    OnGoldChanged.Broadcast(NewGold, Delta);
    NotifySaveManager();

    return true;
}

bool UVCurrencyManager::CanAfford(int32 Amount) const
{
    if (!HasInventory(TEXT("CanAfford")))
    {
        // No inventory registered  -  assume broke so UI doesn't enable purchases.
        return false;
    }

    return CachedInventory.Get()->HasGold(Amount);
}

int32 UVCurrencyManager::GetGold() const
{
    if (!HasInventory(TEXT("GetGold")))
    {
        return 0;
    }

    return CachedInventory.Get()->GetGold();
}


// =============================================================================
// UNVEILED MARKS  -  ADD / SPEND / QUERY
// =============================================================================

void UVCurrencyManager::AddUnveiledMarks(int32 Amount)
{
    if (Amount <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyManager::AddUnveiledMarks  -  Amount (%d) must be > 0. No-op."),
            Amount);
        return;
    }

    if (!HasInventory(TEXT("AddUnveiledMarks")))
    {
        return;
    }

    UVInventoryComponent* Inv = CachedInventory.Get();
    const int32 OldMarks = Inv->GetUnveiledMarks();

    Inv->AddUnveiledMarks(Amount);

    const int32 NewMarks = Inv->GetUnveiledMarks();
    const int32 Delta    = NewMarks - OldMarks;

    UE_LOG(LogTemp, Verbose,
        TEXT("UVCurrencyManager::AddUnveiledMarks  -  +%d Unveiled Marks. Total: %d."),
        Delta, NewMarks);

    OnUnveiledMarksChanged.Broadcast(NewMarks, Delta);
    NotifySaveManager();
}

bool UVCurrencyManager::SpendUnveiledMarks(int32 Amount)
{
    if (Amount <= 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyManager::SpendUnveiledMarks  -  Amount (%d) must be > 0. No-op."),
            Amount);
        return false;
    }

    if (!HasInventory(TEXT("SpendUnveiledMarks")))
    {
        return false;
    }

    UVInventoryComponent* Inv = CachedInventory.Get();

    // Check the player has enough Unveiled Marks before attempting to spend.
    if (Inv->GetUnveiledMarks() < Amount)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyManager::SpendUnveiledMarks  -  player cannot afford %d Unveiled Marks "
                 "(has %d). Transaction rejected."),
            Amount, Inv->GetUnveiledMarks());
        return false;
    }

    const int32 OldMarks = Inv->GetUnveiledMarks();

    // Delegate to VInventoryComponent for the deduction.
    const bool bSuccess = Inv->SpendUnveiledMarks(Amount);

    if (!bSuccess)
    {
        // Balance check passed but spend failed  -  inventory bug.
        UE_LOG(LogTemp, Error,
            TEXT("UVCurrencyManager::SpendUnveiledMarks  -  SpendUnveiledMarks failed "
                 "even though balance check passed. VInventoryComponent bug."));
        return false;
    }

    const int32 NewMarks = Inv->GetUnveiledMarks();
    const int32 Delta    = NewMarks - OldMarks;    // Negative value.

    UE_LOG(LogTemp, Verbose,
        TEXT("UVCurrencyManager::SpendUnveiledMarks  -  spent %d Unveiled Marks. Total: %d."),
        Amount, NewMarks);

    OnUnveiledMarksChanged.Broadcast(NewMarks, Delta);
    NotifySaveManager();

    return true;
}

int32 UVCurrencyManager::GetUnveiledMarks() const
{
    if (!HasInventory(TEXT("GetUnveiledMarks")))
    {
        return 0;
    }

    return CachedInventory.Get()->GetUnveiledMarks();
}


// =============================================================================
// INTERNAL HELPERS
// =============================================================================

bool UVCurrencyManager::HasInventory(const TCHAR* CallerName) const
{
    if (!CachedInventory.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("UVCurrencyManager::%s  -  no inventory component registered. "
                 "Call RegisterInventoryComponent() from VProtagonist::BeginPlay()."),
            CallerName);
        return false;
    }

    return true;
}

void UVCurrencyManager::NotifySaveManager() const
{
    if (CachedSaveManager)
    {
        // Mark the save system as dirty so the 15-minute auto-save timer
        // will include this currency change in its next write cycle.
        // We do NOT trigger an immediate save here  -  that would be too
        // expensive to do on every gold pickup or shop transaction.
        CachedSaveManager->MarkDirty();
    }
}
