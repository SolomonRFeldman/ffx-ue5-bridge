#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

template <typename T>
T FFXReadUnaligned(const uint8* Bytes, int32 Offset)
{
    T Value;
    FMemory::Memcpy(&Value, Bytes + Offset, sizeof(T));
    return Value;
}

// Bot: Reads one of the mod's effect channels (BattleEffectChannel.cs, FieldEffectInstanceChannel.cs,
// SpellCastChannel.cs) in place. They start with layout version u32 and record count u32, and are only read while FFX
// waits at the frame gate (UFFXBridgeComponent::IsFrameFresh), which FFXFrameClock's heartbeat holds it at through any
// UE5 hitch, so nothing writes them during a read.
class FFXBRIDGE_API FFXEffectChannelReader
{
public:
    FFXEffectChannelReader(const TCHAR* InSectionName, int32 InSectionSize);

    // Bot: False until the mod has opened the section and written its layout.
    bool IsPublished();

    uint32 Layout() const { return ReadAt<uint32>(OffLayout); }
    uint32 Count() const { return ReadAt<uint32>(OffCount); }

    template <typename T>
    T ReadAt(int32 Offset) const { return FFXReadUnaligned<T>(Section.BytesAt(0), Offset); }

    const uint8* BytesAt(int32 Offset) const { return Section.BytesAt(Offset); }

private:
    static constexpr int32 OffLayout = 0;
    static constexpr int32 OffCount  = 4;

    const TCHAR* SectionName;
    int32 SectionSize;
    FFXSharedMemoryChannel Section;
};
