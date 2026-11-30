#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"

// Bot: Game thread. Follows which FFX frames UE5 may still read mirror pixels of: each UE5 frame reads the FFX frame it
// shows, and a GPU fence queued at the start of the next UE5 frame marks when that read has finished. The mod reuses a
// frame's textures once it is none of these (Ue5MirrorReads in the mod).
class FFXBRIDGE_API FFXMirrorReadTracker
{
public:
    using FHeldFrames = TArray<uint32, TInlineAllocator<8>>;

    // Bot: At the start of each UE5 frame, before FFX is released: the last frame's rendering is all queued by now.
    // Returns the frames the GPU is still drawing with, the one shown and SelectedFrameId, the one picked to show next.
    FHeldFrames BeginFrame(uint32 SelectedFrameId);

    // Bot: After UE5 picks the FFX frame it shows this frame. Frames of an earlier FFX session read that session's
    // textures, so they hold none of this one's.
    void Reads(uint32 Session, uint32 FrameId);

    void Reset();

private:
    struct FRead
    {
        uint32 FrameId = 0;
        FGPUFenceRHIRef Finished;
    };

    TArray<FRead> InFlight;
    uint32 Session = 0;
    uint32 LastRead = 0;
    bool bHaveRead = false;
};
