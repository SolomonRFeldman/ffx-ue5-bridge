#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"

class UFFXMirrorTexture;

// Bot: Opens FFX's per-material shared textures ("FFX_GPU_Texture_<session>_<id>"). Stateless: opened textures
// are UObjects, so the caller must hold them in a UPROPERTY to survive GC. Null = not published
// yet; retry rather than give up.
namespace FFXSceneTextureLibrary
{
    // Bot: Gamma opens FFX's bytes as-is, for consumers that composite in FFX's own gamma space. Linear
    // takes an sRGB view, for consumers that feed UE5's linear pipeline.
    enum class EColourSpace
    {
        Linear,
        Gamma,
    };

    // Bot: Any thread: the texture itself, for consumers that bind it rather than sample it through a material.
    FFXBRIDGE_API FTextureRHIRef OpenSharedTextureRHI(const FString& SharedName, EColourSpace ColourSpace = EColourSpace::Linear);

    // Bot: The name of an FFX session's shared material texture.
    FFXBRIDGE_API FString SharedTextureName(uint32 Session, int32 TextureId);

    FFXBRIDGE_API UFFXMirrorTexture* OpenSharedTexture(
        uint32 Session, int32 TextureId, UObject* Outer, EColourSpace ColourSpace = EColourSpace::Linear);
}
