#include "Pause/FFXPauseSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void UFFXPauseSubsystem::SetPaused(bool bShouldPause)
{
    if (!UGameplayStatics::SetGamePaused(this, bShouldPause))
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: the game mode refused to %s the game."), bShouldPause ? TEXT("pause") : TEXT("resume"));
        return;
    }

    bPaused = bShouldPause;
    GetWorld()->GetSubsystem<UFFXChannelSubsystem>()->SetState(TEXT("ffx.pause"), FFFXPauseRequest{ bPaused });
    OnPausedChanged.Broadcast(bPaused);
}

bool UFFXPauseSubsystem::IsFfxInPlay() const
{
    FFFXPlayState State;
    return GetWorld()->GetSubsystem<UFFXChannelSubsystem>()->GetState(TEXT("ffx.play-state"), State) && State.bInPlay;
}

bool UFFXPauseSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
