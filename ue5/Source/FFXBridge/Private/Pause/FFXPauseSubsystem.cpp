#include "Pause/FFXPauseSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Kismet/GameplayStatics.h"

void UFFXPauseSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Request = Channels.SendState<FFFXPauseRequest>(TEXT("ffx.pause"));
    PlayState = Channels.ReceiveState<FFFXPlayState>(TEXT("ffx.play-state"));
}

void UFFXPauseSubsystem::SetPaused(bool bShouldPause)
{
    if (!UGameplayStatics::SetGamePaused(this, bShouldPause))
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: the game mode refused to %s the game."), bShouldPause ? TEXT("pause") : TEXT("resume"));
        return;
    }

    bPaused = bShouldPause;
    Request.Set({ bPaused });
    OnPausedChanged.Broadcast(bPaused);
}

bool UFFXPauseSubsystem::IsFfxInPlay() const
{
    FFFXPlayState State;
    return PlayState.TryGet(State) && State.bInPlay;
}

bool UFFXPauseSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
