#pragma once

#include "CoreMinimal.h"

// Bot: Matches the mod's ChannelLayout.cs, which describes it.
enum class EFFXChannelKind : uint32 { State = 1, Event, Store };

namespace FFXChannelLayout
{
    inline constexpr uint32 Version = 2;

    inline constexpr const TCHAR* FfxEndpointName = TEXT("FFX_UE5_Channels_Ffx");
    inline constexpr const TCHAR* Ue5EndpointName = TEXT("FFX_UE5_Channels_Ue5");
    inline constexpr int32 EndpointSize       = 20;
    inline constexpr int32 OffEndpointVersion  = 0;
    inline constexpr int32 OffEndpointSession  = 4;
    inline constexpr int32 OffEndpointProcess  = 8;
    inline constexpr int32 OffEndpointRevision = 12;
    inline constexpr int32 OffEndpointSend     = 16;

    inline constexpr int32 OffSequence    = 0;
    inline constexpr int32 OffLength      = 4;
    inline constexpr int32 OffSend        = 8;
    inline constexpr int32 OffReceiver    = 12;
    inline constexpr int32 OffKind        = 16;
    inline constexpr int32 OffShapeLength = 20;
    inline constexpr int32 OffShape       = 24;

    inline constexpr uint32 NoValue = MAX_uint32;

    inline FString SectionName(uint32 Session, const FString& Channel) { return FString::Printf(TEXT("FFX_UE5_Channel_%u_%s"), Session, *Channel); }
    inline FString StoreName(uint32 Session, const FString& Channel) { return FString::Printf(TEXT("FFX_UE5_ChannelStore_%u_%s"), Session, *Channel); }
}
