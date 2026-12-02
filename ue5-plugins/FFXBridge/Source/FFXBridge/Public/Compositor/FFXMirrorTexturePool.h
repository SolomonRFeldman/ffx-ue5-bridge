#pragma once

#include "CoreMinimal.h"
#include "FFXMirrorTexture.h"
#include "UObject/StrongObjectPtr.h"

// Bot: Game thread. One kind of the mod's shared mirror textures (MirrorTexturePool in the mod), named
// {NameBase}{session}_{entry} and opened as frames first name their entries. A new FFX session's entries replace the
// last one's, and an entry is opened again once a frame names it at another size: the mod remakes it under its name.
class FFXBRIDGE_API FFXMirrorTexturePool
{
public:
    explicit FFXMirrorTexturePool(const TCHAR* InNameBase) : NameBase(InNameBase) {}

    // Bot: Null for a negative entry, or while the entry can't be opened at Size.
    UFFXMirrorTexture* Find(uint32 Session, int32 Entry, FIntPoint Size);

    void Empty();

private:
    const TCHAR* NameBase;
    uint32 Session = 0;
    TArray<TStrongObjectPtr<UFFXMirrorTexture>> Entries;
};
