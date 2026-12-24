#pragma once

#include "CoreMinimal.h"
#include "Compositor/FFXFrameComposition.h"
#include "Compositor/FFXFrameWait.h"
#include "Compositor/FFXMirrorTexturePool.h"
#include "Compositor/FFXShownScene.h"
#include "UiCapture/FFXFrameLayerChannel.h"
#include "UiCapture/FFXFrameLayers.h"

// Bot: Render thread. Turns the FFX frame UE5 shows into the layers to compose over its world: that frame's own layer
// list from the mod, the mirror textures holding its scene's and layers' pixels, and its fades ramped to UE5's frame rate.
class FFXBRIDGE_API FFXFrameLayerSource
{
public:
    // Bot: Pending while frame FrameId's layer list is still on its way; Lost once a later frame's is out
    // without it; Taken once it is shown, or when no channel is open.
    EFFXFrameTake TryShow(uint32 FrameId);

    // Bot: Once per UE5 frame, after the FFX frame is shown.
    FFXFrameComposition Compose(float DeltaSeconds, double NowSeconds);

    // Bot: The list of the frame shown, or null before any.
    const FFXFrameLayerList* GetShown() const;

    // Bot: The shown frame's mirrored scene; all null when it mirrored no scene draws.
    FFXMirroredScene GetShownScene();

private:
    static constexpr double OpenRetrySeconds = 3.0;

    void RetryOpen(double NowSeconds);

    FTextureRHIRef LayerTexture(int32 Entry);
    FLinearColor RampedColour(const FFXFrameLayer& Layer, int32 OrdinalOfKind) const;
    static bool ShowsWorld(const FFXFrameLayerList& List);

    FFXMirrorTexturePool LayerTextures { TEXT("FFX_UE5_FrameLayer_") };
    FFXMirrorTexturePool SceneColours { TEXT("FFX_GPU_SceneMirrorColour_") };
    FFXMirrorTexturePool SceneDepths { TEXT("FFX_GPU_SceneMirrorDepth_") };
    FFXMirrorTexturePool SceneTransparents { TEXT("FFX_GPU_SceneMirrorTransparent_") };
    FFXMirrorTexturePool SceneTransparentDepths { TEXT("FFX_GPU_SceneMirrorTransparentDepth_") };
    FFXMirrorTexturePool SceneWaterOverBlacks { TEXT("FFX_GPU_SceneMirrorWaterOverBlack_") };
    FFXMirrorTexturePool SceneWaterOverWhites { TEXT("FFX_GPU_SceneMirrorWaterOverWhite_") };
    FFXMirrorTexturePool SceneDrawnDepths { TEXT("FFX_GPU_SceneMirrorDrawnDepth_") };

    FFXFrameLayerChannel LayerChannel;

    FFXFrameLayerList Shown;
    FFXFrameLayerList ShownBefore;
    bool bHaveShown = false;
    float SecondsSinceShown = 0.0f;
    bool bShownFresh = false;

    double LastOpenAttemptSeconds = -1000.0;
};
