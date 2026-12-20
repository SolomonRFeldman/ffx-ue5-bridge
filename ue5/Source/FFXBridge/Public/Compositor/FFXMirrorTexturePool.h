#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"

struct FFXFrameLayerList;

// Bot: Render thread. One kind of the mod's shared mirror textures (MirrorTexturePool in the mod), named
// {NameBase}{session}_{entry} and opened as frames first name their entries. A new FFX session's entries replace the
// last one's, and an entry is opened again once FFX's size has changed since: the mod remakes it under its name.
class FFXBRIDGE_API FFXMirrorTexturePool
{
public:
    explicit FFXMirrorTexturePool(const TCHAR* InNameBase) : NameBase(InNameBase) {}

    // Bot: Frame's texture Entry; null for a negative entry, or while the entry can't be opened at the frame's size.
    FRHITexture* Find(const FFXFrameLayerList& Frame, int32 Entry);

    // Bot: The same, of a pool whose entries aren't the frame's size. Generation counts Size's changes.
    FRHITexture* Find(uint32 InSession, const FIntPoint& Size, uint16 Generation, int32 Entry);

private:
    struct FOpenedEntry
    {
        FTextureRHIRef Texture;
        uint16 Generation = 0;
    };

    const TCHAR* NameBase;
    uint32 Session = 0;
    TArray<FOpenedEntry> Entries;
};
