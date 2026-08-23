#pragma once

#include "CoreMinimal.h"
#include "SceneViewExtension.h"
#include "Effects/FFXEffectBlend.g.h"
#include "Effects/FFXEffectVariant.g.h"

// Bot: Positions are absolute FFX-mapped world; the vertex shader adds UE's pre-view translation.
struct FFFXEffectVertex
{
    FVector3f    Position;
    FVector2f    Uv;
    FLinearColor Tint;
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

        bool bBackdrop = false;

        bool bShadow = false;

        // Bot: (a, b) of ndc = b - a/distance for whichever projection wrote this batch's z.
        FVector2f DepthMapping = FVector2f::ZeroVector;

        float        AlphaThreshold = 0.0f;
        FLinearColor Colour         = FLinearColor::White;

        // Bot: Null until the shared texture resolves; the shader reads white in the meantime.
        FTextureRHIRef Texture;

        float SoftParticleScale    = 0.0f;
        float SoftParticleContrast = 1.0f;
        bool  bSoftParticleEnabled = false;
    };

    struct FFrameData
    {
        TArray<FFFXEffectVertex> Vertices;
        TArray<FBatch>           Batches;

        float DepthUnitScale = 0.0f;

        bool IsEmpty() const { return Batches.Num() == 0 || Vertices.Num() < 3; }
    };

    // Bot: Called from the game thread once per published frame; swapped under a lock because the render
    // thread consumes it a frame later.
    void SetFrameData(FFrameData&& InFrameData);

    // Bot: ~ FSceneViewExtensionBase
    virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override {}
    virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override {}
    virtual void BeginRenderViewFamily(FSceneViewFamily& InViewFamily) override {}

    // Bot: After translucency, before post: scene colour is final HDR and depth is still readable.
    // Drawing at PostRenderBasePass instead would put effects under deferred lighting.
    virtual void PrePostProcessPass_RenderThread(
        FRDGBuilder& GraphBuilder,
        const FSceneView& View,
        const FPostProcessingInputs& Inputs) override;

    virtual void SubscribeToPostProcessingPass(
        EPostProcessingPass Pass,
        const FSceneView& View,
        FAfterPassCallbackDelegateArray& InOutPassCallbacks,
        bool bIsPassEnabled) override;

private:
    void TakeLatestFrameData();

    FScreenPassTexture ComposeScreenSpace_RenderThread(
        FRDGBuilder& GraphBuilder,
        const FSceneView& View,
        const FPostProcessMaterialInputs& Inputs);

    FFrameData GameThreadData;
    FFrameData RenderThreadData;
    FCriticalSection DataLock;
    bool bHasNewData = false;
};
