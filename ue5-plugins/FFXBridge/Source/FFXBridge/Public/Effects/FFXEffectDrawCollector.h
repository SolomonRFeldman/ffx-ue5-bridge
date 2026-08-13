#pragma once

#include "CoreMinimal.h"

#include "Effects/FFXEffectRenderer.h"
#include "SceneCapture/FFXSceneGeometryStream.h"

class FFXStreamCamera;
class UFFXSceneMaterialBinder;

// Bot: Turns the effect draws in a streamed frame into what FFXEffectRenderer draws. Effect vertices
// arrive in clip space, because their FFX shaders emit no world position at all - only SV_POSITION -
// so each is unprojected with the camera that rendered it and then mapped into UE's world.
class FFXBRIDGE_API FFXEffectDrawCollector
{
public:
    static FFXEffectRenderer::FFrameData Collect(
        const FFXSceneGeometryStream::FFrame& Frame,
        const FFXStreamCamera& Camera,
        UFFXSceneMaterialBinder* MaterialBinder);
};
