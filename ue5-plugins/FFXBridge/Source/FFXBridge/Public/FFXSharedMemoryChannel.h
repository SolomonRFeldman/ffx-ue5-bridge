#pragma once

#include "CoreMinimal.h"

// Bot: A named shared memory section shared with the mod's SharedMemoryChannel.cs; both sides create-or-open it.
class FFXBRIDGE_API FFXSharedMemoryChannel
{
public:
    FFXSharedMemoryChannel() = default;
    ~FFXSharedMemoryChannel() { Close(); }

    FFXSharedMemoryChannel(const FFXSharedMemoryChannel&) = delete;
    FFXSharedMemoryChannel& operator=(const FFXSharedMemoryChannel&) = delete;

    bool Open(const TCHAR* Name, int32 Size, bool bWritable);

    // Bot: Read-only, and only a section that already exists; false, silently, when it does not.
    bool OpenExisting(const TCHAR* Name, int32 Size);
    void Close();

    bool IsOpen() const { return MappedPtr != nullptr; }

    uint8  ReadByte(int32 Offset) const { return IsOpen() ? *At(Offset) : 0; }
    int16  ReadInt16(int32 Offset) const { return IsOpen() ? *reinterpret_cast<const int16*>(At(Offset)) : 0; }
    uint16 ReadUInt16(int32 Offset) const { return IsOpen() ? *reinterpret_cast<const uint16*>(At(Offset)) : 0; }
    uint32 ReadUInt32(int32 Offset) const { return IsOpen() ? *reinterpret_cast<const uint32*>(At(Offset)) : 0; }
    float  ReadFloat(int32 Offset) const { return IsOpen() ? *reinterpret_cast<const float*>(At(Offset)) : 0.0f; }
    void   ReadBytes(int32 Offset, uint8* Dest, int32 Count) const { if (IsOpen()) FMemory::Memcpy(Dest, At(Offset), Count); }
    const uint8* BytesAt(int32 Offset) const { check(IsOpen()); return At(Offset); }

    void WriteUInt32(int32 Offset, uint32 Value) { if (IsOpen()) *reinterpret_cast<uint32*>(At(Offset)) = Value; }
    void WriteUInt16(int32 Offset, uint16 Value) { if (IsOpen()) *reinterpret_cast<uint16*>(At(Offset)) = Value; }
    void WriteInt64(int32 Offset, int64 Value) { if (IsOpen()) *reinterpret_cast<int64*>(At(Offset)) = Value; }
    void WriteFloat(int32 Offset, float Value) { if (IsOpen()) *reinterpret_cast<float*>(At(Offset)) = Value; }
    void WriteBytes(int32 Offset, const uint8* Src, int32 Count) { if (IsOpen()) FMemory::Memcpy(At(Offset), Src, Count); }

private:
    uint8* At(int32 Offset) const { return static_cast<uint8*>(MappedPtr) + Offset; }

    void* MappedPtr = nullptr;
    void* Handle = nullptr;
};
