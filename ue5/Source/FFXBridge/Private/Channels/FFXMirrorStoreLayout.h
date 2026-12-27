#pragma once

#include "CoreMinimal.h"

// Bot: The directory of a mirror store, as the mod's MirrorStoreWriter.cs describes it.
namespace FFXMirrorStoreLayout
{
    inline constexpr uint32 Version = 3;

    inline constexpr int32 OffEntryCount = 0;
    inline constexpr int32 OffEntries    = 16;

    inline constexpr int32 EntryPayloadId = 0;
    inline constexpr int32 EntryLength    = 4;
    inline constexpr int32 EntryKeyLength = 8;
    inline constexpr int32 EntryKey       = 12;

    inline FString PayloadName(const FString& Store, uint32 Session, uint32 Id) { return FString::Printf(TEXT("%s_%u_p%u"), *Store, Session, Id); }
}
