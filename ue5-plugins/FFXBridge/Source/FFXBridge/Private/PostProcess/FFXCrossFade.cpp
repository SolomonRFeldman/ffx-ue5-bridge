#include "PostProcess/FFXCrossFade.h"

#include "FFXCrossFadeShaders.h"
#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneView.h"

void FFXCrossFade::SetFrame(float InFrozenOpacity, bool bInComposited)
{
    Weight.store(FMath::Clamp(InFrozenOpacity, 0.0f, 1.0f), std::memory_order_relaxed);
    bComposited.store(bInComposited, std::memory_order_relaxed);
}

void FFXCrossFade::Freeze(FRDGBuilder& GraphBuilder, const FScreenPassTexture& Composited)
{
    const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(
        Composited.Texture->Desc.Extent, Composited.Texture->Desc.Format,
        FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_RenderTargetable);

    FRDGTextureRef Copy = GraphBuilder.CreateTexture(Desc, TEXT("FFXCrossFadeFrozen"));
    AddCopyTexturePass(GraphBuilder, Composited.Texture, Copy);
    GraphBuilder.QueueTextureExtraction(Copy, &Frozen);
}

FScreenPassTexture FFXCrossFade::Compose_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassTexture& Composited)
{
    const float FrozenOpacity = Weight.load(std::memory_order_relaxed);
    const bool  bRunning      = bComposited.load(std::memory_order_relaxed);
    if (!bRunning || !Composited.IsValid())
    {
        Frozen.SafeRelease();
        return Composited;
    }
    if (Frozen.IsValid() && Frozen->GetDesc().Extent != Composited.Texture->Desc.Extent)
    {
        Frozen.SafeRelease();
    }
    if (!Frozen.IsValid())
    {
        Freeze(GraphBuilder, Composited);
        return Composited;
    }

    FRDGTextureRef FrozenTexture = GraphBuilder.RegisterExternalTexture(Frozen, TEXT("FFXCrossFadeFrozen"));
    const FRDGTextureDesc OutputDesc = FRDGTextureDesc::Create2D(
        Composited.Texture->Desc.Extent, Composited.Texture->Desc.Format,
        FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_RenderTargetable);

    FRDGTextureRef Output = GraphBuilder.CreateTexture(OutputDesc, TEXT("FFXCrossFadeOutput"));

    const FIntRect Rect = Composited.ViewRect;

    FFFXCrossFadeParameters* Parameters = GraphBuilder.AllocParameters<FFFXCrossFadeParameters>();
    Parameters->FFXFrozenOpacity  = FrozenOpacity;
    Parameters->FFXLiveColour   = Composited.Texture;
    Parameters->FFXFrozenColour = FrozenTexture;
    Parameters->FFXBlendSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
    Parameters->FFXColourInvSize = FVector2f(
        1.0f / FMath::Max(Composited.Texture->Desc.Extent.X, 1),
        1.0f / FMath::Max(Composited.Texture->Desc.Extent.Y, 1));
    Parameters->RenderTargets[0] = FRenderTargetBinding(Output, ERenderTargetLoadAction::ENoAction);

    TShaderMapRef<FFFXCrossFadePS> PixelShader(GetGlobalShaderMap(View.GetFeatureLevel()));

    FPixelShaderUtils::AddFullscreenPass(
        GraphBuilder, GetGlobalShaderMap(View.GetFeatureLevel()),
        RDG_EVENT_NAME("FFXCrossFade(%.3f)", FrozenOpacity),
        PixelShader, Parameters, Rect);

    return FScreenPassTexture(Output, Rect);
}
