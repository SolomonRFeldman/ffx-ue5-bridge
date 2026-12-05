#pragma once

#include "CoreMinimal.h"

// Bot: What a run of FFX's draws is, in FFX's own frame order. Values must match FrameLayerKind in the mod.
enum class EFFXFrameLayerKind : uint8
{
    None      = 0,
    Scene     = 1,
    Movie     = 2,
    Fade      = 3,
    Interface = 4,
    Overlay   = 5,
    Transition = 6,
    Snapshot   = 7,
    Blend      = 8,
    Hold       = 9,
    Distortion = 11,
    Transparent = 12,
};

// Bot: The frames FFX's screen filters and frame-copy effects read and write: the frame being drawn, the ones the
// renderer holds across frames and Blur's accumulate buffer. Values must match HeldFrame in the mod.
enum class EFFXHeldFrame : uint8
{
    None       = 0,
    Live       = 1,
    HeldA      = 2,
    HeldB      = 3,
    Accumulate = 4,
    HeldC      = 5,
    // Bot: UE5's own, never sent by the mod: the frame the battle swirl breaks into glass ("BrokenScreen_capturedFrame"),
    // held at the snapshot layer until the next swirl.
    Snapshot   = 6,
};

// Bot: How a blend samples its held frame: Scale and Bias map FFX's quad texcoords (y up) to the held frame's, as Blur
// zooms its trail; the held frame's alpha is raised to AlphaFloor before the layer's colour scales it.
struct FFXHeldFrameSampling
{
    FVector2f Scale = FVector2f(1.0f, 1.0f);
    FVector2f Bias = FVector2f(0.0f, 0.0f);
    float AlphaFloor = 1.0f;
};

// Bot: The blend of a layer's colour, as FFX's fade draw takes it (FUN_00697490's this+0x1239c); any other value is its
// plain alpha blend.
namespace EFFXFadeBlend
{
    constexpr uint8 Additive = 0x10;
    constexpr uint8 Second   = 2;
}

// Bot: One layer of an FFX frame: the mirror pool entry holding its pixels, the full-screen colour it paints (a fade, the
// battle swirl's veil, Blendframe's weight in alpha), and the frames it reads and writes.
struct FFXFrameLayer
{
    static constexpr int8 NoTexture = -1;

    EFFXFrameLayerKind Kind = EFFXFrameLayerKind::None;
    // Bot: Which run of its kind's draws this frame; a kind's draws can come in several runs (the transparent pass
    // around a fade it draws), and each draws at its own layer.
    uint8 Run = 0;
    int8 Texture = NoTexture;
    uint8 ColourBlend = 0;
    FLinearColor Colour = FLinearColor::Transparent;
    EFFXHeldFrame Source = EFFXHeldFrame::None;
    EFFXHeldFrame Destination = EFFXHeldFrame::None;
    FFXHeldFrameSampling Sampling;
};

// Bot: An FFX frame's layers in draw order, stamped with the frameId the mirror stamps its pixels with, the session
// naming its pool entries, the size its entries were drawn at with the count of FFX's size changes it is from, and the
// scene mirror's entry (NoTexture when the frame mirrored no scene draws) and whether any of its draws went into that
// entry's transparent textures.
struct FFXFrameLayerList
{
    static constexpr int32 Capacity = 32;

    uint32 FrameId = 0;
    uint32 Session = 0;
    FIntPoint Size = FIntPoint::ZeroValue;
    uint16 ScreenGeneration = 0;
    int8 SceneEntry = FFXFrameLayer::NoTexture;
    bool bSceneTransparentDrawn = false;
    int32 Count = 0;
    FFXFrameLayer Layers[Capacity];
};
