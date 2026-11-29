#include "Effects/FFXEffectRenderer.h"

#include "Effects/FFXEffectBlendState.g.h"
#include "FFXEffectShaders.h"
#include "Compositor/FFXViewRectCopy.h"
#include "GlobalShader.h"
#include "PipelineStateCache.h"
#include "RHIStaticStates.h"
#include "RHIResources.h"
#include "RHIResourceUtils.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneTexturesConfig.h"
#include "SceneView.h"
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

    // Bot: A layer kind's batches are in FFX's draw order, so each run's are contiguous.
    TConstArrayView<FFXEffectRenderer::FBatch> BatchesOfRun(const TArray<FFXEffectRenderer::FBatch>& Batches, uint8 Run)
    {
        const int32 First = Batches.IndexOfByPredicate([Run](const FFXEffectRenderer::FBatch& Batch) { return Batch.LayerRun == Run; });
        if (First == INDEX_NONE) return {};

        int32 End = First;
        while (End < Batches.Num() && Batches[End].LayerRun == Run) ++End;
        return MakeConstArrayView(Batches).Slice(First, End - First);
    }

    bool HasSceneLayerOfRun(const FFXFrameComposition& Composition, uint8 Run)
    {
        return Composition.Layers.ContainsByPredicate([Run](const FFXComposedLayer& Layer)
        {
            return Layer.Kind == EFFXFrameLayerKind::Scene && Layer.Run == Run;
        });
    }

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
        BatchParameters.FFXSamplesHeldFrame = Batch.bFrozenFrame ? 2.0f : Batch.SamplesHeldFrame() ? 1.0f : 0.0f;

        BatchParameters.FFXViewProjection     = Batch.bScreenSpace ? Spaces.ScreenToClip : Spaces.WorldToClip;
        BatchParameters.FFXPreViewTranslation = Batch.bScreenSpace ? FVector3f::ZeroVector
                                                                   : Spaces.PreViewTranslation;
        BatchParameters.FFXDepthTestEnabled   = Batch.bScreenSpace || Batch.bIgnoresDepth ? 0.0f : 1.0f;

        // Bot: An unresolved texture reads white, which the tint-only models want anyway.
        BatchParameters.FFXEffectVariant = static_cast<uint32>(Batch.Variant);
        FRHITexture* Artwork = Batch.Texture.IsValid()
                             ? Batch.Texture.GetReference()
                             : GWhiteTexture->TextureRHI.GetReference();
        BatchParameters.FFXEffectTexture = Artwork;

        // Bot: Artwork tiles; held frames are the screen, so a tap past their edge holds instead.
        BatchParameters.FFXEffectSampler = Batch.SampledHeldFrame() != EFFXHeldFrame::None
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

void FFXEffectRenderer::SetFrame(FFrameData&& Frame)
{
    Vertices.Reset();
    if (!Frame.IsEmpty()) Vertices = MakeShared<TArray<FFFXEffectVertex>, ESPMode::ThreadSafe>(MoveTemp(Frame.Vertices));
    Data = MoveTemp(Frame);
}

void FFXEffectRenderer::DrawOverWorld(FRDGBuilder& GraphBuilder, const FTarget& Target)
{
    if (!HasEffects()) return;

    for (const TArray<FBatch>* Layer : { &Data.Batches, &Data.TransparentPassBatches })
    {
        DrawBatches(GraphBuilder, Target, nullptr, CopySceneBeforeEffects(GraphBuilder, Target.Output, *Layer), *Layer);
    }
}

void FFXEffectRenderer::DrawUnlayered(
    FRDGBuilder& GraphBuilder, const FTarget& Target, const FFXFrameComposition& Composition, FReadHeldFrame ReadHeld)
{
    if (!HasEffects()) return;

    const TArray<FBatch> Unlayered = Data.Batches.FilterByPredicate(
        [&Composition](const FBatch& Batch) { return !HasSceneLayerOfRun(Composition, Batch.LayerRun); });
    DrawLayerBatches(GraphBuilder, Target, Unlayered, ReadHeld);
}

void FFXEffectRenderer::DrawLayer(
    FRDGBuilder& GraphBuilder, const FTarget& Target, const FFXComposedLayer& Layer, FReadHeldFrame ReadHeld)
{
    if (!HasEffects()) return;

    switch (Layer.Kind)
    {
    case EFFXFrameLayerKind::Scene:
        DrawLayerBatches(GraphBuilder, Target, BatchesOfRun(Data.Batches, Layer.Run), ReadHeld);
        break;
    case EFFXFrameLayerKind::Transparent:
        DrawLayerBatches(GraphBuilder, Target, BatchesOfRun(Data.TransparentPassBatches, Layer.Run), ReadHeld);
        break;
    case EFFXFrameLayerKind::Distortion:
        DrawLayerBatches(GraphBuilder, Target, BatchesOfRun(Data.DistortionBatches, Layer.Run), ReadHeld);
        break;
    case EFFXFrameLayerKind::Transition:
        DrawLayerBatches(GraphBuilder, Target, Data.TransitionBatches, ReadHeld);
        break;
    default:
        break;
    }
}

FRDGTextureRef FFXEffectRenderer::CopySceneBeforeEffects(
    FRDGBuilder& GraphBuilder, const FScreenPassRenderTarget& Output, TConstArrayView<FBatch> Batches)
{
    const bool bAnySubtractTarget = Batches.ContainsByPredicate(
        [](const FBatch& Batch) { return Batch.Variant == EFFXEffectVariant::SubtractTarget; });

    return bAnySubtractTarget
        ? FFXViewRectCopy::Copy(GraphBuilder, FScreenPassTexture(Output.Texture, Output.ViewRect), TEXT("FFXSceneBeforeEffects"))
        : nullptr;
}

void FFXEffectRenderer::DrawLayerBatches(
    FRDGBuilder& GraphBuilder, const FTarget& Target, TConstArrayView<FBatch> Batches, FReadHeldFrame ReadHeld)
{
    if (Batches.IsEmpty()) return;

    FRDGTextureRef SceneBeforeEffects = CopySceneBeforeEffects(GraphBuilder, Target.Output, Batches);

    int32 RunStart = 0;
    while (RunStart < Batches.Num())
    {
        EFFXHeldFrame Source = EFFXHeldFrame::None;
        int32 RunEnd = RunStart;
        for (; RunEnd < Batches.Num(); ++RunEnd)
        {
            const EFFXHeldFrame Samples = Batches[RunEnd].SampledHeldFrame();
            if (Samples == EFFXHeldFrame::None) continue;
            if (Source != EFFXHeldFrame::None && Samples != Source) break;
            Source = Samples;
        }

        FRDGTextureRef Held = Source != EFFXHeldFrame::None ? ReadHeld(Source) : nullptr;
        if (Source != EFFXHeldFrame::None && !Held)
        {
            static int32 Unheld = 0;
            if (Unheld++ % 300 == 0)
            {
                UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [effects] batches sampling held frame %d, which UE5 never held, skipped (%d so far)"),
                    static_cast<int32>(Source), Unheld);
            }
        }

        DrawBatches(GraphBuilder, Target, Held, SceneBeforeEffects, Batches.Slice(RunStart, RunEnd - RunStart));
        RunStart = RunEnd;
    }
}

void FFXEffectRenderer::DrawBatches(
    FRDGBuilder& GraphBuilder, const FTarget& Target, FRDGTextureRef HeldFrame, FRDGTextureRef SceneBeforeEffects,
    TConstArrayView<FBatch> Batches)
{
    if (Batches.IsEmpty()) return;

    const FSceneView& View = Target.View;
    const FIntRect TargetRect = Target.Output.ViewRect;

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
    Parameters->FFXDepthUnitScale       = Data.DepthUnitScale;
    Parameters->FFXInvDeviceZToWorldZ   = FVector4f(View.InvDeviceZToWorldZTransform);
    Parameters->FFXDepthTestEnabled     = 0.0f;
    Parameters->FFXTargetRectMinAndInvSize = FVector4f(
        static_cast<float>(TargetRect.Min.X), static_cast<float>(TargetRect.Min.Y),
        1.0f / FMath::Max(TargetRect.Width(), 1), 1.0f / FMath::Max(TargetRect.Height(), 1));
    Parameters->FFXEffectVariant        = 0;
    Parameters->FFXEffectTexture        = GWhiteTexture->TextureRHI;
    Parameters->FFXEffectSampler        = TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
    Parameters->FFXHeldFrame            = HeldFrame ? HeldFrame : GSystemTextures.GetBlackDummy(GraphBuilder);
    Parameters->FFXSamplesHeldFrame     = 0.0f;
    Parameters->FFXSceneBeforeEffects   = SceneBeforeEffects ? SceneBeforeEffects : GSystemTextures.GetBlackDummy(GraphBuilder);
    Parameters->FFXSceneDepth           = Target.SceneDepth;
    Parameters->View                    = View.ViewUniformBuffer;
    Parameters->RenderTargets[0]        = FRenderTargetBinding(Target.Output.Texture, Target.Output.LoadAction);

    const ERHIFeatureLevel::Type FeatureLevel = View.GetFeatureLevel();
    const bool bHasHeldFrame = HeldFrame != nullptr;
    const bool bHasSceneBeforeEffects = SceneBeforeEffects != nullptr;

    GraphBuilder.AddPass(
        RDG_EVENT_NAME("FFXEffects(%d batches, %d verts)", Batches.Num(), Vertices->Num()),
        Parameters,
        ERDGPassFlags::Raster,
        [Batches = TArray<FBatch>(Batches), Vertices = Vertices, Parameters, Spaces, FeatureLevel, TargetRect, bHasHeldFrame,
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
                if (Batch.SampledHeldFrame() != EFFXHeldFrame::None && !bHasHeldFrame) continue;
                if (Batch.Variant == EFFXEffectVariant::SubtractTarget && !bHasSceneBeforeEffects) continue;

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
