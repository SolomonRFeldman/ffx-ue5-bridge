#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "RHIResources.h"
#include "SceneViewExtension.h"
#include "UObject/StrongObjectPtr.h"

class UFFXMirrorTexture;
class UTextureRenderTarget2D;

// Bot: Keeps the mirror layer out of auto-exposure metering by writing AutoExposureMeterMask each
// frame - 0 over FFX's pixels, 1 where FFX drew nothing. The mirror divides eye adaptation out of
// its emissive, so metering it makes the exposure loop unity-gain and exposure runs to a clamp.
class FFXBRIDGE_API FFXExposureMask : public FSceneViewExtensionBase
{
public:
    FFXExposureMask(const FAutoRegister& AutoRegister);

    // Bot: InSurfaceDepthTexture is the transparent layer's depth, null when the frame drew no transparent layer.
    void SetMirror(
        UFFXMirrorTexture* InDepthTexture, UFFXMirrorTexture* InSurfaceDepthTexture, FVector2f InDepthMapping,
        float InDistanceScale);
    void ClearMirror();

    // Bot: ~ FSceneViewExtensionBase
    virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override {}
    virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override;
    virtual void BeginRenderViewFamily(FSceneViewFamily& InViewFamily) override {}

    virtual void SubscribeToPostProcessingPass(
        EPostProcessingPass Pass,
        const FSceneView& View,
        FAfterPassCallbackDelegateArray& InOutPassCallbacks,
        bool bIsPassEnabled) override;

private:
    bool EnsureMaskTarget(FIntPoint Size);

    // Bot: Runs after motion blur, which is the last extension hook before the histogram.
    FScreenPassTexture WriteMask_RenderThread(
        FRDGBuilder& GraphBuilder,
        const FSceneView& InView,
        const FPostProcessMaterialInputs& Inputs);

    TStrongObjectPtr<UTextureRenderTarget2D> MaskTarget;

    // Bot: Written on the game thread, read by the pass a stage later.
    FCriticalSection Lock;
    FTextureRHIRef   MirrorDepthRHI;
    FTextureRHIRef   SurfaceDepthRHI;
    FTextureRHIRef   MaskTargetRHI;
    FVector2f        DepthMapping   = FVector2f::ZeroVector;
    float            DistanceScale  = 0.0f;
};
