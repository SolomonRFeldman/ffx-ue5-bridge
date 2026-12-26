#pragma once

#include "CoreMinimal.h"
#include "FFXGenerationalSection.h"
#include "Internationalization/LocKeyFuncs.h"

// Bot: Reads the keyed payloads of the mod's MirrorStoreWriter.cs: a directory, replaced whole on every change, names each
// key's payload section. A payload is mapped only while it is copied. Game thread only.
class FFFXMirrorStoreReader
{
public:
    explicit FFFXMirrorStoreReader(const FString& InName);

    TArray<FString> GetKeys() const;

    // Bot: Re-reads the directory if it was replaced. A published one is never written again, so it reads without a seqlock.
    void Refresh();

    // Bot: The keys whose payload came, was replaced or left since the last call.
    TArray<FString> TakeChanged() { return MoveTemp(Changed); }

    // Bot: False when nothing is under the key.
    bool Copy(const FString& Key, TArray<uint8>& Out);

private:
    struct FPayload
    {
        uint32 Id = 0;
        int32 Length = 0;
    };

    // Bot: By case, as the mod keeps them.
    using FPayloads = TMap<FString, FPayload, FDefaultSetAllocator, FLocKeyMapFuncs<FPayload>>;

    void Relist(const FFXSharedMemoryChannel& Listing);
    bool CopyListed(const FString& Key, TArray<uint8>& Out) const;

    FString Name;
    FFXGenerationalSection Directory;
    bool bFound = false;
    FPayloads Payloads;
    TArray<FString> Changed;
};
