#pragma once

#include "CoreMinimal.h"
#include "FFXMaterials/FFXMainShader.g.h"
#include "SceneCapture/FFXSceneGeometryStream.h"

// Section identity: [tex:15][main:7][blend:2][doubleSided:1][thrq:6]. Runtime blend state is
// deliberately excluded - FFX toggles it for fades. Effect draws never reach here; they leave the
// mesh path in FFXEffectDrawCollector.
namespace FFXSceneGroupKey
{
    using EBlendMode = FFXSceneGeometryStream::FDrawRange::EBlendMode;

    inline int32 Make(const FFXSceneGeometryStream::FDrawRange& Draw)
    {
        const int32 ThresholdQ = FMath::Clamp(FMath::RoundToInt(Draw.AlphaThreshold * 63.0f), 0, 63);
        return ((Draw.TextureId + 1) << 16)
             | (static_cast<int32>(Draw.MainShader) << 9)
             | (static_cast<int32>(Draw.BlendMode) << 7)
             | ((Draw.bDoubleSided ? 1 : 0) << 6)
             | ThresholdQ;
    }

    inline int32 TextureId(int32 GroupKey)
    {
        return (GroupKey >> 16) - 1;
    }

    inline bool DoubleSided(int32 GroupKey)
    {
        return (GroupKey & (1 << 6)) != 0;
    }

    inline EBlendMode BlendMode(int32 GroupKey)
    {
        return static_cast<EBlendMode>((GroupKey >> 7) & 3);
    }

    inline EFFXMainShader Main(int32 GroupKey)
    {
        return static_cast<EFFXMainShader>((GroupKey >> 9) & 0x7F);
    }
}
