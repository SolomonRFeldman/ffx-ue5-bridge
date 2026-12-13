#pragma once

#include "CoreMinimal.h"
#include "FFXGenerationalSection.h"

// Bot: Reads keyed payloads kept by the mod's MirrorStore.cs: a directory, replaced whole on every change, names
// each key's payload section. Keys that leave (withdrawn, replaced, or the game restarted) are collected for
// TakeLeft. Game thread only.
class FFXBRIDGE_API FFXMirrorStore
{
public:
    explicit FFXMirrorStore(const TCHAR* InName);

    // Bot: False until the mod has created the store.
    bool Open();
    const TCHAR* GetName() const { return Name; }

    // Bot: Re-reads the directory if the mod has replaced it; true when it had.
    bool Refresh();

    // Bot: Every key mirrored as of the last refresh.
    TArray<FString> GetKeys() const;

    // Bot: The shared memory section holding Key's payload, for reading off the game thread; false when Key is not
    // mirrored.
    bool Locate(const FString& Key, FString& OutSectionName, int32& OutLength) const;

    // Bot: Every key that left since the last call.
    TArray<FString> TakeLeft();

    // Bot: Refreshes first when Key is not yet known. False when Key is not mirrored, or its payload was
    // withdrawn before it could be opened.
    bool Copy(const FString& Key, TArray<uint8>& Out);

    // Bot: Copies a payload Locate found, on any thread. False when its key left before it could be opened.
    static bool ReadSection(const FString& SectionName, int32 Length, TArray<uint8>& Out);

private:
    struct FPayload
    {
        uint32 Id = 0;
        uint32 Length = 0;
    };

    const TCHAR* Name;
    FFXGenerationalSection Directory;
    TMap<FString, FPayload> Payloads;
    TArray<FString> Left;
};
