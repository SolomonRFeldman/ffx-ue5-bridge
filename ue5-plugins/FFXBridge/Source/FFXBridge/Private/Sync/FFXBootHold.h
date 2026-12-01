#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"
#include "Sync/FFXFrameGateLayout.h"

// Bot: Lets an FFX held at its first frame run on, for editor tools that need it to answer outside a play session.
namespace FFXBootHold
{
    inline void Release()
    {
        FFXSharedMemoryChannel FrameGate;
        if (!FrameGate.Open(FFXFrameGateLayout::SectionName, FFXFrameGateLayout::SectionSize, true)) return;

        const uint32 Generation = FrameGate.ReadUInt32(FFXFrameGateLayout::OffBootHold);
        if (Generation != 0) FrameGate.WriteUInt32(FFXFrameGateLayout::OffBootHoldRelease, Generation);
    }
}
