#pragma once

#include "CoreMinimal.h"
#include "FFXMirrorTexture.h"
#include "UObject/StrongObjectPtr.h"

// Bot: Game thread. One kind of the mod's shared mirror textures (MirrorTexturePool in the mod), named
// {NameBase}{session}_{entry} and opened as frames first name their entries. A new FFX session's entries replace the
// last one's.
class FFXBRIDGE_API FFXMirrorTexturePool
{
public:
    explicit FFXMirrorTexturePool(const TCHAR* InNameBase) : NameBase(InNameBase) {}

    // Bot: Null for a negative entry, or while the entry can't be opened.
    UFFXMirrorTexture* Find(uint32 Session, int32 Entry);

    void Empty();

private:
    const TCHAR* NameBase;
    uint32 Session = 0;
    TArray<TStrongObjectPtr<UFFXMirrorTexture>> Entries;
};
