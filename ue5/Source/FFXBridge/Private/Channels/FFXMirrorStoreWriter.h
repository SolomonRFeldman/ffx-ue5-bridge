#pragma once

#include "Channels/FFXGenerationalSectionWriter.h"
#include "Internationalization/LocKeyFuncs.h"

// Bot: Keyed payloads in shared memory for the mod's MirrorStoreReader.cs. Each payload has its own section; a directory of
// every key, replaced whole on Commit, names the current ones. Game thread only.
class FFFXMirrorStoreWriter
{
public:
    FFFXMirrorStoreWriter(const FString& InName, uint32 InSession);

    // Bot: False when there is no room for it, and the one before stays.
    bool Publish(const FString& Key, TConstArrayView<uint8> Bytes);
    void Withdraw(const FString& Key);

    // Bot: Lists the payloads as they now stand in a new directory, then frees those it no longer lists. False when there is
    // no room for it.
    bool Commit();

private:
    struct FPayload
    {
        uint32 Id = 0;
        int32 Length = 0;
        FFXSharedMemoryChannel Section;
    };

    bool Unlist(const FString& Key);

    FString Name;
    uint32 Session;
    FFFXGenerationalSectionWriter Directory;
    TMap<FString, TUniquePtr<FPayload>, FDefaultSetAllocator, FLocKeyMapFuncs<TUniquePtr<FPayload>>> Payloads;
    TArray<TUniquePtr<FPayload>> Unlisted;

    // Bot: Starts elsewhere each time, as the reader tells a replaced piece by its id.
    uint32 LastPayloadId;

    // Bot: From the start, so the empty directory is committed too.
    bool bChanged = true;
};
