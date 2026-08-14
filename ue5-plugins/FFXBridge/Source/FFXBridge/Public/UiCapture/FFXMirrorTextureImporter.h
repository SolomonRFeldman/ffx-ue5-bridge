#pragma once

#include "CoreMinimal.h"
#include "FFXMirrorTexture.h"

// Wraps one of the mod's shared textures as a UFFXMirrorTexture. Name and size are agreed with the
// producer rather than transmitted, so they must match it exactly.
class FFXMirrorTextureImporter
{
public:
    FFXMirrorTextureImporter(const TCHAR* InSharedName, uint32 InWidth, uint32 InHeight)
        : SharedName(InSharedName), Width(InWidth), Height(InHeight)
    {
    }

    UFFXMirrorTexture* TryAcquire(UObject* Outer) const;

private:
    const TCHAR* SharedName;
    uint32 Width;
    uint32 Height;
};
