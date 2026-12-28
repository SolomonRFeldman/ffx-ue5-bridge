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
    FfxSession = GetWorld()->GetSubsystem<UFFXChannelSubsystem>()->ReceiveState<FFFXSessionRecord>(TEXT("ffx.session"));
    FfxSession.Changed(this, [this] { FollowFfx(); });
}

void AFFXBridgeGameMode::FollowFfx()
{
    FFFXSessionRecord Session;
    const bool bFfxIsReady = FfxSession.TryGet(Session);
    if (GetWorld()->HasBegunPlay())
    {
        if (!bFfxIsReady) GetWorld()->ServerTravel(TEXT("?Restart"));
    }
    else if (bFfxIsReady)
    {
        Super::StartPlay();
    }
}
