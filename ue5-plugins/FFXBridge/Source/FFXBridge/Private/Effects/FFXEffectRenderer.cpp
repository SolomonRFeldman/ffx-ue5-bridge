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

void FFXEffectRenderer::PrePostProcessPass_RenderThread(
    FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessingInputs& Inputs)
{
    {
        FScopeLock Lock(&DataLock);
        if (bHasNewData)
        {
            RenderThreadData = MoveTemp(GameThreadData);
            bHasNewData = false;
        }
    }

    if (RenderThreadData.IsEmpty() || !Inputs.SceneTextures)
    {
        return;
    }

    // Bot: FPostProcessingInputs carries the scene textures as a uniform buffer, not an FSceneTextures.
    const FSceneTextureUniformParameters* SceneTextures = Inputs.SceneTextures->GetContents();
    if (!SceneTextures) return;

    FRDGTextureRef SceneColour = SceneTextures->SceneColorTexture;
    FRDGTextureRef SceneDepth  = SceneTextures->SceneDepthTexture;
    if (!SceneColour || !SceneDepth)
    {
        return;
    }

    // Bot: Translated world, not absolute: this pass has no primitive, so an absolute world-to-clip
    // matrix carries the camera position in float32 and multiplies it against float32 positions.
    // That precision loss displaces vertices far enough to hang the GPU.
    const FVector3f PreViewTranslation = FVector3f(View.ViewMatrices.GetPreViewTranslation());

    const FMatrix44f WorldToClip = FMatrix44f(View.ViewMatrices.GetTranslatedWorldToClip());

    // Bot: NDC passthrough for screen-space batches: xy survive, z and w both become 1. Reverse-Z puts
    // the near plane at 1, so the overlay passes the depth test everywhere without a pipeline state
    // of its own, and FFX's NDC z - not reverse-Z, meaningless against UE's buffer - is discarded.
    const FMatrix44f ScreenToClip(
        FPlane4f(1.0f, 0.0f, 0.0f, 0.0f),
        FPlane4f(0.0f, 1.0f, 0.0f, 0.0f),
        FPlane4f(0.0f, 0.0f, 0.0f, 0.0f),
        FPlane4f(0.0f, 0.0f, 1.0f, 1.0f));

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
    Parameters->View                    = View.ViewUniformBuffer;

    // Bot: Only a backdrop layer writes depth; a frame of pure effects keeps read-only depth.
    const bool bHasBackdrop = RenderThreadData.Batches.ContainsByPredicate(
        [](const FBatch& Batch) { return Batch.bBackdrop; });

    // Bot: Load, never clear: effects composite over what is already there.
    Parameters->RenderTargets[0] = FRenderTargetBinding(SceneColour, ERenderTargetLoadAction::ELoad);
    Parameters->RenderTargets.DepthStencil = FDepthStencilBinding(
        SceneDepth, ERenderTargetLoadAction::ELoad, ERenderTargetLoadAction::ELoad,
        bHasBackdrop ? FExclusiveDepthStencil::DepthWrite_StencilNop
                     : FExclusiveDepthStencil::DepthRead_StencilNop);

    // Bot: UE's own projection as (M[2][2], M[3][2]), so deviceZ = x + y / viewDistance.
    const FMatrix44f BackdropProjection = FMatrix44f(View.ViewMatrices.GetProjectionMatrix());
    const FVector2f  BackdropDeviceZ(BackdropProjection.M[2][2], BackdropProjection.M[3][2]);
    constexpr float BackdropDistanceScale = FFXWorldTransform::PositionScale < 0.0f
                                          ? -FFXWorldTransform::PositionScale
                                          :  FFXWorldTransform::PositionScale;

    const ERHIFeatureLevel::Type FeatureLevel = View.GetFeatureLevel();

    // Bot: Copied, not referenced: the pass body runs after every view extension has had its turn,
    // and another view swapping in the next frame's data would pull these out from under it.
    TArray<FBatch> Batches = RenderThreadData.Batches;
    TArray<FFFXEffectVertex> Vertices = RenderThreadData.Vertices;

    GraphBuilder.AddPass(
        RDG_EVENT_NAME("FFXEffects(%d batches, %d verts)", Batches.Num(), Vertices.Num()),
        Parameters,
        ERDGPassFlags::Raster,
        [Batches = MoveTemp(Batches), Vertices = MoveTemp(Vertices), Parameters, FeatureLevel,
         WorldToClip, ScreenToClip, PreViewTranslation,
         BackdropDeviceZ, BackdropDistanceScale]
        (FRHICommandList& RHICmdList)
        {
            // Bot: Created, bound and drawn in this one scope. A volatile buffer is a per-frame ring
            // allocation, so filling one at pass-setup and drawing it later leaves a window where
            // the allocation is reused and the draw reads whatever took its place.
            FBufferRHIRef VertexBufferRHI = UE::RHIResourceUtils::CreateVertexBufferFromArray(
                RHICmdList, TEXT("FFXEffectVertices"), EBufferUsageFlags::Volatile,
                MakeConstArrayView(Vertices));

            if (!VertexBufferRHI.IsValid())
            {
                return;
            }

            TShaderMapRef<FFFXEffectVS> VertexShader(GetGlobalShaderMap(FeatureLevel));
            TShaderMapRef<FFFXEffectPS> PixelShader(GetGlobalShaderMap(FeatureLevel));

            TShaderMapRef<FFFXBackdropVS> BackdropVertexShader(GetGlobalShaderMap(FeatureLevel));
            TShaderMapRef<FFFXBackdropPS> BackdropPixelShader(GetGlobalShaderMap(FeatureLevel));

            FGraphicsPipelineStateInitializer Initializer;
            RHICmdList.ApplyCachedRenderTargets(Initializer);

            // Bot: Culling off, matching FFX's CULL_NONE; depth state and shaders are per batch.
            Initializer.RasterizerState   = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
            Initializer.PrimitiveType     = PT_TriangleList;
            Initializer.BoundShaderState.VertexDeclarationRHI = GFFXEffectVertexDeclaration.VertexDeclarationRHI;

            FFFXEffectParameters BatchParameters = *Parameters;

            FFFXBackdropParameters BackdropParameters{};
            BackdropParameters.FFXBackdropDeviceZ       = BackdropDeviceZ;
            BackdropParameters.FFXBackdropDistanceScale = BackdropDistanceScale;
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

                // Bot: A screen-space batch is already NDC; moving it by the camera would sweep it
                // off the screen.
                BatchParameters.FFXViewProjection = Batch.bScreenSpace ? ScreenToClip : WorldToClip;
                BatchParameters.FFXPreViewTranslation =
                    Batch.bScreenSpace ? FVector3f::ZeroVector : PreViewTranslation;

                // Bot: An unresolved texture reads white, which the tint-only models want anyway.
                BatchParameters.FFXEffectVariant = static_cast<uint32>(Batch.Variant);
                BatchParameters.FFXEffectTexture = Batch.Texture.IsValid() ? Batch.Texture : GWhiteTexture->TextureRHI;

                BatchParameters.FFXSoftParticleEnabled  = Batch.bSoftParticleEnabled ? 1.0f : 0.0f;
                BatchParameters.FFXSoftParticleScale    = Batch.SoftParticleScale;
                BatchParameters.FFXSoftParticleContrast = Batch.SoftParticleContrast;

                SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), BatchParameters);
                SetShaderParameters(RHICmdList, PixelShader, PixelShader.GetPixelShader(), BatchParameters);

                // Bot: BaseVertexIndex counts vertices, not primitives - dividing it by 3 makes every
                // batch after the first read a third of the way into the wrong place.
                RHICmdList.DrawPrimitive(Batch.FirstVertex, Batch.VertexCount / 3, 1);
            }
        });
}
