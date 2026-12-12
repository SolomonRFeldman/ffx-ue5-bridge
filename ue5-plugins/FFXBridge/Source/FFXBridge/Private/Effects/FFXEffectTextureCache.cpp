#include "Effects/FFXEffectTextureCache.h"

#include "SceneCapture/FFXSceneTextureLibrary.h"

void FFXEffectTextureCache::Follow(uint32 InSession)
{
    if (InSession == Session) return;

    TexturesByTextureId.Empty();
    LiveTextureIds.Reset();
    Session = InSession;
}

void FFXEffectTextureCache::PruneUnreferenced()
{
    for (auto Held = TexturesByTextureId.CreateIterator(); Held; ++Held)
    {
        if (!LiveTextureIds.Contains(Held.Key())) Held.RemoveCurrent();
    }
    LiveTextureIds.Reset();
}

FTextureRHIRef FFXEffectTextureCache::Touch(int32 TextureId)
{
    if (TextureId < 0) return nullptr;

    LiveTextureIds.Add(TextureId);
    if (const FTextureRHIRef* Held = TexturesByTextureId.Find(TextureId)) return *Held;

    FTextureRHIRef Opened = FFXSceneTextureLibrary::OpenSharedTextureRHI(
        FFXSceneTextureLibrary::SharedTextureName(Session, TextureId), FFXSceneTextureLibrary::EColourSpace::Gamma);
    if (Opened.IsValid()) TexturesByTextureId.Add(TextureId, Opened);
    return Opened;
}
