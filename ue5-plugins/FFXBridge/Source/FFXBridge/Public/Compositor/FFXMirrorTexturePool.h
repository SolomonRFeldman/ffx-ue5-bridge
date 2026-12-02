#pragma once

#include "CoreMinimal.h"
#include "FFXMirrorTexture.h"
#include "UObject/StrongObjectPtr.h"

struct FFXFrameLayerList;

// Bot: Game thread. One kind of the mod's shared mirror textures (MirrorTexturePool in the mod), named
// {NameBase}{session}_{entry} and opened as frames first name their entries. A new FFX session's entries replace the
// last one's, and an entry is opened again once FFX's size has changed since: the mod remakes it under its name.
class FFXBRIDGE_API FFXMirrorTexturePool
{
public:
    explicit FFXMirrorTexturePool(const TCHAR* InNameBase) : NameBase(InNameBase) {}

    // Bot: Frame's texture Entry; null for a negative entry, or while the entry can't be opened at the frame's size.
    UFFXMirrorTexture* Find(const FFXFrameLayerList& Frame, int32 Entry);

    void Empty();

private:
    struct FOpenedEntry
    {
        TStrongObjectPtr<UFFXMirrorTexture> Texture;
        uint16 ScreenGeneration = 0;
    };

    const TCHAR* NameBase;
    uint32 Session = 0;
    TArray<FOpenedEntry> Entries;
};
