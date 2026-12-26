#include "Channels/FFXGenerationalSectionWriter.h"

namespace
{
    // Bot: The mod's GenerationalSection.cs anchor.
    constexpr int32 OffAnchorLayoutVersion = 0;
    constexpr int32 OffAnchorSession       = 4;
    constexpr int32 OffAnchorGeneration    = 8;
    constexpr int32 AnchorBytes            = 16;
}

FFFXGenerationalSectionWriter::FFFXGenerationalSectionWriter(const FString& InName, uint32 LayoutVersion, uint32 InSession)
    : Name(InName)
    , Session(InSession)
{
    Anchor.Open(*Name, AnchorBytes, true);
    Anchor.WriteUInt32(OffAnchorGeneration, 0);
    Anchor.WriteUInt32(OffAnchorSession, Session);
    Anchor.WriteUInt32(OffAnchorLayoutVersion, LayoutVersion);
}

FFXSharedMemoryChannel* FFFXGenerationalSectionWriter::Replace(int32 Size)
{
    FFXSharedMemoryChannel& Next = Sections[1 - CurrentIndex];
    Next.Close();
    return Next.Open(*FString::Printf(TEXT("%s_%u_%u"), *Name, Session, Generation + 1), Size, true) ? &Next : nullptr;
}

void FFFXGenerationalSectionWriter::Publish()
{
    FPlatformMisc::MemoryBarrier();
    Anchor.WriteUInt32(OffAnchorGeneration, ++Generation);
    Sections[CurrentIndex].Close();
    CurrentIndex = 1 - CurrentIndex;
}
