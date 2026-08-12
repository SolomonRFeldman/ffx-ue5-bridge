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

    const TCHAR* GetSharedName() const { return SharedName; }

    // The producer publishes each buffer as '<shared name><index>'.
    UFFXMirrorTexture* TryAcquireBuffer(UObject* Outer, int32 BufferIndex) const
    {
        return TryAcquire(Outer, *FString::Printf(TEXT("%s%d"), SharedName, BufferIndex));
    }

private:
    UFFXMirrorTexture* TryAcquire(UObject* Outer, const TCHAR* Name) const;

    const TCHAR* SharedName;
    uint32 Width;
    uint32 Height;
};
