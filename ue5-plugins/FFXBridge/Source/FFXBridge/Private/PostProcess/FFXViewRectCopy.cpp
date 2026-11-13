#include "PostProcess/FFXViewRectCopy.h"

#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"

FRDGTextureRef FFXViewRectCopy::Copy(FRDGBuilder& GraphBuilder, const FScreenPassTexture& Source, const TCHAR* Name)
{
    const FIntRect Rect = Source.ViewRect;

    const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(
        Rect.Size(), Source.Texture->Desc.Format, FClearValueBinding::Black, TexCreate_ShaderResource);

    FRDGTextureRef Copy = GraphBuilder.CreateTexture(Desc, Name);

    FRHICopyTextureInfo CopyInfo;
    CopyInfo.SourcePosition = FIntVector(Rect.Min.X, Rect.Min.Y, 0);
    CopyInfo.Size           = FIntVector(Rect.Width(), Rect.Height(), 1);
    AddCopyTexturePass(GraphBuilder, Source.Texture, Copy, CopyInfo);

    return Copy;
}
