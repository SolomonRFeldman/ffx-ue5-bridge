#include "Compositor/FFXMirrorTexturePool.h"

#include "SceneCapture/FFXSceneTextureLibrary.h"
#include "UiCapture/FFXFrameLayers.h"

FRHITexture* FFXMirrorTexturePool::Find(const FFXFrameLayerList& Frame, int32 Entry)
{
    return Find(Frame.Session, Frame.Size, Frame.ScreenGeneration, Entry);
}

FRHITexture* FFXMirrorTexturePool::Find(uint32 InSession, const FIntPoint& Size, uint16 Generation, int32 Entry)
{
    if (Entry < 0) return nullptr;

    if (InSession != Session)
    {
        Entries.Empty();
        Session = InSession;
    }

    if (Entries.IsValidIndex(Entry) && Entries[Entry].Texture.IsValid() && Entries[Entry].Generation == Generation)
    {
        return Entries[Entry].Texture;
    }

    FTextureRHIRef Opened = FFXSceneTextureLibrary::OpenSharedTextureRHI(FString::Printf(TEXT("%s%u_%d"), NameBase, Session, Entry));
    if (!Opened.IsValid() || Opened->GetSizeXY() != Size) return nullptr;

    if (Entries.Num() <= Entry) Entries.SetNum(Entry + 1);
    Entries[Entry].Texture = Opened;
    Entries[Entry].Generation = Generation;
    return Entries[Entry].Texture;
}
