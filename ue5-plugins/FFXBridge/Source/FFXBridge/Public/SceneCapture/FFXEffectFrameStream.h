#pragma once

#include "CoreMinimal.h"

#include "FFXMaterials/FFXMainShader.g.h"
#include "Effects/FFXEffectDraw.h"

// Bot: Receives FFX's captured effect, backdrop and shadow cards - de-indexed triangle lists in clip
// space - via a shared RGBA32F texture. Each 32-byte vertex is two texels:
//   row 0:          header texel, draw table (one texel per draw), camera tail (last 13 texels)
//   row 1 onwards:  texel 2n+0 = position.xyz, uv.x | 2n+1 = uv.y, color.rgb
// World geometry never arrives here - the mod mirrors it as pixels instead. Reads run on a dedicated
// thread over a private D3D12 copy queue (externally opened resources can't enter UE's RHI), paced by
// the producer's publish rate. Torn frames are detected and rejected during parse; Poll only returns
// frames whose content actually changed.
class FFXBRIDGE_API FFXEffectFrameStream
{
public:
    static const TCHAR* DefaultSharedName();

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
    };

    struct FFrame
    {
        TArray<FVector3f>    Positions;
        TArray<FVector2f>    UVs;
        // Bot: On effect draws the slot carries clip w and the packed tint instead of a colour.
        TArray<FVector3f>    Colors;

        TArray<FDrawRange>   Draws;

        // Bot: The backdrop layers' clip z back to view distance, ndc = B - A/d, off FFX's
        // scene.ViewProjection2; absent in a frame that drew no layers.
        struct FBackdropDepth
        {
            float A = 0.0f;
            float B = 0.0f;
            bool  bHasValues = false;
        };

        FBackdropDepth BackdropDepth;

        // The camera that rendered THIS frame's geometry: cb0's eye at [12..14], view matrix at
        // [16..31], projection at [32..47]. Carried inside the texture so camera and geometry
        // always arrive together.
        bool  bHasCamera = false;
        float CameraBlock[48] = {};
    };

    FFXEffectFrameStream();
    ~FFXEffectFrameStream();

    FFXEffectFrameStream(const FFXEffectFrameStream&) = delete;
    FFXEffectFrameStream& operator=(const FFXEffectFrameStream&) = delete;

    bool Poll(FFrame& OutFrame);

    void Reset();

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
