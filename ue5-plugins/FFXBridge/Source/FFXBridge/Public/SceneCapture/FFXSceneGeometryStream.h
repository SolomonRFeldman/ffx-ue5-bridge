#pragma once

#include "CoreMinimal.h"

#include "FFXMaterials/FFXMainShader.g.h"
#include "Effects/FFXEffectDraw.h"

// Receives FFX's captured scene geometry - post-transform, de-indexed triangle lists in FFX's own
// coordinate space - via a shared RGBA32F texture. Each 32-byte vertex is two texels:
//   row 0:          header texel, draw table (one texel per draw), camera tail (last 13 texels)
//   row 1 onwards:  texel 2n+0 = position.xyz, uv.x | 2n+1 = uv.y, color.rgb
// Reads run on a dedicated thread over a private D3D12 copy queue (externally opened resources
// can't enter UE's RHI), paced by the producer's publish rate. Torn frames are detected and
// rejected during parse; Poll only returns frames whose content actually changed.
class FFXBRIDGE_API FFXSceneGeometryStream
{
public:
    static const TCHAR* DefaultSharedName();

    struct FDrawRange
    {
        uint32 FirstVertex = 0;
        uint32 VertexCount = 0;

        // INDEX_NONE means an untextured draw - map to a fallback material, never index with it.
        int32 TextureId = INDEX_NONE;

        enum class EBlendMode : uint8
        {
            Opaque      = 0,
            AlphaTested = 1,
            Translucent = 2,
        };

        EBlendMode BlendMode = EBlendMode::Opaque;

        FFXEffectDraw Effect;

        EFFXMainShader MainShader = EFFXMainShader::Unknown;

        FLinearColor MaterialColour = FLinearColor::White;

        float AlphaThreshold = 0.0f;
        bool  bAlphaBlending = false;

        // Whether the permutation compiles a discard. FFX decides cutout-vs-blended at compile
        // time, so this is the faithful signal - and unlike blend state it does not flap.
        bool  bDiscards      = false;

        // The permutation's authored DOUBLE_SIDED switch. Compile-time, so it is stable enough to
        // key a section on, unlike the runtime blend state.
        bool  bDoubleSided   = false;

        // CHR_TEXTURE_ANIMATION: each layer is a texture stamped onto a rectangle of the base UV,
        // blended by Weight. Rect is (translate.xy, scale.xy). Blinks are a layer over the eyes.
        static constexpr int32 AnimLayerCount = 6;

        struct FAnimLayer
        {
            int32     TextureId = INDEX_NONE;
            FVector4f Rect      = FVector4f(0.0f, 0.0f, 1.0f, 1.0f);
            float     Weight    = 0.0f;
        };

        FAnimLayer AnimLayers[AnimLayerCount];
        bool       bHasAnimLayers = false;

        bool bHasVertexColor = false;

        // Hash of vertex bytes + material identity, excluding FirstVertex - a draw that merely
        // slid to a new offset is unchanged. Lets the consumer rebuild only changed sections.
        uint64 ContentHash = 0;
    };

    struct FFrame
    {
        TArray<FVector3f>    Positions;
        TArray<FVector2f>    UVs;
        TArray<FVector3f>    Colors;

        TArray<FDrawRange>   Draws;

        // The camera that rendered THIS frame's geometry: cb0's eye at [12..14], view matrix at
        // [16..31], projection at [32..47]. Carried inside the texture so camera and geometry
        // always arrive together.
        bool  bHasCamera = false;
        float CameraBlock[48] = {};
    };

    FFXSceneGeometryStream();
    ~FFXSceneGeometryStream();

    FFXSceneGeometryStream(const FFXSceneGeometryStream&) = delete;
    FFXSceneGeometryStream& operator=(const FFXSceneGeometryStream&) = delete;

    bool Poll(FFrame& OutFrame);

    void Reset();

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
