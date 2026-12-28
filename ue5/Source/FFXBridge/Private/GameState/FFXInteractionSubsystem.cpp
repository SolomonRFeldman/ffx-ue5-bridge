#include "GameState/FFXInteractionSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXFilledIn.h"
#include "GameState/FFXInteractionRecords.h"
#include "GameState/FFXRoomSubsystem.h"
#include "GameState/FFXSameGame.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"
#include "GameState/FFXTableReader.h"
#include "SceneCapture/FFXWorldTransform.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXInteractionSubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXInteractionTypes)

class FFFXInteractionState
{
public:
    FFFXInteractionState(UFFXChannelSubsystem& Channels, const UFFXSessionSubsystem& InSession, const UFFXRoomSubsystem& InRoom, const UFFXTableReader& InTables) : Session(InSession), Room(InRoom), Tables(InTables)
    {
        Now.Open(TEXT("interaction"), Channels.ReceiveState<FFFXInteractionRecord>(TEXT("ffx.interaction")), [](const FFFXInteractionRecord& Sent) { return Sent; });
        Things.Open(TEXT("interactables"), Channels.ReceiveState<FFFXInteractablesRecord>(TEXT("ffx.interaction.things")), [](const FFFXInteractablesRecord& Sent) { return Sent; });
        Places.Open(TEXT("interactables' places"), Channels.ReceiveState<FFFXInteractablePlacesRecord>(TEXT("ffx.interaction.places")), [](const FFFXInteractablePlacesRecord& Sent) { return Sent; });
        Treasures = Channels.ReceiveEvents<FFFXTreasureReceived>(TEXT("ffx.interaction.treasure"));
    }

    const TArray<FFFXInteractable>& GetAll() const
    {
        return Described.Get(Things.GetRevision() + Tables.Items.GetRevision() + Tables.GearAbilities.GetRevision() + Tables.Characters.GetRevision(), [this]
        {
            TArray<FFFXInteractable> All;
            for (const FFFXInteractableRecord& Thing : Things.Get().Things) All.Add(FFXInteractionRecords::Describe(Thing, Tables));
            return All;
        });
    }

    const FFFXInteractable* Find(int32 Id) const
    {
        return Id == INDEX_NONE ? nullptr : GetAll().FindByPredicate([Id](const FFFXInteractable& Thing) { return Thing.Id == Id; });
    }

    // Bot: The subsystems the collection keeps for as long as this one.
    const UFFXSessionSubsystem& Session;
    const UFFXRoomSubsystem& Room;
    const UFFXTableReader& Tables;

    TFFXStateView<FFFXInteractionRecord, FFFXInteractionRecord> Now;
    TFFXStateView<FFFXInteractablesRecord, FFFXInteractablesRecord> Things;
    TFFXStateView<FFFXInteractablePlacesRecord, FFFXInteractablePlacesRecord> Places;
    TFFXEventReceiver<FFFXTreasureReceived> Treasures;
    TArray<FFFXTreasureReceived> TreasuresToTell;

    // Bot: What the events have told of, kept whole as the room may be gone when it ends.
    FFFXSameGame SameGame;
    TOptional<FFFXInteractable> ToldInReach;
    TOptional<FFFXInteractable> ToldCurrent;
    int32 ToldRoom = 0;
    uint32 ToldStarted = 0;

private:
    TFFXFilledIn<TArray<FFFXInteractable>> Described;
};

void UFFXInteractionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    State = MakePimpl<FFFXInteractionState>(*Collection.InitializeDependency<UFFXChannelSubsystem>(),
        *Collection.InitializeDependency<UFFXSessionSubsystem>(), *Collection.InitializeDependency<UFFXRoomSubsystem>(), *Collection.InitializeDependency<UFFXTableReader>());
    State->Treasures.Received(this, [this](const FFFXTreasureReceived& Received) { State->TreasuresToTell.Add(Received); });
}

const TArray<FFFXInteractable>& UFFXInteractionSubsystem::GetInteractables() const { return State->GetAll(); }

bool UFFXInteractionSubsystem::GetInteractableLocation(int32 Id, FVector& Location) const
{
    const int32 Index = State->Things.Get().Things.IndexOfByPredicate([Id](const FFFXInteractableRecord& Thing) { return Thing.Id == Id; });
    if (Index == INDEX_NONE) return false;

    Location = FFXWorldTransform::FieldPointMatrix().TransformPosition(State->Places.Get().Places[Index]);
    return true;
}

bool UFFXInteractionSubsystem::GetInReach(FFFXInteractable& Interactable) const
{
    const FFFXInteractable* InReach = State->Find(State->Now.Get().InReach);
    if (InReach) Interactable = *InReach;
    return InReach != nullptr;
}

bool UFFXInteractionSubsystem::GetCurrent(FFFXInteractable& Interactable) const
{
    const FFFXInteractable* Current = State->Find(State->Now.Get().Active);
    if (Current) Interactable = *Current;
    return Current != nullptr;
}

void UFFXInteractionSubsystem::RaiseEvents()
{
    const bool bSameGame = State->SameGame.Follow(State->Session);
    if (bSameGame)
    {
        RaiseLeftReach();
        RaiseCurrent();
        RaiseEnteredReach();
    }
    else
    {
        // Bot: A game that starts is the session's to tell of, alone.
        State->ToldInReach.Reset();
        State->ToldCurrent.Reset();
        State->ToldStarted = State->Now.Get().Started;
    }
    RaiseTreasures(bSameGame);
}

void UFFXInteractionSubsystem::RaiseLeftReach()
{
    const TOptional<FFFXInteractable> Before = State->ToldInReach;
    if (!Before || Before->Id == State->Now.Get().InReach) return;

    State->ToldInReach.Reset();
    OnLeftReach.Broadcast(*Before);
}

void UFFXInteractionSubsystem::RaiseEnteredReach()
{
    if (State->ToldInReach) return;

    const FFFXInteractable* InReach = State->Find(State->Now.Get().InReach);
    if (!InReach) return;

    const FFFXInteractable Now = *InReach;
    State->ToldInReach = Now;
    OnEnteredReach.Broadcast(Now);
}

void UFFXInteractionSubsystem::RaiseCurrent()
{
    // Bot: Ids are a room's own, so what ended is looked up again only in its room.
    const int32 Room = State->Room.GetId();
    if (State->ToldCurrent && State->ToldRoom == Room)
        if (const FFFXInteractable* Latest = State->Find(State->ToldCurrent->Id)) State->ToldCurrent = *Latest;
    State->ToldRoom = Room;

    const TOptional<FFFXInteractable> Before = State->ToldCurrent;
    const FFFXInteractionRecord& Record = State->Now.Get();
    if (Record.Active == (Before ? Before->Id : INDEX_NONE) && Record.Started == State->ToldStarted) return;

    const FFFXInteractable* Current = State->Find(Record.Active);
    const TOptional<FFFXInteractable> Now = Current ? TOptional<FFFXInteractable>(*Current) : NullOpt;
    State->ToldCurrent = Now;
    State->ToldStarted = Record.Started;
    if (Before) OnEnded.Broadcast(*Before);
    if (Now) OnStarted.Broadcast(*Now);
}

void UFFXInteractionSubsystem::RaiseTreasures(bool bSameGame)
{
    const TArray<FFFXTreasureReceived> ToTell = MoveTemp(State->TreasuresToTell);
    State->TreasuresToTell.Reset();
    if (!bSameGame) return;
    for (const FFFXTreasureReceived& Each : ToTell) OnTreasureReceived.Broadcast(FFXInteractionRecords::Describe(Each.Treasure, State->Tables), Each.bFromChest);
}

FString UFFXInteractionSubsystem::Describe() const
{
    TArray<FString> Lines = { FFXStateText::Of(State->Now.Get()) };
    for (const FFFXInteractableRecord& Thing : State->Things.Get().Things)
    {
        FVector Location;
        GetInteractableLocation(Thing.Id, Location);
        Lines.Add(FString::Printf(TEXT("%s at %s"), *FFXStateText::Of(Thing), *Location.ToCompactString()));
    }
    return FString::Join(Lines, TEXT("\n"));
}
