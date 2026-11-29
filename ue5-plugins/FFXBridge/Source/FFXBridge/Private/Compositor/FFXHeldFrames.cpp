#include "Compositor/FFXHeldFrames.h"

#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Compositor/FFXViewRectCopy.h"

void FFXHeldFrames::Begin_RenderThread(uint32 FfxFrameId, bool bStepsEveryDrawing)
{
    const bool bAdvances = bStepsEveryDrawing || !bHaveShown || FfxFrameId != ShownFrameId;
    ShownFrameId = FfxFrameId;
    bHaveShown = true;

    for (FHeld& Frame : Frames)
    {
        Frame.Working = nullptr;
        if (!bAdvances || !Frame.Pending.IsValid()) continue;

        Frame.Committed = MoveTemp(Frame.Pending);
    }
}

void FFXHeldFrames::End_RenderThread(FRDGBuilder& GraphBuilder)
{
    for (FHeld& Frame : Frames)
    {
        if (Frame.Working) GraphBuilder.QueueTextureExtraction(Frame.Working, &Frame.Pending);
        Frame.Working = nullptr;
    }
}

void FFXHeldFrames::Hold_RenderThread(FRDGBuilder& GraphBuilder, EFFXHeldFrame Held, const FScreenPassTexture& Source)
{
    FHeld* Frame = Find(Held);
    if (!Frame) return;

    Frame->Working = FFXViewRectCopy::Copy(GraphBuilder, Source, TEXT("FFXHeldFrame"));
}

FScreenPassTexture FFXHeldFrames::Read_RenderThread(FRDGBuilder& GraphBuilder, EFFXHeldFrame Held)
{
    FHeld* Frame = Find(Held);
    if (!Frame) return FScreenPassTexture();

    FRDGTextureRef Texture = Frame->Working;
    if (!Texture && Frame->Committed.IsValid())
    {
        Texture = GraphBuilder.RegisterExternalTexture(Frame->Committed, TEXT("FFXHeldFrame"));
    }
    return Texture ? FScreenPassTexture(Texture) : FScreenPassTexture();
}

FFXHeldFrames::FHeld* FFXHeldFrames::Find(EFFXHeldFrame Held)
{
    switch (Held)
    {
    case EFFXHeldFrame::HeldA:      return &Frames[0];
    case EFFXHeldFrame::HeldB:      return &Frames[1];
    case EFFXHeldFrame::Accumulate: return &Frames[2];
    case EFFXHeldFrame::HeldC:      return &Frames[3];
    case EFFXHeldFrame::Snapshot:   return &Frames[4];
    default:                        return nullptr;
    }
}
