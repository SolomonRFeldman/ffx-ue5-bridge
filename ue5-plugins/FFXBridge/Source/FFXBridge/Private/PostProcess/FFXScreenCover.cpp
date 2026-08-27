#include "PostProcess/FFXScreenCover.h"

#include "FFXScreenCoverShaders.h"
#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "SceneView.h"

void FFXScreenCover::SetColour(const FLinearColor& InColour)
{
    ColourR.store(InColour.R, std::memory_order_relaxed);
    ColourG.store(InColour.G, std::memory_order_relaxed);
    ColourB.store(InColour.B, std::memory_order_relaxed);
    ColourA.store(InColour.A, std::memory_order_relaxed);
}

void FFXScreenCover::Draw_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Output)
{
    if (!IsActive() || !Output.IsValid()) return;

    const float Alpha = ColourA.load(std::memory_order_relaxed);

    FFFXScreenCoverParameters* Parameters = GraphBuilder.AllocParameters<FFFXScreenCoverParameters>();
    Parameters->FFXCoverColour = FVector4f(
        ColourR.load(std::memory_order_relaxed), ColourG.load(std::memory_order_relaxed),
        ColourB.load(std::memory_order_relaxed), Alpha);
    Parameters->RenderTargets[0] = FRenderTargetBinding(Output.Texture, ERenderTargetLoadAction::ELoad);

    TShaderMapRef<FFFXScreenCoverPS> PixelShader(GetGlobalShaderMap(View.GetFeatureLevel()));

    // Bot: Colour only - scene colour's alpha carries UE5's own meaning after the tonemapper.
    FRHIBlendState* Blend = TStaticBlendState<
        CW_RGB, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha,
        BO_Add, BF_Zero, BF_One>::GetRHI();

    FPixelShaderUtils::AddFullscreenPass(
        GraphBuilder, GetGlobalShaderMap(View.GetFeatureLevel()),
        RDG_EVENT_NAME("FFXScreenCover(%.3f)", Alpha),
        PixelShader, Parameters, Output.ViewRect, Blend);
}
