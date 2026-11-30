#include "Sync/FFXMirrorReadTracker.h"

#include "DynamicRHI.h"
#include "RenderingThread.h"
#include "RHICommandList.h"

FFXMirrorReadTracker::FHeldFrames FFXMirrorReadTracker::BeginFrame(uint32 SelectedFrameId)
{
    if (InFlight.Num() > 0 && !InFlight.Last().Finished.IsValid())
    {
        FGPUFenceRHIRef Fence = RHICreateGPUFence(TEXT("FFXMirrorRead"));
        InFlight.Last().Finished = Fence;
        ENQUEUE_RENDER_COMMAND(FFXMirrorReadFinished)([Fence](FRHICommandListImmediate& RHICmdList)
        {
            RHICmdList.WriteGPUFence(Fence);
        });
    }

    int32 Finished = 0;
    while (Finished < InFlight.Num() && InFlight[Finished].Finished.IsValid() && InFlight[Finished].Finished->Poll())
    {
        ++Finished;
    }
    InFlight.RemoveAt(0, Finished, EAllowShrinking::No);

    FHeldFrames Held;
    Held.Add(SelectedFrameId);
    if (bHaveRead) Held.AddUnique(LastRead);
    for (const FRead& Read : InFlight) Held.AddUnique(Read.FrameId);
    return Held;
}

void FFXMirrorReadTracker::Reads(uint32 InSession, uint32 FrameId)
{
    if (InSession != Session)
    {
        InFlight.Reset();
        Session = InSession;
    }

    LastRead = FrameId;
    bHaveRead = true;
    InFlight.Add({ FrameId, nullptr });
}

void FFXMirrorReadTracker::Reset()
{
    InFlight.Reset();
    Session = 0;
    bHaveRead = false;
}
