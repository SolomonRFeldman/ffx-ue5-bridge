#include "GameState/FFXBattleHappenings.h"

#include "Channels/FFXChannelSubsystem.h"

FFFXBattleHappenings::FFFXBattleHappenings(UFFXChannelSubsystem& Channels, const UObject& Owner)
    : TurnChannel(Channels.ReceiveEvents<FFFXTurnRecord>(TEXT("ffx.battle.turns")))
    , ActionChannel(Channels.ReceiveEvents<FFFXActionRecord>(TEXT("ffx.battle.actions")))
    , HitChannel(Channels.ReceiveEvents<FFFXHitRecord>(TEXT("ffx.battle.hits")))
{
    TurnChannel.Received(&Owner, [this](const FFFXTurnRecord& Turn) { Turns.Add(Turn); });
    ActionChannel.Received(&Owner, [this](const FFFXActionRecord& Action) { Actions.Add(Action); });
    HitChannel.Received(&Owner, [this](const FFFXHitRecord& Hit) { Hits.Add(Hit); });
}

FFFXBattleHappenings FFFXBattleHappenings::Take()
{
    FFFXBattleHappenings Taken;
    Taken.Turns = MoveTemp(Turns);
    Taken.Actions = MoveTemp(Actions);
    Taken.Hits = MoveTemp(Hits);
    return Taken;
}
