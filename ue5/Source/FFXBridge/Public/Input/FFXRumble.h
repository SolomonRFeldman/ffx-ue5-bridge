#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "FFXRumble.generated.h"

class APlayerController;
class UFFXChannelSubsystem;

// Bot: The channel ffx.rumble, from the mod's RumbleModule.cs: how hard FFX runs its motors, 0 to 1. Count moves each time
// FFX sets them.
USTRUCT()
struct FFFXRumbleState
{
    GENERATED_BODY()

    UPROPERTY() float Large = 0.0f;
    UPROPERTY() float Small = 0.0f;
    UPROPERTY() uint32 Count = 0;
};

// Bot: Plays FFX's rumble on the player's controller, as force feedback UE5 mixes with its own and mutes while paused.
class FFXBRIDGE_API FFXRumble
{
public:
    void Open(UFFXChannelSubsystem& Channels);

    // Bot: Once per frame. Motors FFX stopped updating fall silent.
    void Play(APlayerController& Player);

private:
    struct FMotor
    {
        float Strength = 0.0f;
        uint64 Feedback = 0;
    };

    void Run(APlayerController& Player, FMotor& Motor, bool bLarge, float Strength);

    TFFXStateReceiver<FFFXRumbleState> Receiver;
    FMotor Large;
    FMotor Small;
    // Bot: Unset until FFX's first count comes, which may be from before play.
    TOptional<uint32> LastCount;
    double CountMovedSeconds = 0.0;
};
