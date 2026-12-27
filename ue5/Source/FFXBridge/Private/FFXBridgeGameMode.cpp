#include "FFXBridgeGameMode.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/SpectatorPawn.h"

AFFXBridgeGameMode::AFFXBridgeGameMode()
{
    DefaultPawnClass = ASpectatorPawn::StaticClass();
}

void AFFXBridgeGameMode::StartPlay()
{
    Scene = GetWorld()->GetSubsystem<UFFXChannelSubsystem>()->ReceiveState<FFFXSceneIdentity>(TEXT("ffx.scene"));
    Scene.Changed(this, [this] { FollowFfx(); });
}

void AFFXBridgeGameMode::FollowFfx()
{
    FFFXSceneIdentity Room;
    const bool bFfxRuns = Scene.TryGet(Room);
    if (GetWorld()->HasBegunPlay())
    {
        if (!bFfxRuns) GetWorld()->ServerTravel(TEXT("?Restart"));
    }
    else if (!Room.LevelName.IsEmpty())
    {
        Super::StartPlay();
    }
}
