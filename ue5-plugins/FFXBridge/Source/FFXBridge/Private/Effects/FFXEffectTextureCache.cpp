#include "Effects/FFXEffectTextureCache.h"

#include "FFXMirrorTexture.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"

void UFFXEffectTextureCache::PruneUnreferenced()
{
    TSet<int32> Live = MoveTemp(LiveTextureIds);
    LiveTextureIds.Reset();

    TArray<int32> StaleTextureIds;
    for (const TPair<int32, TObjectPtr<UFFXMirrorTexture>>& Held : TexturesByTextureId)
    {
        if (!Live.Contains(Held.Key))
        {
            StaleTextureIds.Add(Held.Key);
        }
    }
    for (int32 TextureId : StaleTextureIds)
    {
        TexturesByTextureId.Remove(TextureId);
    }
}

UFFXMirrorTexture* UFFXEffectTextureCache::Resolve(int32 TextureId)
{
    if (TextureId == INDEX_NONE) return nullptr;

    if (TObjectPtr<UFFXMirrorTexture>* Held = TexturesByTextureId.Find(TextureId))
    {
        return Held->Get();
    }

    UFFXMirrorTexture* Opened = FFXSceneTextureLibrary::OpenSharedTexture(
        TextureId, this, FFXSceneTextureLibrary::EColourSpace::Gamma);
    if (Opened)
    {
        TexturesByTextureId.Add(TextureId, Opened);
    }
    return Opened;
}
