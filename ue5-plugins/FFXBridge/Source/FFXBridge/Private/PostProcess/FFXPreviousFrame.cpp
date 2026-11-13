#include "PostProcess/FFXPreviousFrame.h"

#include "PostProcess/FFXViewRectCopy.h"
#include "RenderGraphBuilder.h"
#include "SceneView.h"

void FFXPreviousFrame::ForgetStale_RenderThread(uint32 FrameNumber)
{
    for (auto It = KeptFrames.CreateIterator(); It; ++It)
    {
        if (FrameNumber - It.Value()->FrameNumber > 1) It.RemoveCurrent();
    }
}

FRDGTextureRef FFXPreviousFrame::Resolve_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, FIntPoint Size) const
{
    const TUniquePtr<FKeptFrame>* Kept = KeptFrames.Find(View.GetViewKey());
    if (!Kept || !(*Kept)->Texture.IsValid()) return nullptr;
    if ((*Kept)->FrameNumber + 1 != View.Family->FrameNumber || (*Kept)->Size != Size) return nullptr;

    return GraphBuilder.RegisterExternalTexture((*Kept)->Texture);
}

void FFXPreviousFrame::Keep_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassTexture& Finished)
{
    TUniquePtr<FKeptFrame>& Kept = KeptFrames.FindOrAdd(View.GetViewKey());
    if (!Kept.IsValid()) Kept = MakeUnique<FKeptFrame>();

    GraphBuilder.QueueTextureExtraction(
        FFXViewRectCopy::Copy(GraphBuilder, Finished, TEXT("FFXPreviousFrame")), &Kept->Texture);
    Kept->FrameNumber = View.Family->FrameNumber;
    Kept->Size        = Finished.ViewRect.Size();
}
