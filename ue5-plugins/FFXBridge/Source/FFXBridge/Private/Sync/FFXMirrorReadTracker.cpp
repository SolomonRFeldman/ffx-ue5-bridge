#include "Sync/FFXMirrorReadTracker.h"

#include "DynamicRHI.h"
#include "Misc/ScopeLock.h"
#include "RHICommandList.h"

void FFXMirrorReadTracker::Reads(FRHICommandListImmediate& RHICmdList, uint32 InSession, uint32 FrameId)
{
    if (InSession != Session)
    {
        InFlight.Reset();
        Session = InSession;
    }

    if (InFlight.Num() > 0)
    {
        InFlight.Last().Finished = RHICreateGPUFence(TEXT("FFXMirrorRead"));
        RHICmdList.WriteGPUFence(InFlight.Last().Finished);
    }

    int32 Finished = 0;
    while (Finished < InFlight.Num() && InFlight[Finished].Finished.IsValid() && InFlight[Finished].Finished->Poll())
    {
        ++Finished;
    }
    InFlight.RemoveAt(0, Finished, EAllowShrinking::No);
    InFlight.Add({ FrameId, nullptr });

    FScopeLock ScopeLock(&HeldLock);
    Held.Reset();
    for (const FRead& Read : InFlight) Held.AddUnique(Read.FrameId);
}

void FFXMirrorReadTracker::AddHeld(FHeldFrames& Frames) const
{
    FScopeLock ScopeLock(&HeldLock);
    for (uint32 FrameId : Held) Frames.AddUnique(FrameId);
}
