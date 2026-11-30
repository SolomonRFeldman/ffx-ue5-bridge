#pragma once

#include "CoreMinimal.h"

#include "FFXMaterials/FFXMainShader.g.h"
#include "Effects/FFXEffectDraw.h"

// Bot: Receives FFX's captured effect, backdrop and shadow cards - de-indexed triangle lists in clip
// space - via a shared RGBA32F texture. Each 32-byte vertex is two texels:
//   row 0:          header texel, draw table (three texels per draw), effect table, camera tail (last 13 texels)
//   row 1:          each draw's effect constants, at its three draw-table texels
//   row 2 onwards:  texel 2n+0 = position.xyz, uv.x | 2n+1 = uv.y, color.rgb
// World geometry never arrives here - the mod mirrors it as pixels instead. Reads run on a dedicated
// thread over a private D3D12 copy queue (externally opened resources can't enter UE's RHI), paced by
// the producer's publish rate. Torn frames are detected and rejected during parse. Each frame carries FFX's
// frame number, and the last few wait to be taken by it. A stream reads one FFX session's texture; a restarted FFX
// needs a new stream.
class FFXBRIDGE_API FFXEffectFrameStream
{
public:
    struct FDrawRange
    {
        uint32 FirstVertex = 0;
        uint32 VertexCount = 0;

        // INDEX_NONE means an untextured draw - the batch samples white instead.
        int32 TextureId = INDEX_NONE;

        FFXEffectDraw Effect;

        // Bot: The draw's own blend equation; Effect.Blend is meaningless without a shading model.
        EFFXEffectBlend BlendEquation = EFFXEffectBlend::None;

        EFFXMainShader MainShader = EFFXMainShader::Unknown;

        FLinearColor MaterialColour = FLinearColor::White;

        float AlphaThreshold = 0.0f;

        // Bot: Which run of its layer kind's draws this frame; matches FFXFrameLayer::Run.
        uint8 LayerRun = 0;
    };

    struct FFrame
    {
        uint32 FrameId = 0;

        TArray<FVector3f>    Positions;
        TArray<FVector2f>    UVs;
        // Bot: On effect draws the slot carries clip w and the packed tint instead of a colour.
        TArray<FVector3f>    Colors;

        TArray<FDrawRange>   Draws;

        // The camera that rendered THIS frame's geometry: cb0's eye at [12..14], view matrix at
        // [16..31], projection at [32..47]. Carried inside the texture so camera and geometry
        // always arrive together.
        bool  bHasCamera = false;
        float CameraBlock[48] = {};
    };

    explicit FFXEffectFrameStream(uint32 Session);
    ~FFXEffectFrameStream();

    FFXEffectFrameStream(const FFXEffectFrameStream&) = delete;
    FFXEffectFrameStream& operator=(const FFXEffectFrameStream&) = delete;

    enum class ETake { Taken, Pending, Lost };

    // Bot: Takes FFX frame FrameId's effects once they have arrived, dropping the frames before it. Lost once the
    // reader has seen a later frame without it (FFX overwrote it before the reader finished copying it), or while the
    // reader hasn't connected.
    ETake TakeFrame(uint32 FrameId, FFrame& OutFrame);

    void Reset();

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
