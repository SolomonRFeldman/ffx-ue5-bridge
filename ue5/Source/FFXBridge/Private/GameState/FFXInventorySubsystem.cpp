#include "GameState/FFXInventorySubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXFilledIn.h"
#include "GameState/FFXInventoryRecords.h"
#include "GameState/FFXSameGame.h"
#include "GameState/FFXStateView.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXInventorySubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXInventoryTypes)

class FFFXInventoryState
{
public:
    FFFXInventoryState(UFFXChannelSubsystem& Channels, const UFFXSessionSubsystem& InSession, const UFFXTableReader& InTables) : Session(InSession), Tables(InTables)
    {
        Carried.Open(TEXT("inventory"), Channels.ReceiveState<FFFXInventoryRecord>(TEXT("ffx.inventory")), [](const FFFXInventoryRecord& Sent) { return Sent; });
        Gear.Open(TEXT("gear"), Channels.ReceiveState<FFFXGearRecord>(TEXT("ffx.inventory.gear")), [](const FFFXGearRecord& Sent) { return Sent; });
    }

    const TArray<FFFXHeldItem>& GetItems() const
    {
        return Items.Get(Carried.GetRevision() + Tables.Items.GetRevision(), [this]
        {
            TArray<FFFXHeldItem> Described;
            for (const FFFXHeldItemRecord& Held : Carried.Get().Items) Described.Add({ Tables.Items.Describe(Held.Id), Held.Count });
            return Described;
        });
    }

    const TArray<FFFXKeyItem>& GetKeyItems() const
    {
        return KeyItems.Get(Carried.GetRevision() + Tables.KeyItems.GetRevision(), [this] { return Tables.KeyItems.Describe(Carried.Get().KeyItems); });
    }

    const TArray<FFFXGear>& GetPieces() const
    {
        return Pieces.Get(Gear.GetRevision() + Tables.GearAbilities.GetRevision() + Tables.Characters.GetRevision(), [this]
        {
            TArray<FFFXGear> Described;
            for (const FFFXGearPieceRecord& Piece : Gear.Get().Pieces) Described.Add(Describe(Piece));
            return Described;
        });
    }

    FFFXGear Describe(const FFFXGearPieceRecord& Piece) const
    {
        FFFXGear Described;
        Described.Slot = Piece.Slot;
        Described.Name = Piece.Name;
        Described.bArmor = Piece.bArmor;
        Described.Owner = Tables.Characters.Describe(Piece.Owner);
        Described.bEquipped = Piece.IsWorn();
        Described.Power = Piece.Power;
        Described.CriticalBonus = Piece.CriticalBonus;
        Described.Abilities = Tables.GearAbilities.Describe(Piece.Abilities);
        Described.AbilitySlots = Piece.AbilitySlots;
        Described.bCelestial = Piece.bCelestial;
        Described.bBrotherhood = Piece.bBrotherhood;
        Described.bHidden = Piece.bHidden;
        return Described;
    }

    // Bot: The subsystems the collection keeps for as long as this one.
    const UFFXSessionSubsystem& Session;
    const UFFXTableReader& Tables;

    TFFXStateView<FFFXInventoryRecord, FFFXInventoryRecord> Carried;
    TFFXStateView<FFFXGearRecord, FFFXGearRecord> Gear;

    // Bot: What the events have told of.
    FFFXSameGame SameGame;
    FFFXInventoryRecord ToldCarried;
    FFFXGearRecord ToldGear;
    uint32 ToldCarriedRevision = 0;
    uint32 ToldGearRevision = 0;

private:
    TFFXFilledIn<TArray<FFFXHeldItem>> Items;
    TFFXFilledIn<TArray<FFFXKeyItem>> KeyItems;
    TFFXFilledIn<TArray<FFFXGear>> Pieces;
};

void UFFXInventorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    State = MakePimpl<FFFXInventoryState>(
        *Collection.InitializeDependency<UFFXChannelSubsystem>(),
        *Collection.InitializeDependency<UFFXSessionSubsystem>(),
        *Collection.InitializeDependency<UFFXTableReader>());
}

int32 UFFXInventorySubsystem::GetGil() const { return State->Carried.Get().Gil; }
const TArray<FFFXHeldItem>& UFFXInventorySubsystem::GetItems() const { return State->GetItems(); }
int32 UFFXInventorySubsystem::GetItemCount(int32 ItemId) const { return State->Carried.Get().CountOf(ItemId); }
const TArray<FFFXKeyItem>& UFFXInventorySubsystem::GetKeyItems() const { return State->GetKeyItems(); }
bool UFFXInventorySubsystem::HasKeyItem(int32 KeyItemId) const { return State->Carried.Get().KeyItems.Contains(KeyItemId); }
const TArray<FFFXGear>& UFFXInventorySubsystem::GetGear() const { return State->GetPieces(); }
bool UFFXInventorySubsystem::GetEquippedWeapon(int32 CharacterId, FFFXGear& Weapon) const { return TryGetEquipped(CharacterId, false, Weapon); }
bool UFFXInventorySubsystem::GetEquippedArmor(int32 CharacterId, FFFXGear& Armor) const { return TryGetEquipped(CharacterId, true, Armor); }

bool UFFXInventorySubsystem::TryGetEquipped(int32 CharacterId, bool bArmor, FFFXGear& Gear) const
{
    const FFFXGearPieceRecord* Worn = State->Gear.Get().WornBy(CharacterId, bArmor);
    if (Worn) Gear = State->Describe(*Worn);
    return Worn != nullptr;
}

void UFFXInventorySubsystem::RaiseEvents()
{
    const bool bSameGame = State->SameGame.Follow(State->Session);

    // Bot: Told is up to date before any handler runs.
    if (State->ToldCarriedRevision != State->Carried.GetRevision())
    {
        const FFFXInventoryRecord Before = State->ToldCarried;
        const FFFXInventoryRecord Now = State->Carried.Get();
        State->ToldCarried = Now;
        State->ToldCarriedRevision = State->Carried.GetRevision();
        if (bSameGame) RaiseCarried(Before, Now);
    }
    if (State->ToldGearRevision != State->Gear.GetRevision())
    {
        const FFFXGearRecord Before = State->ToldGear;
        const FFFXGearRecord Now = State->Gear.Get();
        State->ToldGear = Now;
        State->ToldGearRevision = State->Gear.GetRevision();
        if (bSameGame) RaiseGear(Before, Now);
    }
}

void UFFXInventorySubsystem::RaiseCarried(const FFFXInventoryRecord& Before, const FFFXInventoryRecord& Now)
{
    if (Before.Gil != Now.Gil) OnGilChanged.Broadcast(Now.Gil, Before.Gil);

    for (const FFFXHeldItemRecord& Held : Now.Items)
    {
        const int32 Previous = Before.CountOf(Held.Id);
        if (Held.Count != Previous) OnItemCountChanged.Broadcast(State->Tables.Items.Describe(Held.Id), Held.Count, Previous);
    }
    for (const FFFXHeldItemRecord& Held : Before.Items)
    {
        if (Now.CountOf(Held.Id) == 0) OnItemCountChanged.Broadcast(State->Tables.Items.Describe(Held.Id), 0, Held.Count);
    }

    for (const int32 Id : Now.KeyItems)
    {
        if (!Before.KeyItems.Contains(Id)) OnKeyItemGained.Broadcast(State->Tables.KeyItems.Describe(Id));
    }
    for (const int32 Id : Before.KeyItems)
    {
        if (!Now.KeyItems.Contains(Id)) OnKeyItemLost.Broadcast(State->Tables.KeyItems.Describe(Id));
    }
}

void UFFXInventorySubsystem::RaiseGear(const FFFXGearRecord& Before, const FFFXGearRecord& Now)
{
    for (const FFFXGearPieceRecord& Piece : Before.Pieces)
    {
        const FFFXGearPieceRecord* Kept = Now.InSlot(Piece.Slot);
        if (!Kept || !Kept->IsSamePiece(Piece)) OnGearLost.Broadcast(State->Describe(Piece));
    }
    for (const FFFXGearPieceRecord& Piece : Now.Pieces)
    {
        const FFFXGearPieceRecord* Had = Before.InSlot(Piece.Slot);
        if (!Had || !Had->IsSamePiece(Piece)) OnGearGained.Broadcast(State->Describe(Piece));
        else if (Had->Abilities != Piece.Abilities) OnGearCustomized.Broadcast(State->Describe(Piece));
    }
    RaiseWorn(Before, Now);
}

void UFFXInventorySubsystem::RaiseWorn(const FFFXGearRecord& Before, const FFFXGearRecord& Now)
{
    for (const FFFXGearPieceRecord& Piece : Now.Pieces)
    {
        if (!Piece.IsWorn()) continue;
        const FFFXGearPieceRecord* Wore = Before.WornBy(Piece.WornBy, Piece.bArmor);
        if (!Wore || Wore->Slot != Piece.Slot || !Wore->IsSamePiece(Piece)) OnEquipped.Broadcast(State->Describe(Piece));
    }
    for (const FFFXGearPieceRecord& Piece : Before.Pieces)
    {
        if (!Piece.IsWorn() || Now.WornBy(Piece.WornBy, Piece.bArmor)) continue;
        FFFXGearPieceRecord TakenOff = Piece;
        TakenOff.WornBy = INDEX_NONE;
        OnUnequipped.Broadcast(State->Describe(TakenOff));
    }
}

FString UFFXInventorySubsystem::Describe() const
{
    TArray<FString> Lines = { FString::Printf(TEXT("%d gil"), GetGil()) };
    Lines.Add(TEXT("items: ") + FString::JoinBy(GetItems(), TEXT(", "), [](const FFFXHeldItem& Held) { return FString::Printf(TEXT("%s x%d"), *Held.Item.Name, Held.Count); }));
    Lines.Add(TEXT("key items: ") + FString::JoinBy(GetKeyItems(), TEXT(", "), [](const FFFXKeyItem& KeyItem) { return KeyItem.Name; }));
    for (const FFFXGear& Gear : GetGear())
    {
        const FString Abilities = FString::JoinBy(Gear.Abilities, TEXT(", "), [](const FFFXGearAbility& Ability) { return Ability.Name; });
        Lines.Add(FString::Printf(TEXT("%d %s, %s's %s%s%s, power %d, critical +%d%%, %d slots: %s"), Gear.Slot, *Gear.Name, *Gear.Owner.Name,
            Gear.bArmor ? TEXT("armour") : TEXT("weapon"), Gear.bEquipped ? TEXT(", worn") : TEXT(""), Gear.bHidden ? TEXT(", hidden") : TEXT(""),
            Gear.Power, Gear.CriticalBonus, Gear.AbilitySlots, *Abilities));
    }
    return FString::Join(Lines, TEXT("\n"));
}
