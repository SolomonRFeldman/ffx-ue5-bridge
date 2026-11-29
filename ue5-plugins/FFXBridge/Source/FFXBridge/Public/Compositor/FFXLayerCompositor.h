#pragma once

#include "CoreMinimal.h"
#include "Compositor/FFXFrameComposition.h"
#include "Compositor/FFXHeldFrames.h"
#include "Effects/FFXEffectRenderer.h"
#include "SceneViewExtension.h"
#include "ScreenPass.h"

// Bot: Builds FFX's frame on the render thread, after UE5's world is tonemapped: each layer goes over everything
// beneath it in FFX's order, FFX's screen filters hold and blend frames as FFX does, and the effects of each layer
// UE5 draws itself go on in its slot.
class FFXBRIDGE_API FFXLayerCompositor : public FSceneViewExtensionBase
{
public:
    FFXLayerCompositor(const FAutoRegister& AutoRegister);

    // Bot: Game thread, once per UE5 frame: the FFX frame's layers, and its effects when it is a new FFX frame. Both
    // go to the render thread in one handoff, so a frame never draws one FFX frame's effects under another's layers.
    void SetFrame(FFXFrameComposition&& Composition, TOptional<FFXEffectRenderer::FFrameData>&& Effects);

    virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override {}
    virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override {}
    virtual void BeginRenderViewFamily(FSceneViewFamily& InViewFamily) override {}
    virtual void SubscribeToPostProcessingPass(
        EPostProcessingPass Pass, const FSceneView& View, FAfterPassCallbackDelegateArray& InOutPassCallbacks,
        bool bIsPassEnabled) override;

private:
    FScreenPassTexture AfterTonemap_RenderThread(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs);
    void TakeLatestFrame_RenderThread();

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
    FFXEffectRenderer Effects;
    FFXFrameComposition Composition;

    struct FHandoff
    {
        FFXFrameComposition Composition;
        TOptional<FFXEffectRenderer::FFrameData> Effects;
        bool bNew = false;
    };
    FHandoff Handoff;
    FCriticalSection HandoffLock;
};
