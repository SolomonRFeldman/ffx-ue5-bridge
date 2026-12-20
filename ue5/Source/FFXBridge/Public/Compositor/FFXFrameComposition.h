#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"
#include "UiCapture/FFXFrameLayers.h"

// Bot: One layer of the FFX frame UE5 shows, resolved for drawing: a mirrored layer's texture, or the full-screen colour
// it paints with its alpha ramped to this UE5 frame, and the frames it reads and writes.
struct FFXComposedLayer
{
    EFFXFrameLayerKind Kind = EFFXFrameLayerKind::None;
    uint8 Run = 0;
    FTextureRHIRef Texture;
    FLinearColor Colour = FLinearColor::Transparent;
    bool bAdditiveColour = false;
    EFFXHeldFrame Source = EFFXHeldFrame::None;
    EFFXHeldFrame Destination = EFFXHeldFrame::None;
    FFXHeldFrameSampling Sampling;
};

// Bot: The layers UE5 composes over its world for one frame, in FFX's order. Without UE5's world FFX's frame starts
// from its black clear.
struct FFXFrameComposition
{
    // Bot: The FFX frame these layers are; UE5 shows one for as many of its own frames as it takes FFX to draw the next.
    uint32 FrameId = 0;
    bool bShowsWorld = true;
    // Bot: Over UE5's world the frame moves at UE5's rate, so FFX's feedback trails step every UE5 frame, each step
    // this many FFX frames' worth; over FFX's own pixels they step with FFX's frames.
    float FfxFramesPerStep = 1.0f;
    TArray<FFXComposedLayer> Layers;

    bool IsWorldAlone() const { return bShowsWorld && Layers.IsEmpty(); }
};
