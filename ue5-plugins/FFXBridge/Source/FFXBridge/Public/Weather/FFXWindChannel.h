#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: FFX's global wind as the mod's WindChannel published it: the strength and field-space yaw and pitch, in degrees,
// FFX's cloth solver blows every cloth patch with.
struct FFFXWind
{
    float Strength = 0.0f;
    float YawDegrees = 0.0f;
    float PitchDegrees = 0.0f;

    // Bot: Which way the wind blows in UE5, as FUN_008450d0 turns the angles into a field-space direction.
    FVector Direction() const;
};

// Bot: Reads FFX_UE5_Wind.
class FFXWindChannel
{
public:
    bool TryRead(FFFXWind& Out);

private:
    FFXSharedMemoryChannel Channel;
};
