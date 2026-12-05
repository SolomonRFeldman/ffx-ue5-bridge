#include "SceneCapture/FFXExposureMask.h"

#include "Engine/TextureRenderTarget2D.h"
#include "FFXExposureMaskShaders.h"
#include "FFXMirrorTexture.h"
#include "GlobalShader.h"
#include "PixelShaderUtils.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderUtils.h"
#include "SceneTexturesConfig.h"
#include "SceneView.h"
#include "ScreenPass.h"

FFXExposureMask::FFXExposureMask(const FAutoRegister& AutoRegister)
    : FSceneViewExtensionBase(AutoRegister)
{
}

void FFXExposureMask::SetMirror(
    UFFXMirrorTexture* InDepthTexture, UFFXMirrorTexture* InSurfaceDepthTexture, FVector2f InDepthMapping,
    float InDistanceScale)
{
    FTextureRHIRef DepthRHI = InDepthTexture ? InDepthTexture->GetExternalTextureRHI() : FTextureRHIRef();
    FTextureRHIRef SurfaceRHI = InSurfaceDepthTexture ? InSurfaceDepthTexture->GetExternalTextureRHI() : FTextureRHIRef();

    FScopeLock ScopeLock(&Lock);
    MirrorDepthRHI  = MoveTemp(DepthRHI);
    SurfaceDepthRHI = MoveTemp(SurfaceRHI);
    DepthMapping   = InDepthMapping;
    DistanceScale  = InDistanceScale;
}

void FFXExposureMask::ClearMirror()
{
    FScopeLock ScopeLock(&Lock);
    MirrorDepthRHI.SafeRelease();
    SurfaceDepthRHI.SafeRelease();
}

bool FFXExposureMask::EnsureMaskTarget(FIntPoint Size)
{
    if (Size.X <= 0 || Size.Y <= 0)
    {
        return false;
    }

    if (MaskTarget && MaskTarget->SizeX == Size.X && MaskTarget->SizeY == Size.Y)
    {
        return true;
    }

    UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>();
    Target->RenderTargetFormat  = RTF_R8;
    Target->AddressX            = TA_Clamp;
    Target->AddressY            = TA_Clamp;
    Target->bAutoGenerateMips   = false;

    // Bot: White is "metered", so a frame reaching the histogram before the pass meters normally.
    Target->ClearColor = FLinearColor::White;

    Target->InitAutoFormat(Size.X, Size.Y);
    Target->UpdateResourceImmediate(true);

    MaskTarget.Reset(Target);
    return true;
}

void FFXExposureMask::SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView)
{
    if (InView.bIsSceneCapture || InView.bIsReflectionCapture)
    {
        return;
    }

    {
        FScopeLock ScopeLock(&Lock);
        if (!MirrorDepthRHI.IsValid())
        {
            return;
        }
    }

    if (!EnsureMaskTarget(InView.UnscaledViewRect.Size()))
    {
        return;
    }

    FTextureRHIRef TargetRHI;
    if (FTextureRenderTargetResource* Resource = MaskTarget->GameThread_GetRenderTargetResource())
    {
        TargetRHI = Resource->GetRenderTargetTexture();
        if (!TargetRHI.IsValid())
        {
            TargetRHI = Resource->TextureRHI;
        }
    }

    if (!TargetRHI.IsValid())
    {
        return;
    }

    {
        FScopeLock ScopeLock(&Lock);
        MaskTargetRHI = MoveTemp(TargetRHI);
    }

    // Bot: SetupView runs after EndFinalPostprocessSettings, so this is the resolved struct and
    // takes no override flag. Only the mask is written; exposure values stay as the scene set them.
    InView.FinalPostProcessSettings.AutoExposureMeterMask = MaskTarget.Get();
}

void FFXExposureMask::SubscribeToPostProcessingPass(
    EPostProcessingPass Pass, const FSceneView& View,
    FAfterPassCallbackDelegateArray& InOutPassCallbacks, bool bIsPassEnabled)
{
    // Bot: Not gated on bIsPassEnabled - AddAfterPass runs the callbacks whether or not motion blur
    // itself is enabled, and the mask is needed either way.
    if (Pass != EPostProcessingPass::MotionBlur) return;

    // Bot: Registering at all costs a full scene colour copy in AddAfterPassForSceneColorSlice, so
    // stay unsubscribed entirely while nothing is mirrored.
    {
        FScopeLock ScopeLock(&Lock);
        if (!MirrorDepthRHI.IsValid()) return;
    }

    InOutPassCallbacks.Add(FAfterPassCallbackDelegate::CreateRaw(
        this, &FFXExposureMask::WriteMask_RenderThread));
}

FScreenPassTexture FFXExposureMask::WriteMask_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& InView, const FPostProcessMaterialInputs& Inputs)
{
    FTextureRHIRef DepthRHI;
    FTextureRHIRef SurfaceRHI;
    FTextureRHIRef TargetRHI;
    FVector2f      Mapping;
    float          Scale = 0.0f;
    {
        FScopeLock ScopeLock(&Lock);
        DepthRHI   = MirrorDepthRHI;
        SurfaceRHI = SurfaceDepthRHI;
        TargetRHI = MaskTargetRHI;
        Mapping   = DepthMapping;
        Scale     = DistanceScale;
    }

    if (!DepthRHI.IsValid() || !TargetRHI.IsValid())
    {
        return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
    }

    const FSceneTextureUniformParameters* SceneTextures =
        Inputs.SceneTextures.SceneTextures ? Inputs.SceneTextures.SceneTextures->GetContents() : nullptr;

    FRDGTextureRef SceneDepth = SceneTextures ? SceneTextures->SceneDepthTexture : nullptr;
    if (!SceneDepth)
    {
        return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
    }

    FRDGTextureRef MaskTexture = RegisterExternalTexture(GraphBuilder, TargetRHI, TEXT("FFXExposureMask"));

    const FIntPoint Extent = MaskTexture->Desc.Extent;

    FFFXExposureMaskParameters* Parameters = GraphBuilder.AllocParameters<FFFXExposureMaskParameters>();
    Parameters->FFXMaskInvSize    = FVector2f(1.0f / Extent.X, 1.0f / Extent.Y);
    Parameters->FFXDepthMappingA  = Mapping.X;
    Parameters->FFXDepthMappingB  = Mapping.Y;
    Parameters->FFXDistanceScale  = Scale;
    Parameters->FFXMirrorDepth    = DepthRHI;

    // Bot: White is the far depth: no transparent surface anywhere.
    Parameters->FFXSurfaceDepth   = SurfaceRHI.IsValid() ? SurfaceRHI : GWhiteTexture->TextureRHI;
    Parameters->FFXSceneDepth     = SceneDepth;
    Parameters->View              = InView.ViewUniformBuffer;

    // Bot: Point sampled - a filtered depth across the coverage edge is not a depth of anything.
    Parameters->FFXMirrorDepthSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
    Parameters->RenderTargets[0] = FRenderTargetBinding(MaskTexture, ERenderTargetLoadAction::ENoAction);

    const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(InView.GetFeatureLevel());
    TShaderMapRef<FFFXExposureMaskPS> PixelShader(ShaderMap);

    FPixelShaderUtils::AddFullscreenPass(
        GraphBuilder, ShaderMap, RDG_EVENT_NAME("FFXExposureMask"),
        PixelShader, Parameters, FIntRect(0, 0, Extent.X, Extent.Y));

    return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
}
