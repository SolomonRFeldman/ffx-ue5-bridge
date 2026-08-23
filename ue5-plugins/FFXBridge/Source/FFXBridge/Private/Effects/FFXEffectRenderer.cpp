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
#include "PostProcess/PostProcessInputs.h"   // Bot: Renderer/Internal
#include "PostProcess/PostProcessMaterialInputs.h"
#include "ScreenPass.h"
#include "SystemTextures.h"
#include "CommonRenderResources.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "SceneCapture/FFXWorldTransform.h"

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

    void DrawEffectBatch(
        FRHICommandList& RHICmdList,
        const TShaderMapRef<FFFXEffectVS>& VertexShader, const TShaderMapRef<FFFXEffectPS>& PixelShader,
        FFFXEffectParameters& BatchParameters, const FFXEffectRenderer::FBatch& Batch)
    {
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

void FFXEffectRenderer::PrePostProcessPass_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessingInputs& Inputs)
{
    TakeLatestFrameData();

    if (!Inputs.SceneTextures) return;

    // Bot: FPostProcessingInputs carries the scene textures as a uniform buffer, not an FSceneTextures.
    const FSceneTextureUniformParameters* SceneTextures = Inputs.SceneTextures->GetContents();
    if (!SceneTextures) return;

    FRDGTextureRef SceneColour = SceneTextures->SceneColorTexture;
    FRDGTextureRef SceneDepth  = SceneTextures->SceneDepthTexture;
    if (!SceneColour || !SceneDepth) return;

    if (RenderThreadData.IsEmpty()) return;

    // Bot: Copied, not referenced: the pass body runs after every view extension has had its turn,
    // and another view swapping in the next frame's data would pull these out from under it.
    TArray<FBatch> Batches = RenderThreadData.Batches.FilterByPredicate(
        [](const FBatch& Batch) { return !Batch.bScreenSpace; });
    if (Batches.Num() == 0) return;

    TArray<FFFXEffectVertex> Vertices = RenderThreadData.Vertices;

    // Bot: Translated world, not absolute: this pass has no primitive, so an absolute world-to-clip
    // matrix carries the camera position in float32 and multiplies it against float32 positions.
    // That precision loss displaces vertices far enough to hang the GPU.
    const FVector3f PreViewTranslation = FVector3f(View.ViewMatrices.GetPreViewTranslation());
    const FMatrix44f WorldToClip = FMatrix44f(View.ViewMatrices.GetTranslatedWorldToClip());

    // Bot: One pass for every batch, not one each: only the render targets and the RDG-tracked depth
    // texture have to be declared up front and those are shared. A spell can reach 300 batches in a
    // frame, and an RDG pass apiece is graph overhead for nothing.
    FFFXEffectParameters* Parameters = GraphBuilder.AllocParameters<FFFXEffectParameters>();
    Parameters->FFXViewProjection       = WorldToClip;
    Parameters->FFXPreViewTranslation   = PreViewTranslation;
    Parameters->FFXSoftParticleScale    = 0.0f;
    Parameters->FFXSoftParticleContrast = 1.0f;
    Parameters->FFXSoftParticleEnabled  = 0.0f;
    Parameters->FFXDepthUnitScale       = RenderThreadData.DepthUnitScale;
    Parameters->FFXInvDeviceZToWorldZ   = FVector4f(View.InvDeviceZToWorldZTransform);
    Parameters->FFXEffectVariant        = 0;
    Parameters->FFXEffectTexture        = GWhiteTexture->TextureRHI;
    Parameters->FFXEffectSampler        = TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
    Parameters->FFXSceneDepth           = SceneDepth;
    Parameters->FFXApplyPreExposure     = 1.0f;
    Parameters->View                    = View.ViewUniformBuffer;

    // Bot: Only a backdrop layer writes depth; a frame of pure effects keeps read-only depth.
    const bool bWritesDepth = Batches.ContainsByPredicate(
        [](const FBatch& Batch) { return Batch.bBackdrop; });

    // Bot: Load, never clear: effects composite over what is already there.
    Parameters->RenderTargets[0] = FRenderTargetBinding(SceneColour, ERenderTargetLoadAction::ELoad);
    Parameters->RenderTargets.DepthStencil = FDepthStencilBinding(
        SceneDepth, ERenderTargetLoadAction::ELoad, ERenderTargetLoadAction::ELoad,
        bWritesDepth ? FExclusiveDepthStencil::DepthWrite_StencilNop
                     : FExclusiveDepthStencil::DepthRead_StencilNop);

    // Bot: UE's own projection as (M[2][2], M[3][2]), so deviceZ = x + y / viewDistance.
    const FMatrix44f BackdropProjection = FMatrix44f(View.ViewMatrices.GetViewToClip());
    const FVector2f  BackdropDeviceZ(BackdropProjection.M[2][2], BackdropProjection.M[3][2]);
    constexpr float BackdropDistanceScale = FFXWorldTransform::PositionScale < 0.0f
                                          ? -FFXWorldTransform::PositionScale
                                          :  FFXWorldTransform::PositionScale;

    const ERHIFeatureLevel::Type FeatureLevel = View.GetFeatureLevel();

    GraphBuilder.AddPass(
        RDG_EVENT_NAME("FFXEffects(%d batches, %d verts)", Batches.Num(), Vertices.Num()),
        Parameters,
        ERDGPassFlags::Raster,
        [Batches = MoveTemp(Batches), Vertices = MoveTemp(Vertices), Parameters, FeatureLevel,
         BackdropDeviceZ, BackdropDistanceScale, ViewUniformBuffer = View.ViewUniformBuffer]
        (FRHICommandList& RHICmdList)
        {
            FBufferRHIRef VertexBufferRHI =
                CreateBatchVertexBuffer(RHICmdList, TEXT("FFXEffectVertices"), Vertices);
            if (!VertexBufferRHI.IsValid()) return;

            TShaderMapRef<FFFXEffectVS> VertexShader(GetGlobalShaderMap(FeatureLevel));
            TShaderMapRef<FFFXEffectPS> PixelShader(GetGlobalShaderMap(FeatureLevel));

            TShaderMapRef<FFFXBackdropVS> BackdropVertexShader(GetGlobalShaderMap(FeatureLevel));
            TShaderMapRef<FFFXBackdropPS> BackdropPixelShader(GetGlobalShaderMap(FeatureLevel));

            FGraphicsPipelineStateInitializer Initializer = MakeBatchPipelineInitializer(RHICmdList);

            FFFXEffectParameters BatchParameters = *Parameters;

            FFFXBackdropParameters BackdropParameters{};
            BackdropParameters.FFXBackdropDeviceZ       = BackdropDeviceZ;
            BackdropParameters.FFXBackdropDistanceScale = BackdropDistanceScale;
            BackdropParameters.View                     = ViewUniformBuffer;
            BackdropParameters.FFXBackdropSampler =
                TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();

            FRHIBlendState* CurrentBlend = nullptr;
            int32 PipelineKind           = -1;

            // Bot: Capture order, which is FFX's own draw order - the only ordering these have.
            for (const FBatch& Batch : Batches)
            {
                if (Batch.VertexCount < 3) continue;

                // Bot: 0 effect, 1 backdrop, 2 shadow; a kind change changes depth state or shaders.
                const int32 BatchKind = Batch.bBackdrop ? 1 : Batch.bShadow ? 2 : 0;

                FRHIBlendState* Blend = FFXEffectBlendState(Batch.Blend);
                if (Blend != CurrentBlend || BatchKind != PipelineKind)
                {
                    Initializer.DepthStencilState = Batch.bBackdrop
                        ? TStaticDepthStencilState<true,  CF_DepthNearOrEqual>::GetRHI()
                        : TStaticDepthStencilState<false, CF_DepthNearOrEqual>::GetRHI();

                    const bool bClipSpace = Batch.bBackdrop || Batch.bShadow;

                    Initializer.BoundShaderState.VertexShaderRHI = bClipSpace
                        ? BackdropVertexShader.GetVertexShader() : VertexShader.GetVertexShader();
                    Initializer.BoundShaderState.PixelShaderRHI = bClipSpace
                        ? BackdropPixelShader.GetPixelShader() : PixelShader.GetPixelShader();

                    Initializer.BlendState = Blend;
                    SetGraphicsPipelineState(RHICmdList, Initializer, 0);

                    CurrentBlend = Blend;
                    PipelineKind = BatchKind;

                    // Bot: After the pipeline state, never before: SetStreamSource takes no stride, it
                    // reads one from the bound PSO's vertex declaration. Bound first, the stream
                    // gets whatever stride the previous pass left behind.
                    RHICmdList.SetStreamSource(0, VertexBufferRHI, 0);
                }

                if (Batch.bBackdrop || Batch.bShadow)
                {
                    BackdropParameters.FFXBackdropDepthMapping   = Batch.DepthMapping;
                    BackdropParameters.FFXBackdropAlphaThreshold = Batch.AlphaThreshold;
                    BackdropParameters.FFXBackdropIsShadow       = Batch.bShadow ? 1.0f : 0.0f;
                    BackdropParameters.FFXBackdropColour = FVector4f(
                        Batch.Colour.R, Batch.Colour.G, Batch.Colour.B, Batch.Colour.A);
                    BackdropParameters.FFXBackdropTexture =
                        Batch.Texture.IsValid() ? Batch.Texture : GWhiteTexture->TextureRHI;

                    SetShaderParameters(
                        RHICmdList, BackdropVertexShader, BackdropVertexShader.GetVertexShader(),
                        BackdropParameters);
                    SetShaderParameters(
                        RHICmdList, BackdropPixelShader, BackdropPixelShader.GetPixelShader(),
                        BackdropParameters);

                    RHICmdList.DrawPrimitive(Batch.FirstVertex, Batch.VertexCount / 3, 1);
                    continue;
                }

                DrawEffectBatch(RHICmdList, VertexShader, PixelShader, BatchParameters, Batch);
            }
        });
}

void FFXEffectRenderer::SubscribeToPostProcessingPass(
    EPostProcessingPass Pass, const FSceneView& View,
    FAfterPassCallbackDelegateArray& InOutPassCallbacks, bool bIsPassEnabled)
{
    if (Pass != EPostProcessingPass::Tonemap || !bIsPassEnabled) return;

    InOutPassCallbacks.Add(FAfterPassCallbackDelegate::CreateRaw(
        this, &FFXEffectRenderer::ComposeScreenSpace_RenderThread));
}

FScreenPassTexture FFXEffectRenderer::ComposeScreenSpace_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs)
{
    TakeLatestFrameData();

    TArray<FBatch> Batches = RenderThreadData.Batches.FilterByPredicate(
        [](const FBatch& Batch) { return Batch.bScreenSpace; });

    if (Batches.Num() == 0 || RenderThreadData.Vertices.Num() < 3)
    {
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

    const FMatrix44f ScreenToClip(
        FPlane4f(1.0f, 0.0f, 0.0f, 0.0f),
        FPlane4f(0.0f, 1.0f, 0.0f, 0.0f),
        FPlane4f(0.0f, 0.0f, 0.0f, 0.0f),
        FPlane4f(0.0f, 0.0f, 1.0f, 1.0f));

    FFFXEffectParameters* Parameters = GraphBuilder.AllocParameters<FFFXEffectParameters>();
    Parameters->FFXViewProjection       = ScreenToClip;
    Parameters->FFXPreViewTranslation   = FVector3f::ZeroVector;
    Parameters->FFXSoftParticleScale    = 0.0f;
    Parameters->FFXSoftParticleContrast = 1.0f;
    Parameters->FFXSoftParticleEnabled  = 0.0f;
    Parameters->FFXDepthUnitScale       = 0.0f;
    Parameters->FFXInvDeviceZToWorldZ   = FVector4f(View.InvDeviceZToWorldZTransform);
    Parameters->FFXEffectVariant        = 0;
    Parameters->FFXEffectTexture        = GWhiteTexture->TextureRHI;
    Parameters->FFXEffectSampler        = TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
    Parameters->FFXSceneDepth           = GSystemTextures.GetDepthDummy(GraphBuilder);
    Parameters->FFXApplyPreExposure     = 0.0f;
    Parameters->View                    = View.ViewUniformBuffer;
    Parameters->RenderTargets[0]        = FRenderTargetBinding(Output.Texture, Output.LoadAction);

    const ERHIFeatureLevel::Type FeatureLevel = View.GetFeatureLevel();
    const FIntRect TargetRect = Output.ViewRect;

    TArray<FFFXEffectVertex> Vertices = RenderThreadData.Vertices;

    GraphBuilder.AddPass(
        RDG_EVENT_NAME("FFXScreenSpaceEffects(%d batches)", Batches.Num()),
        Parameters,
        ERDGPassFlags::Raster,
        [Batches = MoveTemp(Batches), Vertices = MoveTemp(Vertices), Parameters, FeatureLevel, TargetRect]
        (FRHICommandList& RHICmdList)
        {
            FBufferRHIRef VertexBufferRHI =
                CreateBatchVertexBuffer(RHICmdList, TEXT("FFXScreenSpaceVertices"), Vertices);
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

                DrawEffectBatch(RHICmdList, VertexShader, PixelShader, BatchParameters, Batch);
            }
        });

    return MoveTemp(Output);
}
