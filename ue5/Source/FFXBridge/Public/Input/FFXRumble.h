#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

class APlayerController;

// Bot: Plays FFX's rumble on the player's controller, as force feedback UE5 mixes with its own and mutes while paused.
class FFXBRIDGE_API FFXRumble
{
public:
    void Open();
    void Close();

    // Bot: Once per frame. Motors FFX stopped updating fall silent.
    void Play(APlayerController& Player);

private:
    struct FMotor
    {
        float Strength = 0.0f;
        uint64 Feedback = 0;
    };

    void Run(APlayerController& Player, FMotor& Motor, bool bLarge, float Strength);

    FFXSharedMemoryChannel Channel;
    FMotor Large;
    FMotor Small;
    uint32 LastCount = 0;
    double CountMovedSeconds = 0.0;
};
