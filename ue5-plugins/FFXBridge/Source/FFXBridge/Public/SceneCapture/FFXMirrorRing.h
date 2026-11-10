#pragma once

#include "CoreMinimal.h"

// Bot: FFX publishes each frame's mirrored scene and UI into ring slot frameId % SlotCount (the mod's MirrorFrame), so
// UE5 reads every layer of the FFX frame it paired its camera with.
namespace FFXMirrorRing
{
    constexpr int32 SlotCount = 8;

    inline int32 SlotOf(uint32 FrameId) { return static_cast<int32>(FrameId % SlotCount); }
}
