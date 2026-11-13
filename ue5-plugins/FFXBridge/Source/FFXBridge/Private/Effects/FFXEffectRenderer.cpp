#include "Effects/FFXEffectRenderer.h"

#include "Effects/FFXEffectBlendState.g.h"
#include "FFXEffectShaders.h"
#include "PostProcess/FFXViewRectCopy.h"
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
            Elements.Add(FVertexElement(0, STRUCT_OFFSET(FFFXEffectVertex, FfxClip),  VET_Float3, 3, Stride));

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
        const FFXEffectRenderer::FBatch& Batch, FRHITexture* FrozenTexture)
    {
        BatchParameters.FFXSamplesPreviousFrame = Batch.bFrameCopy ? 1.0f : 0.0f;

        BatchParameters.FFXViewProjection     = Batch.bScreenSpace ? Spaces.ScreenToClip : Spaces.WorldToClip;
        BatchParameters.FFXPreViewTranslation = Batch.bScreenSpace ? FVector3f::ZeroVector
                                                                   : Spaces.PreViewTranslation;
        BatchParameters.FFXDepthTestEnabled   = Batch.bScreenSpace || Batch.bIgnoresDepth ? 0.0f : 1.0f;

        // Bot: An unresolved texture reads white, which the tint-only models want anyway.
        BatchParameters.FFXEffectVariant = static_cast<uint32>(Batch.Variant);
        FRHITexture* Artwork = Batch.Texture.IsValid()
                             ? Batch.Texture.GetReference()
                             : GWhiteTexture->TextureRHI.GetReference();
        BatchParameters.FFXEffectTexture = Batch.bFrozenFrame ? FrozenTexture : Artwork;

        // Bot: Artwork tiles; the snapshots are the screen, so a tap past their edge holds instead.
        BatchParameters.FFXEffectSampler = Batch.bFrozenFrame || Batch.bFrameCopy
            ? TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI()
            : TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();

        BatchParameters.FFXSoftParticleEnabled  = Batch.bSoftParticleEnabled ? 1.0f : 0.0f;
        BatchParameters.FFXSoftParticleScale    = Batch.SoftParticleScale;
        BatchParameters.FFXSoftParticleContrast = Batch.SoftParticleContrast;

        for (int32 Block = 0; Block < FFXEffectDraw::EffectConstantBlocks; ++Block)
        {
            BatchParameters.FFXEffectConstants[Block] = FVector4f(Batch.EffectConstants[Block]);
        }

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

    PreviousFrame.ForgetStale_RenderThread(View.Family->FrameNumber);

    const bool bHasEffects = !RenderThreadData.IsEmpty();

    if (!bHasEffects && !FrozenFrame.IsHeld() && !ScreenCover.IsActive())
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

    // Bot: FFX's order, and every step depends on the last: effects join the frame, the snapshot
    // catches them, the cover paints that frame out, and the transition breaks over what is left.
    TSharedPtr<TArray<FFFXEffectVertex>, ESPMode::ThreadSafe> Vertices;
    if (bHasEffects)
    {
        Vertices = MakeShared<TArray<FFFXEffectVertex>, ESPMode::ThreadSafe>(RenderThreadData.Vertices);

        const bool bAnyFrameCopy = RenderThreadData.Batches.ContainsByPredicate(
            [](const FBatch& Batch) { return Batch.bFrameCopy; });

        FRDGTextureRef PreviousFrameTexture = bAnyFrameCopy
            ? PreviousFrame.Resolve_RenderThread(GraphBuilder, View, Output.ViewRect.Size())
            : nullptr;

        const bool bAnySubtractTarget = RenderThreadData.Batches.ContainsByPredicate(
            [](const FBatch& Batch) { return Batch.Variant == EFFXEffectVariant::SubtractTarget; });

        FRDGTextureRef SceneBeforeEffectsTexture = bAnySubtractTarget
            ? FFXViewRectCopy::Copy(
                  GraphBuilder, FScreenPassTexture(Output.Texture, Output.ViewRect), TEXT("FFXSceneBeforeEffects"))
            : nullptr;

        DrawBatches_RenderThread(
            GraphBuilder, View, SceneDepth, Output, nullptr, PreviousFrameTexture, SceneBeforeEffectsTexture,
            RenderThreadData.Batches, Vertices);

        if (bAnyFrameCopy)
        {
            PreviousFrame.Keep_RenderThread(GraphBuilder, View, FScreenPassTexture(Output.Texture, Output.ViewRect));
        }
    }

    FRDGTextureRef FrozenTexture = FrozenFrame.Resolve_RenderThread(
        GraphBuilder, FScreenPassTexture(Output.Texture, Output.ViewRect));

    ScreenCover.Draw_RenderThread(GraphBuilder, View, Output);

    if (bHasEffects)
    {
        DrawBatches_RenderThread(
            GraphBuilder, View, SceneDepth, Output, FrozenFrame.GetRHITexture(), nullptr, nullptr,
            RenderThreadData.TransitionBatches, Vertices);
    }

    FScreenPassTexture Blended = CrossFade.Compose_RenderThread(
        GraphBuilder, View, FScreenPassTexture(Output.Texture, Output.ViewRect), FrozenTexture);

    if (Blended.Texture != Output.Texture && Inputs.OverrideOutput.IsValid())
    {
        AddDrawTexturePass(
            GraphBuilder, View, Blended,
            FScreenPassRenderTarget(Output.Texture, Output.ViewRect, ERenderTargetLoadAction::ENoAction));
        return MoveTemp(Output);
    }

    return Blended;
}

void FFXEffectRenderer::DrawBatches_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, FRDGTextureRef SceneDepth,
    const FScreenPassRenderTarget& Output, FRHITexture* FrozenTexture, FRDGTextureRef PreviousFrameTexture,
    FRDGTextureRef SceneBeforeEffectsTexture, const TArray<FBatch>& Batches, const TSharedPtr<TArray<FFFXEffectVertex>, ESPMode::ThreadSafe>& Vertices)
{
    if (Batches.IsEmpty() || !Vertices.IsValid()) return;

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
    Parameters->FFXPreviousFrame        = PreviousFrameTexture ? PreviousFrameTexture
                                                               : GSystemTextures.GetBlackDummy(GraphBuilder);
    Parameters->FFXSamplesPreviousFrame = 0.0f;
    Parameters->FFXSceneBeforeEffects     = SceneBeforeEffectsTexture ? SceneBeforeEffectsTexture
                                                                  : GSystemTextures.GetBlackDummy(GraphBuilder);
    Parameters->FFXSceneDepth           = SceneDepth;
    Parameters->View                    = View.ViewUniformBuffer;
    Parameters->RenderTargets[0]        = FRenderTargetBinding(Output.Texture, Output.LoadAction);

    const ERHIFeatureLevel::Type FeatureLevel = View.GetFeatureLevel();
    const bool bHasPreviousFrame = PreviousFrameTexture != nullptr;
    const bool bHasSceneBeforeEffects = SceneBeforeEffectsTexture != nullptr;

    GraphBuilder.AddPass(
        RDG_EVENT_NAME("FFXEffects(%d batches, %d verts)", Batches.Num(), Vertices->Num()),
        Parameters,
        ERDGPassFlags::Raster,
        [Batches, Vertices, Parameters, Spaces, FeatureLevel, TargetRect, FrozenTexture, bHasPreviousFrame,
         bHasSceneBeforeEffects]
        (FRHICommandList& RHICmdList)
        {
            FBufferRHIRef VertexBufferRHI =
                CreateBatchVertexBuffer(RHICmdList, TEXT("FFXEffectVertices"), *Vertices);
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
                if (Batch.bFrozenFrame && !FrozenTexture) continue;
                if (Batch.bFrameCopy && !bHasPreviousFrame) continue;
                if (Batch.Variant == EFFXEffectVariant::SubtractTarget && !bHasSceneBeforeEffects) continue;

                FRHIBlendState* Blend = FFXEffectBlendState(Batch.Blend);
                if (Blend != CurrentBlend)
                {
                    Initializer.BlendState = Blend;
                    SetGraphicsPipelineState(RHICmdList, Initializer, 0);
                    CurrentBlend = Blend;

                    RHICmdList.SetStreamSource(0, VertexBufferRHI, 0);
                }

                DrawEffectBatch(
                    RHICmdList, VertexShader, PixelShader, BatchParameters, Spaces, Batch, FrozenTexture);
            }
        });
}
