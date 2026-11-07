#include "PostProcess/FFXPreviousFrame.h"

#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneView.h"

namespace
{
    // Bot: Exactly the view rect, so a texture coordinate over the screen addresses it directly.
    FRDGTextureRef CopyViewRect(FRDGBuilder& GraphBuilder, const FScreenPassTexture& Finished)
    {
        const FIntRect Rect = Finished.ViewRect;

        const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(
            Rect.Size(), Finished.Texture->Desc.Format, FClearValueBinding::Black, TexCreate_ShaderResource);

        FRDGTextureRef Copy = GraphBuilder.CreateTexture(Desc, TEXT("FFXPreviousFrame"));

        FRHICopyTextureInfo CopyInfo;
        CopyInfo.SourcePosition = FIntVector(Rect.Min.X, Rect.Min.Y, 0);
        CopyInfo.Size           = FIntVector(Rect.Width(), Rect.Height(), 1);
        AddCopyTexturePass(GraphBuilder, Finished.Texture, Copy, CopyInfo);

        return Copy;
    }
}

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

    GraphBuilder.QueueTextureExtraction(CopyViewRect(GraphBuilder, Finished), &Kept->Texture);
    Kept->FrameNumber = View.Family->FrameNumber;
    Kept->Size        = Finished.ViewRect.Size();
}
