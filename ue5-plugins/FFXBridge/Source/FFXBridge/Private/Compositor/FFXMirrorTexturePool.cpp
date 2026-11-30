#include "Compositor/FFXMirrorTexturePool.h"

#include "FFXMirrorTexture.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"

UFFXMirrorTexture* FFXMirrorTexturePool::Find(uint32 InSession, int32 Entry)
{
    if (Entry < 0) return nullptr;

    if (InSession != Session)
    {
        Entries.Empty();
        Session = InSession;
    }

    if (Entries.IsValidIndex(Entry) && Entries[Entry].IsValid()) return Entries[Entry].Get();

    UFFXMirrorTexture* Opened = FFXSceneTextureLibrary::OpenSharedTextureByName(
        FString::Printf(TEXT("%s%u_%d"), NameBase, Session, Entry), GetTransientPackage());
    if (!Opened) return nullptr;

    if (Entries.Num() <= Entry) Entries.SetNum(Entry + 1);
    Entries[Entry].Reset(Opened);
    return Opened;
}

void FFXMirrorTexturePool::Empty()
{
    Entries.Empty();
    Session = 0;
}
