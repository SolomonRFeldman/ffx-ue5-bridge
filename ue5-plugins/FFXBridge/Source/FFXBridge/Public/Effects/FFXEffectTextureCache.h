#pragma once

#include "CoreMinimal.h"
#include "FFXEffectTextureCache.generated.h"

class UFFXMirrorTexture;

// Bot: Holds the shared textures FFX's effect, backdrop and shadow batches draw with, opened by
// texture id under one FFX session and released once a prune sees an id go unused.
UCLASS()
class FFXBRIDGE_API UFFXEffectTextureCache : public UObject
{
    GENERATED_BODY()

public:
    // Bot: Drops the last FFX session's textures when Session is a new one; texture ids are FFX's per session.
    void Follow(uint32 Session);

    void PruneUnreferenced();

    // Bot: The effect pass binds the texture straight to its own shader, so a prune cannot see the
    // usage through a material. Resolving marks the id live until the next prune - hence Touch.
    UFFXMirrorTexture* Touch(int32 TextureId)
    {
        LiveTextureIds.Add(TextureId);
        return Resolve(TextureId);
    }

private:
    UFFXMirrorTexture* Resolve(int32 TextureId);

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UFFXMirrorTexture>> TexturesByTextureId;

    TSet<int32> LiveTextureIds;

    uint32 Session = 0;
};
