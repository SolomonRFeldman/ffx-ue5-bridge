#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"

// Bot: Render thread. Holds the shared textures FFX's effect, backdrop and shadow batches draw with, opened by
// texture id under one FFX session and released once a prune sees an id go unused.
class FFXBRIDGE_API FFXEffectTextureCache
{
public:
    // Bot: Drops the last FFX session's textures when Session is a new one; texture ids are FFX's per session.
    void Follow(uint32 Session);

    void PruneUnreferenced();

    // Bot: Marks the texture live until the next prune; null until FFX shares it.
    FTextureRHIRef Touch(int32 TextureId);

private:
    TMap<int32, FTextureRHIRef> TexturesByTextureId;

    TSet<int32> LiveTextureIds;

    uint32 Session = 0;
};
