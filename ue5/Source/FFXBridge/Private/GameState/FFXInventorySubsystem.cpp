#include "GameState/FFXInventorySubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXFilledIn.h"
#include "GameState/FFXGear.h"
#include "GameState/FFXGearList.h"
#include "GameState/FFXInventoryRecords.h"
#include "GameState/FFXPartyMember.h"
#include "GameState/FFXPartySubsystem.h"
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

    // Bot: The subsystems the collection keeps for as long as this one.
    const UFFXSessionSubsystem& Session;
    const UFFXTableReader& Tables;

    TFFXStateView<FFFXInventoryRecord, FFFXInventoryRecord> Carried;

    // Bot: What the events have told of.
    FFFXSameGame SameGame;
    FFFXInventoryRecord ToldCarried;
    FFFXGearRecord ToldPieces;
    uint32 ToldCarriedRevision = 0;
    uint32 ToldGearRevision = 0;

private:
    TFFXFilledIn<TArray<FFFXHeldItem>> Items;
    TFFXFilledIn<TArray<FFFXKeyItem>> KeyItems;
};

void UFFXInventorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    const UFFXSessionSubsystem& Session = *Collection.InitializeDependency<UFFXSessionSubsystem>();
    State = MakePimpl<FFFXInventoryState>(Channels, Session, *Collection.InitializeDependency<UFFXTableReader>());
    Gear = NewObject<UFFXGearList>(this);
    Gear->Open(Channels, Session);
}

int32 UFFXInventorySubsystem::GetGil() const { return State->Carried.Get().Gil; }
const TArray<FFFXHeldItem>& UFFXInventorySubsystem::GetItems() const { return State->GetItems(); }
int32 UFFXInventorySubsystem::GetItemCount(int32 ItemId) const { return State->Carried.Get().CountOf(ItemId); }
const TArray<FFFXKeyItem>& UFFXInventorySubsystem::GetKeyItems() const { return State->GetKeyItems(); }
bool UFFXInventorySubsystem::HasKeyItem(int32 KeyItemId) const { return State->Carried.Get().KeyItems.Contains(KeyItemId); }
TArray<UFFXGear*> UFFXInventorySubsystem::GetGear() const { return ObjectPtrDecay(Gear->Get()); }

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
    const TArray<TObjectPtr<UFFXGear>>& Pieces = Gear->Get();
    if (State->ToldGearRevision != Gear->GetRevision() || ToldGear != Pieces)
    {
        const FFFXGearRecord Before = State->ToldPieces;
        const FFFXGearRecord Now = Gear->GetRecord();
        const TArray<UFFXGear*> Had = ObjectPtrDecay(ToldGear);
        State->ToldPieces = Now;
        State->ToldGearRevision = Gear->GetRevision();
        ToldGear = Pieces;
        if (bSameGame) RaiseGear(Had, Before, Now);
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

void UFFXInventorySubsystem::RaiseGear(const TArray<UFFXGear*>& Had, const FFFXGearRecord& Before, const FFFXGearRecord& Now)
{
    const TArray<UFFXGear*> Has = ObjectPtrDecay(ToldGear);
    for (UFFXGear* Piece : Had)
    {
        if (!Piece->IsPresent()) OnGearLost.Broadcast(Piece);
    }
    for (int32 Index = 0; Index < Has.Num(); ++Index)
    {
        const int32 Old = Had.Find(Has[Index]);
        if (Old == INDEX_NONE) OnGearGained.Broadcast(Has[Index]);
        else if (Before.Pieces[Old].Abilities != Now.Pieces[Index].Abilities) OnGearCustomized.Broadcast(Has[Index]);
    }
    RaiseWorn(Has, Had, Before, Now);
}

void UFFXInventorySubsystem::RaiseWorn(const TArray<UFFXGear*>& Has, const TArray<UFFXGear*>& Had, const FFFXGearRecord& Before, const FFFXGearRecord& Now)
{
    const UFFXPartySubsystem& Party = *GetWorld()->GetSubsystem<UFFXPartySubsystem>();
    for (int32 Index = 0; Index < Has.Num(); ++Index)
    {
        const int32 Old = Had.Find(Has[Index]);
        const bool bWore = Old != INDEX_NONE && Before.Pieces[Old].IsWorn();
        if (!Now.Pieces[Index].IsWorn() || bWore) continue;
        UFFXPartyMember* Member = Party.GetMember(Now.Pieces[Index].WornBy);
        Member->OnEquipped.Broadcast(Member, Has[Index]);
    }
    for (int32 Index = 0; Index < Had.Num(); ++Index)
    {
        const FFFXGearPieceRecord& Piece = Before.Pieces[Index];
        if (!Piece.IsWorn() || Now.WornBy(Piece.WornBy, Piece.bArmor)) continue;
        UFFXPartyMember* Member = Party.GetMember(Piece.WornBy);
        Member->OnUnequipped.Broadcast(Member, Had[Index]);
    }
}

FString UFFXInventorySubsystem::Describe() const
{
    TArray<FString> Lines = { FString::Printf(TEXT("%d gil"), GetGil()) };
    Lines.Add(TEXT("items: ") + FString::JoinBy(GetItems(), TEXT(", "), [](const FFFXHeldItem& Held) { return FString::Printf(TEXT("%s x%d"), *Held.Item.Name, Held.Count); }));
    Lines.Add(TEXT("key items: ") + FString::JoinBy(GetKeyItems(), TEXT(", "), [](const FFFXKeyItem& KeyItem) { return KeyItem.Name; }));
    for (const UFFXGear* Piece : GetGear())
    {
        const FString Abilities = FString::JoinBy(Piece->GetAbilities(), TEXT(", "), [](const FFFXGearAbility& Ability) { return Ability.Name; });
        const UFFXPartyMember* Owner = Piece->GetOwner();
        Lines.Add(FString::Printf(TEXT("%d %s, %s's %s%s%s, power %d, critical +%d%%, %d slots: %s"), Piece->GetSlot(), *Piece->GetName(), Owner ? *Owner->GetName() : TEXT("no one"),
            Piece->IsArmor() ? TEXT("armour") : TEXT("weapon"), Piece->IsEquipped() ? TEXT(", worn") : TEXT(""), Piece->IsHidden() ? TEXT(", hidden") : TEXT(""),
            Piece->GetPower(), Piece->GetCriticalBonus(), Piece->GetAbilitySlots(), *Abilities));
    }
    return FString::Join(Lines, TEXT("\n"));
}
