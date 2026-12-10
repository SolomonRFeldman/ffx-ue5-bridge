#include "Lighting/FFXRoomLightsChannel.h"

namespace
{
    // Bot: Layout matches RoomLightsChannel in the mod.
    const TCHAR*    ChannelName  = TEXT("FFX_UE5_RoomLights");
    constexpr int32 Capacity     = 64;
    constexpr int32 OffSerial    = 0;
    constexpr int32 OffCount     = 4;
    constexpr int32 OffRig       = 16;
    constexpr int32 RigLightSize = 24;
    constexpr int32 OffAmbient   = OffRig + 3 * RigLightSize;
    constexpr int32 OffFog       = OffAmbient + 12;
    constexpr int32 OffSpotLight = 128;
    constexpr int32 OffLights    = 144;
    constexpr int32 LightStride  = 32;
    constexpr int32 SectionSize  = OffLights + Capacity * LightStride;

    constexpr int32 OffRigDirection = 12;

    constexpr int32 OffPosition = 0;
    constexpr int32 OffColour   = 12;
    constexpr int32 OffRadius   = 24;
    constexpr int32 OffFalloff  = 28;

    constexpr int32 TearRetries = 4;
}

bool FFXRoomLightsChannel::TryReadChanged(FFFXRoomLighting& Out)
{
    if (!Channel.IsOpen() && !Channel.Open(ChannelName, SectionSize, false)) return false;

    for (int32 Attempt = 0; Attempt < TearRetries; ++Attempt)
    {
        const uint32 Before = Channel.ReadUInt32(OffSerial);
        if (Before == ReadSerial) return false;
        if (Before == 0 || (Before & 1u) != 0) continue;

        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Out.Rig); ++Index)
        {
            const int32 At = OffRig + Index * RigLightSize;
            Out.Rig[Index].Colour = ReadColour(At);
            Out.Rig[Index].RenderDirection = ReadVector(At + OffRigDirection);
        }
        Out.Ambient = ReadColour(OffAmbient);
        Out.Fog.Colour = ReadColour(OffFog);
        Out.Fog.Near = Channel.ReadFloat(OffFog + 12);
        Out.Fog.Far = Channel.ReadFloat(OffFog + 16);
        Out.Fog.Curve = Channel.ReadFloat(OffFog + 20);
        Out.Fog.Limit = Channel.ReadFloat(OffFog + 24);
        Out.SpotLight = Channel.ReadFloat(OffSpotLight);

        const int32 Count = static_cast<int32>(FMath::Min<uint32>(Channel.ReadUInt32(OffCount), Capacity));
        Out.PointLights.SetNum(Count);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const int32 At = OffLights + Index * LightStride;
            FFFXRoomLight& Light = Out.PointLights[Index];
            Light.FieldPosition = ReadVector(At + OffPosition);
            Light.Colour = ReadColour(At + OffColour);
            Light.Radius = Channel.ReadFloat(At + OffRadius);
            Light.FalloffExponent = Channel.ReadFloat(At + OffFalloff);
        }

        if (Channel.ReadUInt32(OffSerial) != Before) continue;
        ReadSerial = Before;
        return true;
    }
    return false;
}

FVector FFXRoomLightsChannel::ReadVector(int32 Offset) const
{
    return FVector(Channel.ReadFloat(Offset), Channel.ReadFloat(Offset + 4), Channel.ReadFloat(Offset + 8));
}

FLinearColor FFXRoomLightsChannel::ReadColour(int32 Offset) const
{
    return FLinearColor(Channel.ReadFloat(Offset), Channel.ReadFloat(Offset + 4), Channel.ReadFloat(Offset + 8));
}
