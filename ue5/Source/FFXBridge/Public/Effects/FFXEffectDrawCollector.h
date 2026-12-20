#pragma once

#include "CoreMinimal.h"

#include "Effects/FFXEffectRenderer.h"
#include "Effects/FFXEffectFrameChannel.h"

class FFXStreamCamera;
class FFXEffectTextureCache;

// Bot: Turns an FFX frame's effect draws into the batches FFXEffectRenderer draws from the frame's vertex texture.
// Effect vertices are in FFX's clip space, because their FFX shaders emit no world position at all - only SV_POSITION -
// so they are unprojected with the camera that rendered them and then mapped into UE's world.
class FFXBRIDGE_API FFXEffectDrawCollector
{
public:
    static FFXEffectRenderer::FFrameData Collect(
        const FFXEffectFrame& Frame,
        const FFXStreamCamera& Camera,
        FFXEffectTextureCache& TextureCache);
};
