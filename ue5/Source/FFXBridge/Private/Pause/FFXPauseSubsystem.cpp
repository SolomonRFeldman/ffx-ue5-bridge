#include "Pause/FFXPauseSubsystem.h"

#include "Kismet/GameplayStatics.h"

namespace
{
    // Bot: Mirrored by the mod's PauseChannel.cs.
    constexpr TCHAR PauseMemoryName[] = TEXT("FFX_UE5_Pause");
    constexpr int32 PauseMemorySize = 8;
    constexpr int32 RequestedOffset = 0;
    constexpr int32 FfxInPlayOffset = 4;
}

void UFFXPauseSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    if (!Channel.Open(PauseMemoryName, PauseMemorySize, true))
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: couldn't open %s; pausing won't pause FFX."), PauseMemoryName);
    }
    Channel.WriteUInt32(RequestedOffset, 0);
}

void UFFXPauseSubsystem::Deinitialize()
{
    Channel.WriteUInt32(RequestedOffset, 0);
    Channel.Close();
    Super::Deinitialize();
}

void UFFXPauseSubsystem::SetPaused(bool bShouldPause)
{
    if (!UGameplayStatics::SetGamePaused(this, bShouldPause))
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: the game mode refused to %s the game."), bShouldPause ? TEXT("pause") : TEXT("resume"));
        return;
    }

    bPaused = bShouldPause;
    Channel.WriteUInt32(RequestedOffset, bPaused ? 1u : 0u);
    OnPausedChanged.Broadcast(bPaused);
}

bool UFFXPauseSubsystem::IsFfxInPlay() const
{
    return Channel.ReadUInt32(FfxInPlayOffset) != 0;
}

bool UFFXPauseSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
