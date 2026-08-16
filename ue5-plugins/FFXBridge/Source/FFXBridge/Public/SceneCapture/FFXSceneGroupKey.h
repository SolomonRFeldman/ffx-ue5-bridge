#pragma once

#include "CoreMinimal.h"
#include "FFXMaterials/FFXMainShader.g.h"
#include "SceneCapture/FFXSceneGeometryStream.h"

// Bot: Section identity, mirroring Phyre's structure: the PMesh segment is FFX's material unit, so
// it keys the section, packed with the compile-time draw facts UE5 still needs for material routing:
// [segment:32][tex:15][main:7][blend:2][doubleSided:1]. Runtime blend state and AlphaThreshold are
// animated by FFX and travel as material parameters; animated state in the key churns sections.
// Unattributed draws (segment 0) fall back to shared per-facts sections. Effect draws never reach
// here; they leave the mesh path in FFXEffectDrawCollector.
namespace FFXSceneGroupKey
{
    using EBlendMode = FFXSceneGeometryStream::FDrawRange::EBlendMode;

    inline int64 Make(const FFXSceneGeometryStream::FDrawRange& Draw)
    {
        const uint32 Facts = ((Draw.TextureId + 1) << 16)
                           | (static_cast<uint32>(Draw.MainShader) << 9)
                           | (static_cast<uint32>(Draw.BlendMode) << 7)
                           | ((Draw.bDoubleSided ? 1u : 0u) << 6);
        return (static_cast<int64>(Draw.SegmentId) << 32) | Facts;
    }

    inline int32 SegmentId(int64 GroupKey)
    {
        return static_cast<int32>(GroupKey >> 32);
    }

    inline int32 TextureId(int64 GroupKey)
    {
        return (static_cast<int32>(GroupKey & 0xFFFFFFFF) >> 16) - 1;
    }

    inline bool DoubleSided(int64 GroupKey)
    {
        return (GroupKey & (1 << 6)) != 0;
    }

    inline EBlendMode BlendMode(int64 GroupKey)
    {
        return static_cast<EBlendMode>((GroupKey >> 7) & 3);
    }

    inline EFFXMainShader Main(int64 GroupKey)
    {
        return static_cast<EFFXMainShader>((GroupKey >> 9) & 0x7F);
    }
}
