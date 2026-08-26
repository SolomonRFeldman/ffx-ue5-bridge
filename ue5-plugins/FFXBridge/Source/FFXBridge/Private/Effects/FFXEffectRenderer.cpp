#include "Effects/FFXEffectRenderer.h"

#include "Effects/FFXEffectBlendState.g.h"
#include "FFXEffectShaders.h"
#include "GlobalShader.h"
#include "PipelineStateCache.h"
#include "RHIStaticStates.h"
#include "RHIResources.h"
#include "RHIResourceUtils.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneTexturesConfig.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "ScreenPass.h"
#include "SystemTextures.h"
#include "CommonRenderResources.h"
#include "DataDrivenShaderPlatformInfo.h"

namespace
{
    class FFFXEffectVertexDeclaration : public FRenderResource
    {
    public:
        FVertexDeclarationRHIRef VertexDeclarationRHI;

        virtual void InitRHI(FRHICommandListBase& RHICmdList) override
        {
            FVertexDeclarationElementList Elements;
            const uint16 Stride = sizeof(FFFXEffectVertex);

            Elements.Add(FVertexElement(0, STRUCT_OFFSET(FFFXEffectVertex, Position), VET_Float3, 0, Stride));
            Elements.Add(FVertexElement(0, STRUCT_OFFSET(FFFXEffectVertex, Uv),       VET_Float2, 1, Stride));
            Elements.Add(FVertexElement(0, STRUCT_OFFSET(FFFXEffectVertex, Tint),     VET_Float4, 2, Stride));

            VertexDeclarationRHI = PipelineStateCache::GetOrCreateVertexDeclaration(Elements);
        }

        virtual void ReleaseRHI() override { VertexDeclarationRHI.SafeRelease(); }
    };

    TGlobalResource<FFFXEffectVertexDeclaration> GFFXEffectVertexDeclaration;

    // Bot: Created, bound and drawn in one scope. A volatile buffer is a per-frame ring allocation,
    // so filling one at pass-setup and drawing it later leaves a window where the allocation is
    // reused and the draw reads whatever took its place.
    FBufferRHIRef CreateBatchVertexBuffer(
        FRHICommandList& RHICmdList, const TCHAR* Name, const TArray<FFFXEffectVertex>& Vertices)
    {
        return UE::RHIResourceUtils::CreateVertexBufferFromArray(
            RHICmdList, Name, EBufferUsageFlags::Volatile, MakeConstArrayView(Vertices));
    }

    // Bot: Culling off, matching FFX's CULL_NONE; depth state and shaders are per batch.
    FGraphicsPipelineStateInitializer MakeBatchPipelineInitializer(FRHICommandList& RHICmdList)
    {
        FGraphicsPipelineStateInitializer Initializer;
        RHICmdList.ApplyCachedRenderTargets(Initializer);

        Initializer.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
        Initializer.PrimitiveType   = PT_TriangleList;
        Initializer.BoundShaderState.VertexDeclarationRHI = GFFXEffectVertexDeclaration.VertexDeclarationRHI;

        return Initializer;
    }

    struct FFFXEffectSpaces
    {
        FMatrix44f WorldToClip;
        FMatrix44f ScreenToClip;
        FVector3f  PreViewTranslation;
    };

    void DrawEffectBatch(
        FRHICommandList& RHICmdList,
        const TShaderMapRef<FFFXEffectVS>& VertexShader, const TShaderMapRef<FFFXEffectPS>& PixelShader,
        FFFXEffectParameters& BatchParameters, const FFFXEffectSpaces& Spaces,
        const FFXEffectRenderer::FBatch& Batch)
    {
        BatchParameters.FFXViewProjection     = Batch.bScreenSpace ? Spaces.ScreenToClip : Spaces.WorldToClip;
        BatchParameters.FFXPreViewTranslation = Batch.bScreenSpace ? FVector3f::ZeroVector
                                                                   : Spaces.PreViewTranslation;
        BatchParameters.FFXDepthTestEnabled   = Batch.bScreenSpace ? 0.0f : 1.0f;

        // Bot: An unresolved texture reads white, which the tint-only models want anyway.
        BatchParameters.FFXEffectVariant = static_cast<uint32>(Batch.Variant);
        BatchParameters.FFXEffectTexture = Batch.Texture.IsValid() ? Batch.Texture : GWhiteTexture->TextureRHI;

        BatchParameters.FFXSoftParticleEnabled  = Batch.bSoftParticleEnabled ? 1.0f : 0.0f;
        BatchParameters.FFXSoftParticleScale    = Batch.SoftParticleScale;
        BatchParameters.FFXSoftParticleContrast = Batch.SoftParticleContrast;

        SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), BatchParameters);
        SetShaderParameters(RHICmdList, PixelShader, PixelShader.GetPixelShader(), BatchParameters);

        // Bot: BaseVertexIndex counts vertices, not primitives - dividing it by 3 makes every batch
        // after the first read a third of the way into the wrong place.
        RHICmdList.DrawPrimitive(Batch.FirstVertex, Batch.VertexCount / 3, 1);
    }
}

FFXEffectRenderer::FFXEffectRenderer(const FAutoRegister& AutoRegister)
    : FSceneViewExtensionBase(AutoRegister)
{
}

void FFXEffectRenderer::SetFrameData(FFrameData&& InFrameData)
{
    FScopeLock Lock(&DataLock);
    GameThreadData = MoveTemp(InFrameData);
    bHasNewData = true;
}

void FFXEffectRenderer::TakeLatestFrameData()
{
    FScopeLock Lock(&DataLock);
    if (bHasNewData)
    {
        RenderThreadData = MoveTemp(GameThreadData);
        bHasNewData = false;
    }
}

void FFXEffectRenderer::SubscribeToPostProcessingPass(
    EPostProcessingPass Pass, const FSceneView& View,
    FAfterPassCallbackDelegateArray& InOutPassCallbacks, bool bIsPassEnabled)
{
    if (Pass != EPostProcessingPass::Tonemap || !bIsPassEnabled) return;

    InOutPassCallbacks.Add(FAfterPassCallbackDelegate::CreateRaw(
        this, &FFXEffectRenderer::Compose_RenderThread));
}

FScreenPassTexture FFXEffectRenderer::Compose_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs)
{
    TakeLatestFrameData();

    const bool bHasEffects = !RenderThreadData.IsEmpty();

    if (!bHasEffects && !CrossFade.IsActive())
    {
        return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
    }

    const FSceneTextureUniformParameters* SceneTextures =
        Inputs.SceneTextures.SceneTextures ? Inputs.SceneTextures.SceneTextures->GetContents() : nullptr;

    FRDGTextureRef SceneDepth = SceneTextures ? SceneTextures->SceneDepthTexture : nullptr;
    if (bHasEffects && !SceneDepth)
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

    if (bHasEffects)
    {
        DrawEffects_RenderThread(GraphBuilder, View, SceneDepth, Output);
    }

    FScreenPassTexture Blended = CrossFade.Compose_RenderThread(
        GraphBuilder, View, FScreenPassTexture(Output.Texture, Output.ViewRect));
    if (Blended.Texture != Output.Texture && Inputs.OverrideOutput.IsValid())
    {
        AddDrawTexturePass(
            GraphBuilder, View, Blended,
            FScreenPassRenderTarget(Output.Texture, Output.ViewRect, ERenderTargetLoadAction::ENoAction));
        return MoveTemp(Output);
    }

    return Blended;
}

void FFXEffectRenderer::DrawEffects_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, FRDGTextureRef SceneDepth,
    const FScreenPassRenderTarget& Output)
{
    const FIntRect TargetRect = Output.ViewRect;

    FFFXEffectSpaces Spaces;
    Spaces.WorldToClip = FMatrix44f(
        View.ViewMatrices.GetTranslatedViewMatrix() * View.ViewMatrices.GetViewToClipNoAA());
    Spaces.ScreenToClip = FMatrix44f(
        FPlane4f(1.0f, 0.0f, 0.0f, 0.0f),
        FPlane4f(0.0f, 1.0f, 0.0f, 0.0f),
        FPlane4f(0.0f, 0.0f, 0.0f, 0.0f),
        FPlane4f(0.0f, 0.0f, 1.0f, 1.0f));
    Spaces.PreViewTranslation = FVector3f(View.ViewMatrices.GetPreViewTranslation());

    FFFXEffectParameters* Parameters = GraphBuilder.AllocParameters<FFFXEffectParameters>();
    Parameters->FFXViewProjection       = Spaces.ScreenToClip;
    Parameters->FFXPreViewTranslation   = FVector3f::ZeroVector;
    Parameters->FFXSoftParticleScale    = 0.0f;
    Parameters->FFXSoftParticleContrast = 1.0f;
    Parameters->FFXSoftParticleEnabled  = 0.0f;
    Parameters->FFXDepthUnitScale       = RenderThreadData.DepthUnitScale;
    Parameters->FFXInvDeviceZToWorldZ   = FVector4f(View.InvDeviceZToWorldZTransform);
    Parameters->FFXDepthTestEnabled     = 0.0f;
    Parameters->FFXTargetRectMinAndInvSize = FVector4f(
        static_cast<float>(TargetRect.Min.X), static_cast<float>(TargetRect.Min.Y),
        1.0f / FMath::Max(TargetRect.Width(), 1), 1.0f / FMath::Max(TargetRect.Height(), 1));
    Parameters->FFXEffectVariant        = 0;
    Parameters->FFXEffectTexture        = GWhiteTexture->TextureRHI;
    Parameters->FFXEffectSampler        = TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
    Parameters->FFXSceneDepth           = SceneDepth;
    Parameters->View                    = View.ViewUniformBuffer;
    Parameters->RenderTargets[0]        = FRenderTargetBinding(Output.Texture, Output.LoadAction);

    const ERHIFeatureLevel::Type FeatureLevel = View.GetFeatureLevel();

    TArray<FBatch> Batches  = RenderThreadData.Batches;
    TArray<FFFXEffectVertex> Vertices = RenderThreadData.Vertices;

    GraphBuilder.AddPass(
        RDG_EVENT_NAME("FFXEffects(%d batches, %d verts)", Batches.Num(), Vertices.Num()),
        Parameters,
        ERDGPassFlags::Raster,
        [Batches = MoveTemp(Batches), Vertices = MoveTemp(Vertices), Parameters, Spaces, FeatureLevel, TargetRect]
        (FRHICommandList& RHICmdList)
        {
            FBufferRHIRef VertexBufferRHI =
                CreateBatchVertexBuffer(RHICmdList, TEXT("FFXEffectVertices"), Vertices);
            if (!VertexBufferRHI.IsValid()) return;

            RHICmdList.SetViewport(
                TargetRect.Min.X, TargetRect.Min.Y, 0.0f, TargetRect.Max.X, TargetRect.Max.Y, 1.0f);

            TShaderMapRef<FFFXEffectVS> VertexShader(GetGlobalShaderMap(FeatureLevel));
            TShaderMapRef<FFFXEffectPS> PixelShader(GetGlobalShaderMap(FeatureLevel));

            FGraphicsPipelineStateInitializer Initializer = MakeBatchPipelineInitializer(RHICmdList);

            Initializer.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
            Initializer.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
            Initializer.BoundShaderState.PixelShaderRHI  = PixelShader.GetPixelShader();

            FFFXEffectParameters BatchParameters = *Parameters;
            FRHIBlendState* CurrentBlend = nullptr;

            for (const FBatch& Batch : Batches)
            {
                if (Batch.VertexCount < 3) continue;

                FRHIBlendState* Blend = FFXEffectBlendState(Batch.Blend);
                if (Blend != CurrentBlend)
                {
                    Initializer.BlendState = Blend;
                    SetGraphicsPipelineState(RHICmdList, Initializer, 0);
                    CurrentBlend = Blend;

                    RHICmdList.SetStreamSource(0, VertexBufferRHI, 0);
                }

                DrawEffectBatch(RHICmdList, VertexShader, PixelShader, BatchParameters, Spaces, Batch);
            }
        });
}
