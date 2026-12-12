#pragma once

#include "CoreMinimal.h"
#include "Compositor/FFXFrameWait.h"
#include "Compositor/FFXMirrorTexturePool.h"
#include "Effects/FFXEffectFrameChannel.h"
#include "Effects/FFXEffectRenderer.h"
#include "Effects/FFXEffectTextureCache.h"
#include "SceneCapture/FFXStreamCamera.h"

// Bot: Render thread. The effects of the FFX frame UE5 shows.
class FFXBRIDGE_API FFXEffectSource
{
public:
    FFXEffectSource();

    // Bot: Pending while frame FrameId is still on its way; Out is set by the call that takes it, to no effects when its
    // own were lost.
    EFFXFrameTake TryTake(uint32 FrameId, TOptional<FFXEffectRenderer::FFrameData>& Out);

private:
    FFXEffectFrameChannel Channel;
    FFXMirrorTexturePool VertexTextures{ TEXT("FFX_GPU_EffectVertices_") };
    FFXEffectTextureCache TextureCache;
    FFXStreamCamera StreamCamera;

    uint32 TakenFrameId = 0;
    int32 FramesTaken = 0;
    int32 FramesLost = 0;
};
