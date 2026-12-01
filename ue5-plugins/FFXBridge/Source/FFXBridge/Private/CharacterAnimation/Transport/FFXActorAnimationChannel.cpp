#include "CharacterAnimation/Transport/FFXActorAnimationChannel.h"

namespace
{
    const TCHAR*     AnimationAnchorName    = TEXT("FFX_UE5_ActorAnimation");
    constexpr uint32 AnimationLayoutVersion = 7;

    constexpr int32 OffTick                = 0;
    constexpr int32 OffAnimationActorCount = 4;
    constexpr int32 OffRecords             = 16;
    constexpr int32 RecordStride           = 80;

    constexpr int32 RecVersion      = 0;
    constexpr int32 RecModelId      = 4;
    constexpr int32 RecClipIndex    = 6;
    constexpr int32 RecStartFrame   = 8;
    constexpr int32 RecEndFrame     = 12;
    constexpr int32 RecLoopMode     = 16;
    constexpr int32 RecBlendFrames  = 18;
    constexpr int32 RecMotionId     = 20;
    constexpr int32 RecShownTick    = 24;
    constexpr int32 RecShownFrame   = 28;
    constexpr int32 RecShownStep    = 32;
    constexpr int32 RecKeyLength    = 44;
    constexpr int32 RecKey          = 48;
    constexpr int32 RecKeyCapacity  = RecordStride - RecKey;

    // Bot: FFX keeps clip frames as fixed point, frame << 8.
    constexpr float FixedFramesPerFrame = 256.0f;
}

FFXActorAnimationChannel::FFXActorAnimationChannel()
    : Section(AnimationAnchorName, AnimationLayoutVersion)
{
}

uint32 FFXActorAnimationChannel::ReadTick() const
{
    return Section.Current().ReadUInt32(OffTick);
}

void FFXActorAnimationChannel::ReadSlots(TArray<FFFXActorClipRecord>& Out) const
{
    const FFXSharedMemoryChannel& Channel = Section.Current();

    Out.Reset();
    Out.SetNum(static_cast<int32>(Channel.ReadUInt32(OffAnimationActorCount)));
    for (int32 Slot = 0; Slot < Out.Num(); ++Slot)
    {
        const int32 At = OffRecords + Slot * RecordStride;
        FFFXActorClipStart& Start = Out[Slot].Start;
        FFFXActorClipShown& Shown = Out[Slot].Shown;

        Start.Version = Channel.ReadUInt32(At + RecVersion);
        if (Start.Version == 0) continue;

        Start.ModelId     = Channel.ReadUInt16(At + RecModelId);
        Start.ClipIndex   = Channel.ReadInt16(At + RecClipIndex);
        Start.StartFrame  = static_cast<int32>(Channel.ReadUInt32(At + RecStartFrame));
        Start.EndFrame    = static_cast<int32>(Channel.ReadUInt32(At + RecEndFrame));
        Start.LoopMode    = Channel.ReadInt16(At + RecLoopMode);
        Start.BlendFrames = Channel.ReadInt16(At + RecBlendFrames);
        Start.MotionId    = static_cast<int32>(Channel.ReadUInt32(At + RecMotionId));

        const int32 KeyLength = FMath::Min<int32>(Channel.ReadByte(At + RecKeyLength), RecKeyCapacity);
        ANSICHAR Key[RecKeyCapacity + 1] = {};
        Channel.ReadBytes(At + RecKey, reinterpret_cast<uint8*>(Key), KeyLength);
        Start.BankKey = ANSI_TO_TCHAR(Key);

        Shown.Tick  = Channel.ReadUInt32(At + RecShownTick);
        Shown.Frame = static_cast<int32>(Channel.ReadUInt32(At + RecShownFrame)) / FixedFramesPerFrame;
        Shown.Step  = static_cast<int32>(Channel.ReadUInt32(At + RecShownStep)) / FixedFramesPerFrame;
    }
}
