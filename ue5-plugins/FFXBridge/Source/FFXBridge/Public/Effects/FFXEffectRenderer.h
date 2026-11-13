#pragma once

#include "CoreMinimal.h"
#include "SceneViewExtension.h"
#include "Effects/FFXEffectBlend.g.h"
#include "Effects/FFXEffectDraw.h"
#include "Effects/FFXEffectVariant.g.h"
#include "PostProcess/FFXCrossFade.h"
#include "PostProcess/FFXFrozenFrame.h"
#include "PostProcess/FFXPreviousFrame.h"
#include "PostProcess/FFXScreenCover.h"

// Bot: Positions are absolute FFX-mapped world; the vertex shader adds UE's pre-view translation.
struct FFFXEffectVertex
{
    FVector3f    Position;
    FVector2f    Uv;
    FLinearColor Tint;

    // Bot: FFX's clip x, y and w, for frame-copy batches only; zero for the rest.
    FVector3f    FfxClip;
};

// Bot: Draws FFX's effects with our own shaders rather than through a UE5 material, whose blend
// modes cannot express FFX's subtractive blends and whose single shading model cannot serve the
// family's two. Blend state comes straight from the captured D3D11_BLEND_DESC.
class FFXBRIDGE_API FFXEffectRenderer : public FSceneViewExtensionBase
{
public:
    FFXEffectRenderer(const FAutoRegister& AutoRegister);

    // Bot: One contiguous run of triangles sharing a blend equation, a shading model and a texture.
    struct FBatch
    {
        int32           FirstVertex = 0;
        int32           VertexCount = 0;
        EFFXEffectBlend Blend       = EFFXEffectBlend::None;

        // Bot: Which of FFX's shading models to run, resolved from the draw's pixel-shader hash.
        EFFXEffectVariant Variant = EFFXEffectVariant::None;

        // Bot: Positions are already NDC - drawn with an identity transform rather than the view's.
        bool bScreenSpace = false;

        bool bIgnoresDepth = false;

        // Bot: Null until the shared texture resolves; the shader reads white in the meantime.
        FTextureRHIRef Texture;

        // Bot: Samples the held snapshot rather than FFX artwork; skipped until one exists.
        bool bFrozenFrame = false;

        // Bot: Samples UE5's previous finished frame, as FFX's distortion samples its own; Uv then
        // addresses FFX's screen, and the vertices carry FFX's clip position to offset it by.
        bool bFrameCopy = false;

        float SoftParticleScale    = 0.0f;
        float SoftParticleContrast = 1.0f;
        bool  bSoftParticleEnabled = false;

        // Bot: The shading model's own cb0 blocks (FFXEffectDraw::EffectConstants).
        FLinearColor EffectConstants[FFXEffectDraw::EffectConstantBlocks] = {};
    };

    struct FFrameData
    {
        TArray<FFFXEffectVertex> Vertices;
        TArray<FBatch>           Batches;

        // Bot: The battle transition, kept apart because it is drawn over the screen FFX has already
        // painted out rather than into the frame it froze.
        TArray<FBatch>           TransitionBatches;

        float DepthUnitScale = 0.0f;

        bool IsEmpty() const
        {
            return (Batches.IsEmpty() && TransitionBatches.IsEmpty()) || Vertices.Num() < 3;
        }
    };

    // Bot: Called from the game thread once per published frame; swapped under a lock because the render
    // thread consumes it a frame later.
    void SetFrameData(FFrameData&& InFrameData);
    FFXCrossFade& GetCrossFade() { return CrossFade; }
    FFXFrozenFrame& GetFrozenFrame() { return FrozenFrame; }
    FFXScreenCover& GetScreenCover() { return ScreenCover; }

    // Bot: ~ FSceneViewExtensionBase
    virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override {}
    virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override {}
    virtual void BeginRenderViewFamily(FSceneViewFamily& InViewFamily) override {}

    virtual void SubscribeToPostProcessingPass(
        EPostProcessingPass Pass,
        const FSceneView& View,
        FAfterPassCallbackDelegateArray& InOutPassCallbacks,
        bool bIsPassEnabled) override;

private:
    void TakeLatestFrameData();

    FScreenPassTexture Compose_RenderThread(
        FRDGBuilder& GraphBuilder,
        const FSceneView& View,
        const FPostProcessMaterialInputs& Inputs);

    void DrawBatches_RenderThread(
        FRDGBuilder& GraphBuilder,
        const FSceneView& View,
        FRDGTextureRef SceneDepth,
        const FScreenPassRenderTarget& Output,
        FRHITexture* FrozenTexture,
        FRDGTextureRef PreviousFrameTexture,
        FRDGTextureRef SceneBeforeEffectsTexture,
        const TArray<FBatch>& Batches,
        const TSharedPtr<TArray<FFFXEffectVertex>, ESPMode::ThreadSafe>& Vertices);

    FFXCrossFade CrossFade;
    FFXFrozenFrame FrozenFrame;
    FFXPreviousFrame PreviousFrame;
    FFXScreenCover ScreenCover;

    FFrameData GameThreadData;
    FFrameData RenderThreadData;
    FCriticalSection DataLock;
    bool bHasNewData = false;
};
