#pragma once

#include "CoreMinimal.h"

// Bot: Wire layout of FFX_UE5_FrameGate, matching the mod's FrameGateLayout.cs.
namespace FFXFrameGateLayout
{
    inline constexpr const TCHAR* SectionName      = TEXT("FFX_UE5_FrameGate");
    inline constexpr const TCHAR* ReleaseEventName = TEXT("FFX_UE5_FrameGate_Release");
    inline constexpr int32 SectionSize = 76;

    inline constexpr int32 OffReleased        = 4;
    inline constexpr int32 OffConsumed        = 8;
    inline constexpr int32 OffCadence         = 12;
    inline constexpr int32 OffUeHeartbeat     = 16;
    inline constexpr int32 OffFfxHeartbeat    = 20;
    inline constexpr int32 OffHeldMirrorVersion = 24;
    inline constexpr int32 OffHeldMirrorCount   = 28;
    inline constexpr int32 OffHeldMirrorFrames  = 32;
    inline constexpr int32 OffBootHold        = 64;
    inline constexpr int32 OffBootHoldRelease = 68;

    inline constexpr int32 OffFfxSession      = 72;

    inline constexpr int32 HeldMirrorFrameCapacity = 8;

    inline constexpr uint32 HeartbeatStaleMilliseconds = 250;
}
