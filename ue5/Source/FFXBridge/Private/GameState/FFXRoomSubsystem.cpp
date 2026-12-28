#include "GameState/FFXRoomSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXRoomRecords.h"
#include "GameState/FFXSessionSubsystem.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXRoomSubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXRoomTypes)

class FFFXRoomViews
{
public:
    explicit FFFXRoomViews(UFFXChannelSubsystem& Channels)
    {
        Room.Open(TEXT("room"), Channels.ReceiveState<FFFXRoomRecord>(TEXT("ffx.room")), [](const FFFXRoomRecord& Sent) { return Sent; });
        Next.Open(TEXT("next room"), Channels.ReceiveState<FFFXNextRoomRecord>(TEXT("ffx.room.next")), [](const FFFXNextRoomRecord& Sent) { return Sent; });
        Exits.Open(TEXT("exits"), Channels.ReceiveState<FFFXExitsRecord>(TEXT("ffx.room.exits")), &FFXRoomRecords::ToExits);
    }

    TFFXStateView<FFFXRoomRecord, FFFXRoomRecord> Room;
    TFFXStateView<FFFXNextRoomRecord, FFFXNextRoomRecord> Next;
    TFFXStateView<FFFXExitsRecord, TArray<FFFXRoomExit>> Exits;
};

void UFFXRoomSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Session = Collection.InitializeDependency<UFFXSessionSubsystem>();
    Views = MakePimpl<FFFXRoomViews>(*Collection.InitializeDependency<UFFXChannelSubsystem>());
}

int32 UFFXRoomSubsystem::GetId() const { return Views->Room.Get().Id; }
const FString& UFFXRoomSubsystem::GetPlaceName() const { return Views->Room.Get().PlaceName; }
const FString& UFFXRoomSubsystem::GetLevelName() const { return Views->Room.Get().LevelName; }
int32 UFFXRoomSubsystem::GetEntrance() const { return Views->Room.Get().Entrance; }
int32 UFFXRoomSubsystem::GetPreviousRoomId() const { return Views->Room.Get().PreviousRoomId; }
const TArray<FFFXRoomExit>& UFFXRoomSubsystem::GetExits() const { return Views->Exits.Get(); }
bool UFFXRoomSubsystem::IsUnderwater() const { return Views->Room.Get().bUnderwater; }

void UFFXRoomSubsystem::RaiseEvents()
{
    const FTold Before = Told;
    const FTold Now = { GetId(), GetLevelName(), Views->Next.Get().Id, Session->GetGamesStarted() };
    Told = Now;

    // Bot: A game that starts is the session's to tell of, alone.
    if (Now.GamesStarted != Before.GamesStarted || Session->IsGameStarting()) return;

    RaiseArrival(Before, Now);
    RaiseDeparture(Before, Now);
}

void UFFXRoomSubsystem::RaiseArrival(const FTold& Before, const FTold& Now)
{
    if (Before.Id == Now.Id) return;

    if (Before.Id != INDEX_NONE) OnLeft.Broadcast(Before.Id, Before.LevelName);
    OnEntered.Broadcast(Now.Id, Now.LevelName);
}

void UFFXRoomSubsystem::RaiseDeparture(const FTold& Before, const FTold& Now)
{
    if (Now.NextId == INDEX_NONE || Now.NextId == Now.Id || Now.NextId == Before.NextId) return;

    // Bot: A script can send FFX elsewhere on its way: the room is left once, for another next.
    const bool bWasOnItsWay = Before.NextId != INDEX_NONE && Before.Id == Now.Id;
    if (!bWasOnItsWay) OnLeaving.Broadcast(Now.Id, Now.LevelName);
    OnEntering.Broadcast(Now.NextId, Views->Next.Get().LevelName);
}

FString UFFXRoomSubsystem::Describe() const
{
    TArray<FString> Lines = { FFXStateText::Of(Views->Room.Get()) };
    for (const FFFXRoomExit& Exit : GetExits()) Lines.Add(TEXT("exit ") + FFXStateText::Of(Exit));
    return FString::Join(Lines, TEXT("\n"));
}
