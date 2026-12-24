#include "Compositor/FFXSceneRestore.h"

#include "GlobalShader.h"
#include "GlobalRenderResources.h"
#include "HAL/IConsoleManager.h"
#include "PixelShaderUtils.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "SceneTexturesConfig.h"
#include "SceneView.h"
#include "SystemTextures.h"
#include "TextureResource.h"

#include <utility>

namespace
{
    FRDGTextureRef CreateTarget(FRDGBuilder& GraphBuilder, FIntPoint Size, EPixelFormat Format, const TCHAR* Name)
    {
        return GraphBuilder.CreateTexture(
            FRDGTextureDesc::Create2D(Size, Format, FClearValueBinding::Black, TexCreate_RenderTargetable | TexCreate_ShaderResource), Name);
    }

    FVector2f InverseOf(FIntPoint Size)
    {
        return FVector2f(1.0f / FMath::Max(Size.X, 1), 1.0f / FMath::Max(Size.Y, 1));
    }

    // Bot: DiaphragmDOF::IsEnabled's conditions, which the renderer keeps private.
    bool HasDepthOfField(const FSceneView& View)
    {
        static const auto Quality = IConsoleManager::Get().FindTConsoleVariableDataInt(TEXT("r.DepthOfFieldQuality"));
        const FFinalPostProcessSettings& Settings = View.FinalPostProcessSettings;
        return View.Family->EngineShowFlags.DepthOfField && Quality && Quality->GetValueOnRenderThread() > 0
            && Settings.DepthOfFieldEnabled
            && (Settings.DepthOfFieldFocalDistance > 0.0f || Settings.DepthOfFieldDepthBlurRadius > 0.0f);
    }
}

FRHITexture* FFXSceneRestore::TextureOf(EFFXSceneTexture Kind) const
{
    FRHITexture* Texture = Scene.Textures[static_cast<int32>(Kind)];
    return Texture ? Texture : GBlackTexture->TextureRHI.GetReference();
}

// Bot: A frame with no transparent draws has only its opaque depth.
FRHITexture* FFXSceneRestore::DrawnDepth() const
{
    return TextureOf(Scene.HasTransparent() ? EFFXSceneTexture::DrawnDepth : EFFXSceneTexture::Depth);
}

FVector3f FFXSceneRestore::DepthMappingParameter() const
{
    return FVector3f(DepthMapping.X, DepthMapping.Y, FMath::Abs(FFXWorldTransform::PositionScale));
}

FFFXMirroredSceneParameters FFXSceneRestore::MirroredSceneParameters(const FSceneView& View) const
{
    FFFXMirroredSceneParameters Parameters;
    Parameters.FFXColour = TextureOf(EFFXSceneTexture::Colour);
    Parameters.FFXDepth  = TextureOf(EFFXSceneTexture::Depth);
    Parameters.FFXTransparentDepth = TextureOf(Scene.HasTransparent() ? EFFXSceneTexture::TransparentDepth : EFFXSceneTexture::Depth);
    Parameters.FFXWaterOverWhite = TextureOf(EFFXSceneTexture::WaterOverWhite);
    Parameters.FFXDrawnDepth     = DrawnDepth();
    Parameters.FFXSampler      = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
    Parameters.FFXDepthMapping = DepthMappingParameter();

    Parameters.DisplayInverse        = InverseInputs.Inverse->GetTextureRHI();
    Parameters.DisplayInverseSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
    Parameters.VignetteIntensity     = InverseInputs.VignetteIntensity;
    Parameters.VignetteCentre        = InverseInputs.VignetteCentre;
    Parameters.VignetteColour        = FVector3f(InverseInputs.VignetteColour);
    Parameters.SceneColourTint       = FVector3f(InverseInputs.SceneColourTint);
    Parameters.EyeAdaptation         = Exposure;
    Parameters.View                  = View.ViewUniformBuffer;
    return Parameters;
}

void FFXSceneRestore::BeginFrame(
    const FFXMirroredScene& InScene, const FVector2f& InDepthMapping, const FFXDisplayInverseInputs& InInverseInputs)
{
    Scene = InScene;
    DepthMapping = InDepthMapping;
    InverseInputs = InInverseInputs;
}

bool FFXSceneRestore::CanRestore() const
{
    return Scene.HasOpaque() && !DepthMapping.IsZero() && InverseInputs.Inverse && InverseInputs.Inverse->GetTextureRHI();
}

void FFXSceneRestore::AfterBasePass(FRDGBuilder& GraphBuilder, const FSceneView& View)
{
    Exposure = nullptr;
    Shown = nullptr;
    Depth = nullptr;
    // Bot: FFX's picture is sharp, so restoring it would undo UE5's depth of field.
    if (!CanRestore() || HasDepthOfField(View) || !View.HasValidEyeAdaptationBuffer()) return;

    Exposure = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(View.GetEyeAdaptationBuffer()));
}

void FFXSceneRestore::BeforeUpscale(FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs)
{
    if (!Exposure || !Inputs.SceneTextures.SceneTextures) return;

    const FScreenPassTexture SceneColour = FScreenPassTexture::CopyFromSlice(
        GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
    const FScreenPassTexture Separate = FScreenPassTexture::CopyFromSlice(
        GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SeparateTranslucency));

    const FIntPoint Size = SceneColour.ViewRect.Size();
    Shown = CreateTarget(GraphBuilder, Size, PF_FloatRGBA, TEXT("FFXSceneRestore.Shown"));

    FFFXFindShownParameters* Parameters = GraphBuilder.AllocParameters<FFFXFindShownParameters>();
    Parameters->Mirrored                    = MirroredSceneParameters(View);
    Parameters->SceneDepth                  = Inputs.SceneTextures.SceneTextures->GetContents()->SceneDepthTexture;
    Parameters->SceneColour                 = SceneColour.Texture;
    Parameters->SeparateTranslucencySampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
    Parameters->SeparateTranslucencyUvScaleBias = FVector4f(1.0f, 1.0f, 0.0f, 0.0f);
    if (Separate.IsValid())
    {
        const FVector2f Extent(Separate.Texture->Desc.Extent);
        const FVector2f RectSize(Separate.ViewRect.Size());
        const FVector2f RectMin(Separate.ViewRect.Min);
        Parameters->SeparateTranslucency = Separate.Texture;
        Parameters->SeparateTranslucencyUvScaleBias = FVector4f(
            RectSize.X / Extent.X, RectSize.Y / Extent.Y, RectMin.X / Extent.X, RectMin.Y / Extent.Y);
    }
    else
    {
        Parameters->SeparateTranslucency = GSystemTextures.GetBlackAlphaOneDummy(GraphBuilder);
    }
    Parameters->RenderTargets[0] = FRenderTargetBinding(Shown, ERenderTargetLoadAction::ENoAction);

    FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
    FPixelShaderUtils::AddFullscreenPass(
        GraphBuilder, ShaderMap, RDG_EVENT_NAME("FFXSceneRestore.FindShown"), TShaderMapRef<FFFXFindShownPS>(ShaderMap),
        Parameters, FIntRect(FIntPoint::ZeroValue, Size));
}

FScreenPassTexture FFXSceneRestore::AfterUpscale(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs, bool bWithDepth)
{
    if (!Shown || Inputs.OverrideOutput.IsValid()) return FScreenPassTexture();

    const FScreenPassTexture Upscaled = FScreenPassTexture::CopyFromSlice(
        GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
    const FIntPoint Size = Upscaled.ViewRect.Size();
    const FIntRect Rect(FIntPoint::ZeroValue, Size);
    FRDGTextureRef Restored = CreateTarget(GraphBuilder, Size, PF_FloatRGBA, TEXT("FFXSceneRestore.Scene"));

    FFFXSceneRestoreParameters* Parameters = GraphBuilder.AllocParameters<FFFXSceneRestoreParameters>();
    Parameters->Mirrored        = MirroredSceneParameters(View);
    Parameters->SceneDepth      = Inputs.SceneTextures.SceneTextures->GetContents()->SceneDepthTexture;
    Parameters->Upscaled        = Upscaled.Texture;
    Parameters->Shown           = Shown;
    Parameters->UpscaledRectMin = Upscaled.ViewRect.Min;
    Parameters->OutputInvSize   = InverseOf(Size);
    Parameters->RenderTargets[0] = FRenderTargetBinding(Restored, ERenderTargetLoadAction::ENoAction);
    if (bWithDepth)
    {
        Depth = CreateTarget(GraphBuilder, Size, PF_R32_FLOAT, TEXT("FFXSceneRestore.Depth"));
        Parameters->RenderTargets[1] = FRenderTargetBinding(Depth, ERenderTargetLoadAction::ENoAction);
    }

    FFFXSceneRestorePS::FPermutationDomain Permutation;
    Permutation.Set<FFFXSceneRestorePS::FWritesDepth>(bWithDepth);
    FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
    FPixelShaderUtils::AddFullscreenPass(
        GraphBuilder, ShaderMap, RDG_EVENT_NAME("FFXSceneRestore.Restore"), TShaderMapRef<FFFXSceneRestorePS>(ShaderMap, Permutation),
        Parameters, Rect);

    Shown = nullptr;
    return FScreenPassTexture(Restored, Rect);
}

FRDGTextureRef FFXSceneRestore::TakeDepth(
    FRDGBuilder& GraphBuilder, const FSceneView& View, FRDGTextureRef SceneDepth, const FScreenPassRenderTarget& Output,
    bool bFromFFXCamera)
{
    if (Depth) return std::exchange(Depth, nullptr);

    const FIntPoint Size = Output.ViewRect.Size();
    FRDGTextureRef Resolved = CreateTarget(GraphBuilder, Size, PF_R32_FLOAT, TEXT("FFXSceneRestore.Depth"));

    // Bot: White is FFX's far depth, where it drew nothing.
    const bool bMirrored = bFromFFXCamera && Scene.HasOpaque() && !DepthMapping.IsZero();
    FFFXResolveDepthParameters* Parameters = GraphBuilder.AllocParameters<FFFXResolveDepthParameters>();
    Parameters->View             = View.ViewUniformBuffer;
    Parameters->SceneDepth       = SceneDepth;
    Parameters->FFXDrawnDepth    = bMirrored ? DrawnDepth() : GWhiteTexture->TextureRHI.GetReference();
    Parameters->FFXDepthMapping  = DepthMappingParameter();
    Parameters->OutputInvSize    = InverseOf(Size);
    Parameters->RenderTargets[0] = FRenderTargetBinding(Resolved, ERenderTargetLoadAction::ENoAction);

    FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
    FPixelShaderUtils::AddFullscreenPass(
        GraphBuilder, ShaderMap, RDG_EVENT_NAME("FFXSceneRestore.ResolveDepth"), TShaderMapRef<FFFXResolveDepthPS>(ShaderMap),
        Parameters, FIntRect(FIntPoint::ZeroValue, Size));
    return Resolved;
}
