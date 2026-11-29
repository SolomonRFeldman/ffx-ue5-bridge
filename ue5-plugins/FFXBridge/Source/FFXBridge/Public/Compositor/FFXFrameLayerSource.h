#pragma once

#include "CoreMinimal.h"
#include "Compositor/FFXFrameComposition.h"
#include "Compositor/FFXFrameWait.h"
#include "UObject/StrongObjectPtr.h"
#include "UiCapture/FFXFrameLayerChannel.h"
#include "UiCapture/FFXFrameLayers.h"

class UFFXMirrorTexture;

// Bot: Turns the FFX frame UE5 shows into the layers to compose over its world: that frame's own layer list from the
// mod, the mirror textures holding its layers' pixels, and its fades ramped to UE5's frame rate.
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

private:
    void RetryAcquire(double NowSeconds);
    bool AcquireRing(int32 Texture);

    FTextureRHIRef LayerTexture(int32 Texture, int32 Slot) const;
    FLinearColor RampedColour(const FFXFrameLayer& Layer, int32 OrdinalOfKind) const;
    static bool ShowsWorld(const FFXFrameLayerList& List);

    // Bot: Texture-major: layer texture T's ring slot S is at T * FFXMirrorRing::SlotCount + S.
    TArray<TStrongObjectPtr<UFFXMirrorTexture>> LayerTextures;

    FFXFrameLayerChannel LayerChannel;

    FFXFrameLayerList Taken;
    bool bHaveTaken = false;

    FFXFrameLayerList Shown;
    FFXFrameLayerList ShownBefore;
    bool bHaveShown = false;
    float SecondsSinceShown = 0.0f;
    bool bShownFresh = false;

    double LastAcquireAttemptSeconds = -1000.0;
};
