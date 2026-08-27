#include "PostProcess/FFXFrozenFrame.h"

#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"

FRDGTextureRef FFXFrozenFrame::Resolve_RenderThread(
    FRDGBuilder& GraphBuilder, const FScreenPassTexture& Composited)
{
    if (!IsHeld() || !Composited.IsValid())
    {
        Frozen.SafeRelease();
        return nullptr;
    }

    if (Frozen.IsValid())
    {
        return GraphBuilder.RegisterExternalTexture(Frozen, TEXT("FFXFrozenFrame"));
    }

    // Bot: Copied into a texture of its own rather than extracted from scene colour, whose
    // allocation later passes keep writing to.
    const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(
        Composited.Texture->Desc.Extent, Composited.Texture->Desc.Format,
        FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_RenderTargetable);

    FRDGTextureRef Copy = GraphBuilder.CreateTexture(Desc, TEXT("FFXFrozenFrame"));
    AddCopyTexturePass(GraphBuilder, Composited.Texture, Copy);
    GraphBuilder.QueueTextureExtraction(Copy, &Frozen);

    return Copy;
}
