#pragma once

#include "CoreMinimal.h"
#include "Compositor/FFXFrameComposition.h"
#include "Compositor/FFXFrameLayerSource.h"
#include "Compositor/FFXFrameWait.h"
#include "Compositor/FFXHeldFrames.h"
#include "Compositor/FFXSceneRestore.h"
#include "Effects/FFXEffectRenderer.h"
#include "Effects/FFXEffectSource.h"
#include "SceneViewExtension.h"
#include "Sync/FFXMirrorReadTracker.h"
#include "ScreenPass.h"

#include <atomic>

// Bot: Builds FFX's frame on the render thread, after UE5's world is tonemapped: each layer goes over everything
// beneath it in FFX's order, FFX's screen filters hold and blend frames as FFX does, and the effects of each layer
// UE5 draws itself go on in its slot. It waits for the FFX frame's layers and effects as UE5 starts rendering, so FFX
// draws its frame while UE5's game thread works.
class FFXBRIDGE_API FFXLayerCompositor : public FSceneViewExtensionBase
{
public:
    FFXLayerCompositor(const FAutoRegister& AutoRegister, TSharedRef<FFXShownScene> InScene);

    // Bot: Once per UE5 frame, before it renders: the FFX frame it shows, its camera's FFXStreamCamera::GetDepthMapping,
    // the light UE5 shows as FFX's colours, whether FFX's interface shows, and UE5's time since the last.
    void BeginFrame_RenderThread(
        uint32 InFrameId, const FVector2f& InDepthMapping, const FFXDisplayInverseInputs& InInverseInputs, bool bInInterfaceShown,
        float InDeltaSeconds);

    // Bot: Once per UE5 frame, before it renders, once its bodies are posed: FFXEffectRenderer::SetShifts.
    void ShiftEffects_RenderThread(TMap<int32, FMatrix>&& Shifts) { Effects.SetShifts(MoveTemp(Shifts)); }

    // Bot: Any thread: the FFX session last drawn; 0 before any.
    uint32 GetShownSession() const { return ShownSession; }

    // Bot: Any thread: adds the FFX frames the GPU may still read.
    void AddHeldMirrorFrames(FFXMirrorReadTracker::FHeldFrames& Frames) const { MirrorReads.AddHeld(Frames); }

    virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override {}
    virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override {}
    virtual void BeginRenderViewFamily(FSceneViewFamily& InViewFamily) override {}
    virtual void PreRenderViewFamily_RenderThread(FRDGBuilder& GraphBuilder, FSceneViewFamily& InViewFamily) override;
    virtual void PostRenderBasePassDeferred_RenderThread(
        FRDGBuilder& GraphBuilder, FSceneView& InView, const FRenderTargetBindingSlots& RenderTargets,
        TRDGUniformBufferRef<FSceneTextureUniformParameters> SceneTextures) override;
    virtual void SubscribeToPostProcessingPass(
        EPostProcessingPass Pass, const FSceneView& View, FAfterPassCallbackDelegateArray& InOutPassCallbacks,
        bool bIsPassEnabled) override;

private:
    FScreenPassTexture BeforeDof_RenderThread(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs);
    FScreenPassTexture AfterUpscale_RenderThread(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs);
    FScreenPassTexture AfterTonemap_RenderThread(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs);
    void ShowFrame_RenderThread(FRHICommandListImmediate& RHICmdList);
    void TakeEffects_RenderThread();

    void Compose(FRDGBuilder& GraphBuilder, const FFXEffectRenderer::FTarget& Target);
    // Bot: The frame being composed, or a frame FFX holds as this FFX frame has it so far; invalid while FFX hasn't
    // held one there.
    FScreenPassTexture ReadHeldFrame(FRDGBuilder& GraphBuilder, const FScreenPassRenderTarget& Target, EFFXHeldFrame Frame);

    static void DrawClear(FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target);
    static void DrawMirrored(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target, FRHITexture* Texture);
    static void DrawFade(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target,
        const FFXComposedLayer& Fade);
    static void DrawColour(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target,
        const FLinearColor& Colour, FRHIBlendState* Blend);

    void Hold(FRDGBuilder& GraphBuilder, const FScreenPassRenderTarget& Target, EFFXHeldFrame Source, EFFXHeldFrame Destination);
    void DrawBlend(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Target,
        const FFXComposedLayer& Layer, float Steps);
    bool FeedsBack(int32 BlendIndex) const;

    FFXHeldFrames HeldFrames;
    FFXSceneRestore SceneRestore;
    FFXEffectRenderer Effects;
    FFXFrameComposition Composition;

    FFXFrameLayerSource LayerSource;
    FFXEffectSource EffectSource;
    FFXFrameWait LayerWait;
    FFXFrameWait EffectWait;
    TSharedRef<FFXShownScene> Scene;
    FFXMirrorReadTracker MirrorReads;

    uint32 FrameId = 0;
    FVector2f DepthMapping = FVector2f::ZeroVector;
    FFXDisplayInverseInputs InverseInputs;
    bool bInterfaceShown = true;
    float DeltaSeconds = 0.0f;
    bool bFrameDue = false;

    uint32 ShownFrameId = 0;
    std::atomic<uint32> ShownSession = 0;
};
