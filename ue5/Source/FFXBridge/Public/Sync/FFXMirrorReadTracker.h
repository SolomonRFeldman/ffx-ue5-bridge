#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "RHIResources.h"

class FRHICommandListImmediate;

// Bot: Render thread. Follows which FFX frames UE5 may still read mirror pixels of: each UE5 frame reads the FFX frame
// it shows, and a GPU fence written as the next UE5 frame starts rendering marks when that read has finished. The mod
// reuses a frame's textures once it is none of these (Ue5MirrorReads in the mod).
class FFXBRIDGE_API FFXMirrorReadTracker
{
public:
    using FHeldFrames = TArray<uint32, TInlineAllocator<8>>;

    // Bot: Once per UE5 frame as it starts rendering, with the FFX frame it shows: the last frame's rendering is all
    // queued by now. Frames of an earlier FFX session read that session's textures, so they hold none of this one's.
    void Reads(FRHICommandListImmediate& RHICmdList, uint32 Session, uint32 FrameId);

    // Bot: Any thread: adds the frames the GPU may still read, the one shown included.
    void AddHeld(FHeldFrames& Frames) const;

private:
    struct FRead
    {
        uint32 FrameId = 0;
        FGPUFenceRHIRef Finished;
    };

    TArray<FRead> InFlight;
    uint32 Session = 0;

    mutable FCriticalSection HeldLock;
    FHeldFrames Held;
};
