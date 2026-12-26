#pragma once

#include "CoreMinimal.h"
#include "FFXGenerationalSection.h"
#include "Internationalization/LocKeyFuncs.h"

// Bot: Reads keyed payloads kept by the mod's MirrorStore.cs: a directory, replaced whole on every change, names
// each key's payload section. Game thread only.
class FFXMirrorStore
{
public:
    explicit FFXMirrorStore(const FString& InName);

    // Bot: False until the mod has created the store.
    bool Open();

    // Bot: Re-reads the directory if the mod has replaced it.
    void Refresh();

    // Bot: Every key mirrored as of the last refresh.
    TArray<FString> GetKeys() const;

    // Bot: A number that changes whenever Key's payload is replaced; 0 when Key is not mirrored.
    uint32 GetVersion(const FString& Key) const;

    // Bot: Refreshes when Key is not yet known or its payload was replaced since. False when Key is not mirrored.
    bool Copy(const FString& Key, TArray<uint8>& Out);

private:
    struct FPayload
    {
        uint32 Id = 0;
        uint32 Length = 0;
    };

    // Bot: By case, as the mod keeps them.
    using TPayloads = TMap<FString, FPayload, FDefaultSetAllocator, FLocKeyMapFuncs<FPayload>>;

    bool CopyListed(const FString& Key, TArray<uint8>& Out) const;

    FString Name;
    FFXGenerationalSection Directory;
    TPayloads Payloads;
};
