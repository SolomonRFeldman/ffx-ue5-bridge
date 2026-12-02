#include "Compositor/FFXMirrorTexturePool.h"

#include "FFXMirrorTexture.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"
#include "UiCapture/FFXFrameLayers.h"

UFFXMirrorTexture* FFXMirrorTexturePool::Find(const FFXFrameLayerList& Frame, int32 Entry)
{
    if (Entry < 0) return nullptr;

    if (Frame.Session != Session)
    {
        Entries.Empty();
        Session = Frame.Session;
    }

    if (Entries.IsValidIndex(Entry) && Entries[Entry].Texture.IsValid() && Entries[Entry].ScreenGeneration == Frame.ScreenGeneration)
    {
        return Entries[Entry].Texture.Get();
    }

    UFFXMirrorTexture* Opened = FFXSceneTextureLibrary::OpenSharedTextureByName(
        FString::Printf(TEXT("%s%u_%d"), NameBase, Session, Entry), GetTransientPackage());
    if (!Opened || Opened->SizeX != Frame.Size.X || Opened->SizeY != Frame.Size.Y) return nullptr;

    if (Entries.Num() <= Entry) Entries.SetNum(Entry + 1);
    Entries[Entry].Texture.Reset(Opened);
    Entries[Entry].ScreenGeneration = Frame.ScreenGeneration;
    return Opened;
}

void FFXMirrorTexturePool::Empty()
{
    Entries.Empty();
    Session = 0;
}
