#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameState/FFXSessionSubsystem.h"
#include "FFXBridgeGameMode.generated.h"

// Holds every actor's BeginPlay until FFX is in a room, so whatever begins play can count on FFX. Should FFX go away, the
// level starts over and waits for the next. A mod's own game mode extends this one.
UCLASS()
class FFXBRIDGE_API AFFXBridgeGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFFXBridgeGameMode();

    virtual void StartPlay() override;

private:
    void FollowFfx();

    TFFXStateReceiver<FFFXSessionRecord> FfxSession;
};
