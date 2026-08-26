#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"
#include "ScreenPass.h"

#include <atomic>

// Bot: FFX's CrossFade filter (screen filter mode 0): the frame is frozen and that copy fades out
// over the live scene. Holds the frozen copy across frames and composites the two.
class FFXBRIDGE_API FFXCrossFade
{
public:    void SetFrame(float InFrozenOpacity, bool bInComposited);

    bool IsActive() const { return bComposited.load(std::memory_order_relaxed); }

    FScreenPassTexture Compose_RenderThread(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassTexture& Composited);

private:
    void Freeze(FRDGBuilder& GraphBuilder, const FScreenPassTexture& Composited);

    std::atomic<float> Weight { 0.0f };
    std::atomic<bool>  bComposited { false };

    TRefCountPtr<IPooledRenderTarget> Frozen;
};
