#include "Weather/FFXWindChannel.h"

#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    // Bot: Layout matches WindChannel in the mod.
    const TCHAR*    WindChannelName = TEXT("FFX_UE5_Wind");
    constexpr int32 WindSectionSize = 64;
    constexpr int32 WindOffSerial   = 0;
    constexpr int32 OffStrength = 4;
    constexpr int32 OffYaw      = 8;
    constexpr int32 OffPitch    = 12;

    constexpr int32 WindTearRetries = 4;
}

FVector FFFXWind::Direction() const
{
    const double Yaw = FMath::DegreesToRadians(YawDegrees);
    const double Pitch = FMath::DegreesToRadians(PitchDegrees);
    const FVector Field(FMath::Sin(Yaw) * FMath::Cos(Pitch), FMath::Sin(Pitch), FMath::Cos(Yaw) * FMath::Cos(Pitch));
    return FFXWorldTransform::FieldPointMatrix().TransformVector(Field).GetSafeNormal();
}

bool FFXWindChannel::TryRead(FFFXWind& Out)
{
    if (!Channel.IsOpen() && !Channel.Open(WindChannelName, WindSectionSize, false)) return false;

    for (int32 Attempt = 0; Attempt < WindTearRetries; ++Attempt)
    {
        const uint32 Before = Channel.ReadUInt32(WindOffSerial);
        if (Before == 0 || (Before & 1u) != 0) continue;

        Out.Strength = Channel.ReadFloat(OffStrength);
        Out.YawDegrees = Channel.ReadFloat(OffYaw);
        Out.PitchDegrees = Channel.ReadFloat(OffPitch);

        if (Channel.ReadUInt32(WindOffSerial) == Before) return true;
    }
    return false;
}
