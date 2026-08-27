#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"
#include "ScreenPass.h"

#include <atomic>

// Bot: FFX's CrossFade filter (screen filter mode 0): the frozen frame fades out over the live scene.
class FFXBRIDGE_API FFXCrossFade
{
public:
    void SetOpacity(float InFrozenOpacity);

    FScreenPassTexture Compose_RenderThread(
        FRDGBuilder& GraphBuilder, const FSceneView& View,
        const FScreenPassTexture& Composited, FRDGTextureRef FrozenTexture);

private:
    std::atomic<float> Weight { 0.0f };
};
