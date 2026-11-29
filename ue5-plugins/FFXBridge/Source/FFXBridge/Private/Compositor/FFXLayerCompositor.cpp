#include "Compositor/FFXLayerCompositor.h"

#include "Compositor/FFXViewRectCopy.h"
#include "FFXBlendFrameShaders.h"
#include "FFXLayerCompositeShaders.h"
#include "FFXScreenCoverShaders.h"
#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "SceneView.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "SceneTexturesConfig.h"
#include "ScreenPass.h"

namespace
{
    // Bot: Colour only throughout: scene colour's alpha carries UE5's own meaning after the tonemapper.
    FRHIBlendState* AlphaBlend()
    {
        return TStaticBlendState<CW_RGB, BO_Add, BF_SourceAlpha, BF_InverseSourceAlpha, BO_Add, BF_Zero, BF_One>::GetRHI();
    }

    FRHIBlendState* AdditiveBlend()
    {
        return TStaticBlendState<CW_RGB, BO_Add, BF_SourceAlpha, BF_One, BO_Add, BF_Zero, BF_One>::GetRHI();
    }

    // Bot: FFX's Brightness adds a signed lift to the colour; a negative one is subtracted.
    FRHIBlendState* AddBlend()
    {
        return TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_One, BO_Add, BF_Zero, BF_One>::GetRHI();
    }

    FRHIBlendState* SubtractBlend()
    {
        return TStaticBlendState<CW_RGB, BO_ReverseSubtract, BF_One, BF_One, BO_Add, BF_Zero, BF_One>::GetRHI();
    }

    FRHIBlendState* PremultipliedBlend()
    {
        return TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_InverseSourceAlpha, BO_Add, BF_Zero, BF_One>::GetRHI();
    }

    void WarnUnheldFrame(EFFXFrameLayerKind Kind, EFFXHeldFrame Frame)
    {
        static bool bWarned = false;
        if (bWarned) return;

        bWarned = true;
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: FFX's layer %d reads held frame %d, which holds nothing yet or isn't mapped; the layer is skipped"),
            static_cast<int32>(Kind), static_cast<int32>(Frame));
    }
}

FFXLayerCompositor::FFXLayerCompositor(const FAutoRegister& AutoRegister)
    : FSceneViewExtensionBase(AutoRegister)
{
}

void FFXLayerCompositor::SetFrame(FFXFrameComposition&& InComposition, TOptional<FFXEffectRenderer::FFrameData>&& InEffects)
{
    FScopeLock ScopeLock(&HandoffLock);
    Handoff.Composition = MoveTemp(InComposition);
    if (InEffects.IsSet()) Handoff.Effects = MoveTemp(InEffects);
    Handoff.bNew = true;
}

void FFXLayerCompositor::TakeLatestFrame_RenderThread()
{
    FScopeLock ScopeLock(&HandoffLock);
    if (!Handoff.bNew) return;

    Composition = MoveTemp(Handoff.Composition);
    if (Handoff.Effects.IsSet())
    {
        Effects.SetFrame(MoveTemp(Handoff.Effects.GetValue()));
        Handoff.Effects.Reset();
    }
    Handoff.bNew = false;
}

void FFXLayerCompositor::SubscribeToPostProcessingPass(
    EPostProcessingPass Pass, const FSceneView& View, FAfterPassCallbackDelegateArray& InOutPassCallbacks, bool bIsPassEnabled)
{
    if (Pass != EPostProcessingPass::Tonemap || !bIsPassEnabled) return;

    InOutPassCallbacks.Add(FAfterPassCallbackDelegate::CreateRaw(this, &FFXLayerCompositor::AfterTonemap_RenderThread));
}

FScreenPassTexture FFXLayerCompositor::AfterTonemap_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs)
{
    TakeLatestFrame_RenderThread();

    // Bot: FFX's frame is the player's view; editor viewports and scene captures show UE5's world alone.
    const bool bComposesFfxFrame = View.bIsGameView && !View.bIsSceneCapture && !Composition.IsWorldAlone();

    if (!Effects.HasEffects() && !bComposesFfxFrame)
    {
        return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
    }

    const FSceneTextureUniformParameters* SceneTextures =
        Inputs.SceneTextures.SceneTextures ? Inputs.SceneTextures.SceneTextures->GetContents() : nullptr;

    FRDGTextureRef SceneDepth = SceneTextures ? SceneTextures->SceneDepthTexture : nullptr;
    if (Effects.HasEffects() && !SceneDepth)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [effects] no scene depth after the tonemapper; frame skipped"));
        return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
    }

    const FScreenPassTexture SceneColour = FScreenPassTexture::CopyFromSlice(
        GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));

    FScreenPassRenderTarget Output = Inputs.OverrideOutput;
    if (Output.IsValid())
    {
        AddDrawTexturePass(
            GraphBuilder, View, SceneColour,
            FScreenPassRenderTarget(Output.Texture, Output.ViewRect, ERenderTargetLoadAction::ENoAction));
        Output.LoadAction = ERenderTargetLoadAction::ELoad;
    }
    else
    {
        Output = FScreenPassRenderTarget(SceneColour, ERenderTargetLoadAction::ELoad);
    }

    const FFXEffectRenderer::FTarget Target{ View, SceneDepth, Output };
    if (bComposesFfxFrame)
    {
        Compose(GraphBuilder, Target);
    }
    else
    {
        Effects.DrawOverWorld(GraphBuilder, Target);
    }
    return MoveTemp(Output);
}

// Bot: FFX's order: each run of the scene's effects draws at its own scene layer, so the ones FFX draws after its
// transparent pass cover it, and FFX's layers go between them: the transparent pass, the swirl's snapshot and glass,
// the distortions and the screen filters.
void FFXLayerCompositor::Compose(FRDGBuilder& GraphBuilder, const FFXEffectRenderer::FTarget& Target)
{
    const FSceneView& View = Target.View;
    const FScreenPassRenderTarget& Frame = Target.Output;
    // Bot: Effects drawing into the frame sample the live frame from a copy, as a pass can't read its own target.
    auto ReadHeld = [&](EFFXHeldFrame Held)
    {
        return Held == EFFXHeldFrame::Live
            ? FFXViewRectCopy::Copy(GraphBuilder, Frame, TEXT("FFXLiveFrameForEffects"))
            : ReadHeldFrame(GraphBuilder, Frame, Held).Texture;
    };

    HeldFrames.Begin_RenderThread(Composition.FrameId, Composition.bShowsWorld);

    if (!Composition.bShowsWorld) DrawClear(GraphBuilder, View, Frame);
    Effects.DrawUnlayered(GraphBuilder, Target, Composition, ReadHeld);

    for (int32 Index = 0; Index < Composition.Layers.Num(); ++Index)
    {
        const FFXComposedLayer& Layer = Composition.Layers[Index];

        if (Layer.Texture.IsValid())
        {
            DrawMirrored(GraphBuilder, View, Frame, Layer.Texture);
            Effects.DrawLayer(GraphBuilder, Target, Layer, ReadHeld);
            continue;
        }

        switch (Layer.Kind)
        {
        case EFFXFrameLayerKind::Fade:
            DrawFade(GraphBuilder, View, Frame, Layer);
            break;
        case EFFXFrameLayerKind::Hold:
            Hold(GraphBuilder, Frame, Layer.Source, Layer.Destination);
            break;
        case EFFXFrameLayerKind::Snapshot:
            Hold(GraphBuilder, Frame, EFFXHeldFrame::Live, EFFXHeldFrame::Snapshot);
            break;
        case EFFXFrameLayerKind::Blend:
            DrawBlend(GraphBuilder, View, Frame, Layer, FeedsBack(Index) ? Composition.FfxFramesPerStep : 1.0f);
            break;
        case EFFXFrameLayerKind::Brightness:
        {
            const float Lift = FMath::Abs(Layer.Colour.R);
            DrawColour(GraphBuilder, View, Frame, FLinearColor(Lift, Lift, Lift, 1.0f), Layer.Colour.R < 0.0f ? SubtractBlend() : AddBlend());
            break;
        }
        case EFFXFrameLayerKind::Transition:
            // Bot: The swirl veils the frame in black before its glass goes on.
            if (Layer.Colour.A > 0.0f) DrawColour(GraphBuilder, View, Frame, Layer.Colour, AlphaBlend());
            Effects.DrawLayer(GraphBuilder, Target, Layer, ReadHeld);
            break;
        default:
            Effects.DrawLayer(GraphBuilder, Target, Layer, ReadHeld);
            break;
        }
    }

    HeldFrames.End_RenderThread(GraphBuilder);
}

void FFXLayerCompositor::Hold(
    FRDGBuilder& GraphBuilder, const FScreenPassRenderTarget& Target, EFFXHeldFrame Source, EFFXHeldFrame Destination)
{
    const FScreenPassTexture Held = ReadHeldFrame(GraphBuilder, Target, Source);
    if (!Held.IsValid() || Destination == EFFXHeldFrame::Live || Destination == EFFXHeldFrame::None)
    {
        WarnUnheldFrame(EFFXFrameLayerKind::Hold, Held.IsValid() ? Destination : Source);
        return;
    }

    HeldFrames.Hold_RenderThread(GraphBuilder, Destination, Held);
}

// Bot: A blend feeds back when the frame it lays over is held again later in the same frame: Blendframe's trail and
// Blur's. Its strength is per step, so a step of several FFX frames compounds it.
bool FFXLayerCompositor::FeedsBack(int32 BlendIndex) const
{
    const EFFXHeldFrame Read = Composition.Layers[BlendIndex].Source;
    for (int32 Index = BlendIndex + 1; Index < Composition.Layers.Num(); ++Index)
    {
        const FFXComposedLayer& Later = Composition.Layers[Index];
        if (Later.Kind == EFFXFrameLayerKind::Hold && Later.Source == EFFXHeldFrame::Live && Later.Destination == Read) return true;
    }
    return false;
}

void FFXLayerCompositor::DrawBlend(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target, const FFXComposedLayer& Layer,
    float Steps)
{
    const FScreenPassTexture Held = Layer.Source == EFFXHeldFrame::Live
        ? FScreenPassTexture()
        : ReadHeldFrame(GraphBuilder, Target, Layer.Source);
    if (!Held.IsValid())
    {
        WarnUnheldFrame(Layer.Kind, Layer.Source);
        return;
    }

    const FIntRect& Rect = Target.ViewRect;
    const FIntRect& HeldRect = Held.ViewRect;
    const FVector2f Extent(Held.Texture->Desc.Extent.X, Held.Texture->Desc.Extent.Y);

    FFFXBlendFrameParameters* Parameters = GraphBuilder.AllocParameters<FFFXBlendFrameParameters>();
    Parameters->FFXHeldFrame = Held.Texture;
    Parameters->FFXHeldFrameSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp>::GetRHI();
    // Bot: The zoom compounds too: a scale S about a centre c (Bias = (1 - S) * c) taken n times is S^n about c.
    const FVector2f Scale(FMath::Pow(Layer.Sampling.Scale.X, Steps), FMath::Pow(Layer.Sampling.Scale.Y, Steps));
    const FVector2f Bias(
        FMath::IsNearlyEqual(Layer.Sampling.Scale.X, 1.0f) ? Layer.Sampling.Bias.X : (1.0f - Scale.X) * Layer.Sampling.Bias.X / (1.0f - Layer.Sampling.Scale.X),
        FMath::IsNearlyEqual(Layer.Sampling.Scale.Y, 1.0f) ? Layer.Sampling.Bias.Y : (1.0f - Scale.Y) * Layer.Sampling.Bias.Y / (1.0f - Layer.Sampling.Scale.Y));

    Parameters->FFXColour = FVector4f(Layer.Colour);
    Parameters->FFXSteps = Steps;
    Parameters->FFXUvScaleBias = FVector4f(Scale.X, Scale.Y, Bias.X, Bias.Y);
    Parameters->FFXAlphaFloor = Layer.Sampling.AlphaFloor;
    Parameters->FFXViewToTexture = FVector4f(
        HeldRect.Width() / Extent.X, HeldRect.Height() / Extent.Y, HeldRect.Min.X / Extent.X, HeldRect.Min.Y / Extent.Y);
    Parameters->FFXViewRect = FVector4f(Rect.Min.X, Rect.Min.Y, Rect.Width(), Rect.Height());
    Parameters->RenderTargets[0] = FRenderTargetBinding(Target.Texture, ERenderTargetLoadAction::ELoad);

    FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
    TShaderMapRef<FFFXBlendFramePS> PixelShader(ShaderMap);

    FPixelShaderUtils::AddFullscreenPass(
        GraphBuilder, ShaderMap, RDG_EVENT_NAME("FFXBlendFrame(%.3f)", Layer.Colour.A), PixelShader, Parameters,
        Target.ViewRect, Layer.bAdditiveColour ? AdditiveBlend() : AlphaBlend());
}

FScreenPassTexture FFXLayerCompositor::ReadHeldFrame(
    FRDGBuilder& GraphBuilder, const FScreenPassRenderTarget& Target, EFFXHeldFrame Frame)
{
    return Frame == EFFXHeldFrame::Live
        ? FScreenPassTexture(Target.Texture, Target.ViewRect)
        : HeldFrames.Read_RenderThread(GraphBuilder, Frame);
}

void FFXLayerCompositor::DrawClear(FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target)
{
    DrawColour(GraphBuilder, View, Target, FLinearColor::Black, AlphaBlend());
}

void FFXLayerCompositor::DrawMirrored(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target, FRHITexture* Texture)
{
    const FIntRect Rect = Target.ViewRect;

    FFFXLayerCompositeParameters* Parameters = GraphBuilder.AllocParameters<FFFXLayerCompositeParameters>();
    Parameters->FFXLayerTexture = Texture;
    Parameters->FFXLayerSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
    Parameters->FFXOutputRectMinAndInvSize = FVector4f(
        Rect.Min.X, Rect.Min.Y, 1.0f / FMath::Max(Rect.Width(), 1), 1.0f / FMath::Max(Rect.Height(), 1));
    Parameters->RenderTargets[0] = FRenderTargetBinding(Target.Texture, ERenderTargetLoadAction::ELoad);

    FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
    TShaderMapRef<FFFXLayerCompositePS> PixelShader(ShaderMap);

    FPixelShaderUtils::AddFullscreenPass(
        GraphBuilder, ShaderMap, RDG_EVENT_NAME("FFXMirroredLayer"), PixelShader, Parameters, Rect, PremultipliedBlend());
}

// Bot: FFX draws the fade's colour straight into its 8-bit frame, so it goes into UE5's encoded frame as it is.
void FFXLayerCompositor::DrawFade(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target, const FFXComposedLayer& Fade)
{
    DrawColour(GraphBuilder, View, Target, Fade.Colour, Fade.bAdditiveColour ? AdditiveBlend() : AlphaBlend());
}

void FFXLayerCompositor::DrawColour(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target,
    const FLinearColor& Colour, FRHIBlendState* Blend)
{
    FFFXScreenCoverParameters* Parameters = GraphBuilder.AllocParameters<FFFXScreenCoverParameters>();
    Parameters->FFXCoverColour = FVector4f(Colour);
    Parameters->RenderTargets[0] = FRenderTargetBinding(Target.Texture, ERenderTargetLoadAction::ELoad);

    FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
    TShaderMapRef<FFFXScreenCoverPS> PixelShader(ShaderMap);

    FPixelShaderUtils::AddFullscreenPass(
        GraphBuilder, ShaderMap, RDG_EVENT_NAME("FFXColourLayer(%.3f)", Colour.A), PixelShader, Parameters,
        Target.ViewRect, Blend);
}
