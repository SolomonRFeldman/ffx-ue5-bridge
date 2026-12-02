#include "Compositor/FFXMirrorTexturePool.h"

#include "FFXMirrorTexture.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"

namespace
{
    bool IsSized(const UFFXMirrorTexture& Texture, FIntPoint Size)
    {
        return Texture.SizeX == Size.X && Texture.SizeY == Size.Y;
    }
}

UFFXMirrorTexture* FFXMirrorTexturePool::Find(uint32 InSession, int32 Entry, FIntPoint Size)
{
    if (Entry < 0) return nullptr;

    if (InSession != Session)
    {
        Entries.Empty();
        Session = InSession;
    }

    if (Entries.IsValidIndex(Entry) && Entries[Entry].IsValid() && IsSized(*Entries[Entry], Size)) return Entries[Entry].Get();

    UFFXMirrorTexture* Opened = FFXSceneTextureLibrary::OpenSharedTextureByName(
        FString::Printf(TEXT("%s%u_%d"), NameBase, Session, Entry), GetTransientPackage());
    if (!Opened || !IsSized(*Opened, Size)) return nullptr;

    if (Entries.Num() <= Entry) Entries.SetNum(Entry + 1);
    Entries[Entry].Reset(Opened);
    return Opened;
}

void FFXMirrorTexturePool::Empty()
{
    Entries.Empty();
    Session = 0;
}
