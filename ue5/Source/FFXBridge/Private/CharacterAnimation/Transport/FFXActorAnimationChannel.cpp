#include "CharacterAnimation/Transport/FFXActorAnimationChannel.h"

namespace
{
    const TCHAR*     AnimationAnchorName    = TEXT("FFX_UE5_ActorAnimation");
    constexpr uint32 AnimationLayoutVersion = 11;

    constexpr int32 OffTick                = 0;
    constexpr int32 OffAnimationActorCount = 4;
    constexpr int32 OffRecords             = 16;
    constexpr int32 AnimationRecordStride           = 112;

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
    constexpr int32 RecMotionOffset = 36;
    constexpr int32 RecMotionFrames = 40;
    constexpr int32 RecKeyLength    = 44;
    constexpr int32 RecKey          = 48;
    constexpr int32 RecKeyCapacity  = 32;

    constexpr int32 RecBabbleVersion        = 80;
    constexpr int32 RecBabbleStartTick      = 84;
    constexpr int32 RecBabbleOffset         = 88;
    constexpr int32 RecBabbleScriptLength   = 92;
    constexpr int32 RecTalking              = 93;
    constexpr int32 RecBabbleScript         = 96;
    constexpr int32 RecBabbleScriptCapacity = AnimationRecordStride - RecBabbleScript;

    // Bot: FFX keeps clip frames as fixed point, frame << 8.
    constexpr float FixedFramesPerFrame = 256.0f;

    template <int32 Capacity>
    FString ReadName(const FFXSharedMemoryChannel& Channel, int32 LengthAt, int32 NameAt)
    {
        ANSICHAR Name[Capacity + 1] = {};
        Channel.ReadBytes(NameAt, reinterpret_cast<uint8*>(Name), FMath::Min<int32>(Channel.ReadByte(LengthAt), Capacity));
        return ANSI_TO_TCHAR(Name);
    }

    FFFXActorBabble ReadBabble(const FFXSharedMemoryChannel& Channel, int32 At)
    {
        FFFXActorBabble Babble;
        Babble.Version   = Channel.ReadUInt32(At + RecBabbleVersion);
        Babble.StartTick = Channel.ReadUInt32(At + RecBabbleStartTick);
        Babble.bTalking  = Channel.ReadByte(At + RecTalking) != 0;
        if (Babble.Version != 0)
        {
            Babble.Site = FString::Printf(TEXT("%s/%u"), *ReadName<RecBabbleScriptCapacity>(Channel, At + RecBabbleScriptLength, At + RecBabbleScript),
                                          Channel.ReadUInt32(At + RecBabbleOffset));
        }
        return Babble;
    }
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
        const int32 At = OffRecords + Slot * AnimationRecordStride;
        FFFXActorClipStart& Start = Out[Slot].Start;
        FFFXActorClipShown& Shown = Out[Slot].Shown;

        Out[Slot].Babble = ReadBabble(Channel, At);

        Start.Version = Channel.ReadUInt32(At + RecVersion);
        if (Start.Version == 0) continue;

        Start.ModelId     = Channel.ReadUInt16(At + RecModelId);
        Start.ClipIndex   = Channel.ReadInt16(At + RecClipIndex);
        Start.StartFrame  = static_cast<int32>(Channel.ReadUInt32(At + RecStartFrame));
        Start.EndFrame    = static_cast<int32>(Channel.ReadUInt32(At + RecEndFrame));
        Start.LoopMode    = Channel.ReadInt16(At + RecLoopMode);
        Start.BlendFrames = Channel.ReadInt16(At + RecBlendFrames);
        Start.MotionId    = static_cast<int32>(Channel.ReadUInt32(At + RecMotionId));
        Start.MotionOffset = static_cast<int32>(Channel.ReadUInt32(At + RecMotionOffset));
        Start.MotionFrames = static_cast<int32>(Channel.ReadUInt32(At + RecMotionFrames));

        Start.BankKey     = ReadName<RecKeyCapacity>(Channel, At + RecKeyLength, At + RecKey);

        Shown.Tick  = Channel.ReadUInt32(At + RecShownTick);
        Shown.Frame = static_cast<int32>(Channel.ReadUInt32(At + RecShownFrame)) / FixedFramesPerFrame;
        Shown.Step  = static_cast<int32>(Channel.ReadUInt32(At + RecShownStep)) / FixedFramesPerFrame;
    }
}
