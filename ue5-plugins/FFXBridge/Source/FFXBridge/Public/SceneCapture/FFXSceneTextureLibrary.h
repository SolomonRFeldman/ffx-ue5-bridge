#pragma once

#include "CoreMinimal.h"

class UFFXMirrorTexture;

// Opens FFX's per-material shared textures ("FFX_GPU_Texture_<session>_<id>"). Stateless: opened textures
// are UObjects, so the caller must hold them in a UPROPERTY to survive GC. Null = not published
// yet; retry rather than give up.
namespace FFXSceneTextureLibrary
{
    // Gamma opens FFX's bytes as-is, for consumers that composite in FFX's own gamma space. Linear
    // takes an sRGB view, for consumers that feed UE5's linear pipeline.
    enum class EColourSpace
    {
        Linear,
        Gamma,
    };

    FFXBRIDGE_API UFFXMirrorTexture* OpenSharedTexture(
        uint32 Session, int32 TextureId, UObject* Outer, EColourSpace ColourSpace = EColourSpace::Linear);

    FFXBRIDGE_API UFFXMirrorTexture* OpenSharedTextureByName(
        const FString& SharedName, UObject* Outer, EColourSpace ColourSpace = EColourSpace::Linear);
}
