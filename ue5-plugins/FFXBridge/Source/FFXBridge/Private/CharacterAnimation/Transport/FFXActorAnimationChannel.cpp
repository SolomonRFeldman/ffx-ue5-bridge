#include "CharacterAnimation/Transport/FFXActorAnimationChannel.h"

namespace
{
    const TCHAR*     AnchorName      = TEXT("FFX_UE5_ActorAnimation");
    constexpr uint32 LayoutVersion   = 4;
    constexpr int32  MaxReadAttempts = 4;

    constexpr int32 OffTick       = 0;
    constexpr int32 OffActorCount = 4;
    constexpr int32 OffRecords    = 16;
    constexpr int32 RecordStride  = 64;

    constexpr int32 RecVersion     = 0;
    constexpr int32 RecStartTick   = 4;
    constexpr int32 RecModelId     = 8;
    constexpr int32 RecClipIndex   = 10;
    constexpr int32 RecStartFrame  = 12;
    constexpr int32 RecEndFrame    = 16;
    constexpr int32 RecLoopMode    = 20;
    constexpr int32 RecBlendFrames = 22;
    constexpr int32 RecMotionId    = 24;
    constexpr int32 RecKeyLength   = 28;
    constexpr int32 RecKey         = 32;
    constexpr int32 RecKeyCapacity = RecordStride - RecKey;
}

FFXActorAnimationChannel::FFXActorAnimationChannel()
    : Section(AnchorName, LayoutVersion)
{
}

uint32 FFXActorAnimationChannel::ReadTick() const
{
    return Section.Current().ReadUInt32(OffTick);
}

bool FFXActorAnimationChannel::ReadSlot(int32 Slot, FFFXActorClipStart& Out) const
{
    check(Slot >= 0);

    const FFXSharedMemoryChannel& Channel = Section.Current();
    if (Slot >= static_cast<int32>(Channel.ReadUInt32(OffActorCount))) return false;

    const int32 At = OffRecords + Slot * RecordStride;

    for (int32 Attempt = 0; Attempt < MaxReadAttempts; ++Attempt)
    {
        const uint32 Before = Channel.ReadUInt32(At + RecVersion);
        if (Before == 0) return false;
        if (Before & 1) continue;

        FPlatformMisc::MemoryBarrier();

        Out.Version     = Before;
        Out.StartTick   = Channel.ReadUInt32(At + RecStartTick);
        Out.ModelId     = Channel.ReadUInt16(At + RecModelId);
        Out.ClipIndex   = Channel.ReadInt16(At + RecClipIndex);
        Out.StartFrame  = static_cast<int32>(Channel.ReadUInt32(At + RecStartFrame));
        Out.EndFrame    = static_cast<int32>(Channel.ReadUInt32(At + RecEndFrame));
        Out.LoopMode    = Channel.ReadInt16(At + RecLoopMode);
        Out.BlendFrames = Channel.ReadInt16(At + RecBlendFrames);
        Out.MotionId    = static_cast<int32>(Channel.ReadUInt32(At + RecMotionId));

        const int32 KeyLength = FMath::Min<int32>(Channel.ReadByte(At + RecKeyLength), RecKeyCapacity);
        ANSICHAR Key[RecKeyCapacity + 1] = {};
        Channel.ReadBytes(At + RecKey, reinterpret_cast<uint8*>(Key), KeyLength);
        Out.BankKey = ANSI_TO_TCHAR(Key);

        FPlatformMisc::MemoryBarrier();

        if (Channel.ReadUInt32(At + RecVersion) == Before) return true;
    }
    return false;
}
