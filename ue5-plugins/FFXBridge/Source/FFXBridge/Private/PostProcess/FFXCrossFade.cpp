#include "PostProcess/FFXCrossFade.h"

#include "FFXCrossFadeShaders.h"
#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneView.h"

void FFXCrossFade::SetOpacity(float InFrozenOpacity)
{
    Weight.store(FMath::Clamp(InFrozenOpacity, 0.0f, 1.0f), std::memory_order_relaxed);
}

FScreenPassTexture FFXCrossFade::Compose_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View,
    const FScreenPassTexture& Composited, FRDGTextureRef FrozenTexture)
{
    if (!FrozenTexture || !Composited.IsValid()) return Composited;

    const float FrozenOpacity = Weight.load(std::memory_order_relaxed);

    const FRDGTextureDesc OutputDesc = FRDGTextureDesc::Create2D(
        Composited.Texture->Desc.Extent, Composited.Texture->Desc.Format,
        FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_RenderTargetable);

    FRDGTextureRef Output = GraphBuilder.CreateTexture(OutputDesc, TEXT("FFXCrossFadeOutput"));

    const FIntRect Rect = Composited.ViewRect;

    FFFXCrossFadeParameters* Parameters = GraphBuilder.AllocParameters<FFFXCrossFadeParameters>();
    Parameters->FFXFrozenOpacity = FrozenOpacity;
    Parameters->FFXLiveColour    = Composited.Texture;
    Parameters->FFXFrozenColour  = FrozenTexture;
    Parameters->FFXBlendSampler  = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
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
