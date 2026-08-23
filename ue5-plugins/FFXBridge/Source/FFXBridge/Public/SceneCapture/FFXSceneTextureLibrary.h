#pragma once

#include "CoreMinimal.h"

class UFFXMirrorTexture;

// Opens FFX's per-material shared textures ("FFX_GPU_Texture_<id>"). Stateless: opened textures
// are UObjects, so the caller must hold them in a UPROPERTY to survive GC. Null = not published
// yet; retry rather than give up.
namespace FFXSceneTextureLibrary
{
    FFXBRIDGE_API UFFXMirrorTexture* OpenSharedTexture(int32 TextureId, UObject* Outer);

    FFXBRIDGE_API UFFXMirrorTexture* OpenSharedTextureByName(const FString& SharedName, UObject* Outer);
}
