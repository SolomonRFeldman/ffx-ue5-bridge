#pragma once

#include "CoreMinimal.h"
#include "Compositor/FFXFrameComposition.h"
#include "Compositor/FFXFrameWait.h"
#include "Compositor/FFXMirrorTexturePool.h"
#include "UiCapture/FFXFrameLayerChannel.h"
#include "UiCapture/FFXFrameLayers.h"

class UFFXMirrorTexture;

// Bot: The mirrored scene of the FFX frame UE5 shows, opaque, transparent and its refraction water; all null when that
// frame mirrored no scene draws.
struct FFXShownScene
{
    UFFXMirrorTexture* Colour = nullptr;
    UFFXMirrorTexture* Depth = nullptr;
    UFFXMirrorTexture* TransparentColour = nullptr;
    UFFXMirrorTexture* TransparentDepth = nullptr;
    UFFXMirrorTexture* WaterOverBlack = nullptr;
    UFFXMirrorTexture* WaterOverWhite = nullptr;

    bool IsValid() const { return Colour && Depth; }
};

// Bot: Turns the FFX frame UE5 shows into the layers to compose over its world: that frame's own layer list from the
// mod, the mirror textures holding its scene's and layers' pixels, and its fades ramped to UE5's frame rate.
class FFXBRIDGE_API FFXFrameLayerSource
{
public:
    void Close();

    // Bot: Game thread. Pending while frame FrameId's layer list is still on its way; Lost once a later frame's is out
    // without it; Taken once it is taken or shown, or when no channel is open. A taken list shows only at ShowTaken.
    EFFXFrameTake TryTake(uint32 FrameId);

    // Bot: Game thread: shows the list TryTake took, once everything placed by it has been taken too.
    void ShowTaken();

    // Bot: Game thread, once per UE5 frame, after the FFX frame is taken.
    FFXFrameComposition Compose(float DeltaSeconds, double NowSeconds);

    // Bot: Game thread: the FFX session of the newest list taken, or 0 before any.
    uint32 GetSession() const { return Session; }

    // Bot: Game thread: the list of the frame shown, or null before any.
    const FFXFrameLayerList* GetShown() const;

    // Bot: Game thread, after the FFX frame is taken.
    FFXShownScene GetShownScene();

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

    FFXFrameLayerChannel LayerChannel;

    FFXFrameLayerList Taken;
    bool bHaveTaken = false;
    uint32 Session = 0;

    FFXFrameLayerList Shown;
    FFXFrameLayerList ShownBefore;
    bool bHaveShown = false;
    float SecondsSinceShown = 0.0f;
    bool bShownFresh = false;

    double LastOpenAttemptSeconds = -1000.0;
};
