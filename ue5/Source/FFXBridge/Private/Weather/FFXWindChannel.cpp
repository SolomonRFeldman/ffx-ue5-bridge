#include "Weather/FFXWindChannel.h"

#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    // Bot: Layout matches WindChannel in the mod.
    const TCHAR*    ChannelName = TEXT("FFX_UE5_Wind");
    constexpr int32 SectionSize = 64;
    constexpr int32 OffSerial   = 0;
    constexpr int32 OffStrength = 4;
    constexpr int32 OffYaw      = 8;
    constexpr int32 OffPitch    = 12;

    constexpr int32 TearRetries = 4;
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
    if (!Channel.IsOpen() && !Channel.Open(ChannelName, SectionSize, false)) return false;

    for (int32 Attempt = 0; Attempt < TearRetries; ++Attempt)
    {
        const uint32 Before = Channel.ReadUInt32(OffSerial);
        if (Before == 0 || (Before & 1u) != 0) continue;

        Out.Strength = Channel.ReadFloat(OffStrength);
        Out.YawDegrees = Channel.ReadFloat(OffYaw);
        Out.PitchDegrees = Channel.ReadFloat(OffPitch);

        if (Channel.ReadUInt32(OffSerial) == Before) return true;
    }
    return false;
}
