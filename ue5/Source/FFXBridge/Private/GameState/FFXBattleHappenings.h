#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "GameState/FFXBattleRecords.h"

class UFFXChannelSubsystem;

// Bot: What FFX told of in the update that just came in, each in the order it happened, until the subsystem raises its events.
class FFFXBattleHappenings
{
public:
    FFFXBattleHappenings() = default;
    FFFXBattleHappenings(UFFXChannelSubsystem& Channels, const UObject& Owner);

    // Bot: Hands them over, leaving none.
    FFFXBattleHappenings Take();

    TArray<FFFXTurnRecord> Turns;
    TArray<FFFXActionRecord> Actions;
    TArray<FFFXHitRecord> Hits;

private:
    TFFXEventReceiver<FFFXTurnRecord> TurnChannel;
    TFFXEventReceiver<FFFXActionRecord> ActionChannel;
    TFFXEventReceiver<FFFXHitRecord> HitChannel;
};
