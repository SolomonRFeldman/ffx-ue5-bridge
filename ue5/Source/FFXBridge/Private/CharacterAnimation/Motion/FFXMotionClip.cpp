#include "CharacterAnimation/Motion/FFXMotionClip.h"

#include "CharacterAnimation/Skeleton/FFXBoneLocal.h"
#include "Misc/FileHelper.h"

namespace
{
    constexpr uint32 FxmcMagic        = 0x434D5846; // 'FXMC'
    constexpr uint32 FxmcVersion      = 2;
    constexpr int32  FxmcHeaderSize   = 24;
    constexpr int32  RecordHeaderSize = 16;

    constexpr int32  ChannelsPerPair = 32;
    constexpr int32  BitPairBytes    = 8;
    constexpr double ValueScale      = 1.0 / 4096.0;

    template <typename T>
    T ReadAt(TConstArrayView<uint8> Bytes, int64 Offset)
    {
        T Value;
        FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(T));
        return Value;
    }

    int32 SignExtend(int32 Value, int32 Bits)
    {
        const int32 Shift = 32 - Bits;
        return (Value << Shift) >> Shift;
    }
}

// Bot: Reads a channel's stream a run at a time. 0xxxxxxx sets a 7-bit delta, 11xxxxxx yyyyyyyy a 14-bit one, and
// 10nnnnnn keeps the delta for this frame and n more; every frame adds the delta, wrapping at 16 bits.
void FFFXMotionClip::FStreamReader::Advance(const TArray<uint8>& Bytes, int32 Frames)
{
    while (Frames > 0)
    {
        if (Run > 0)
        {
            const int32 Steps = FMath::Min<int32>(Run, Frames);
            Value  = static_cast<int16>(Value + Delta * Steps);
            Run    = static_cast<uint8>(Run - Steps);
            Frames -= Steps;
            continue;
        }

        const uint8 Lead = Bytes[Cursor++];
        if ((Lead & 0xC0) == 0x80)
        {
            Run = Lead & 0x3F;
        }
        else if (Lead & 0x80)
        {
            Delta = static_cast<int16>(SignExtend((int32(Bytes[Cursor++]) << 6) | (Lead & 0x3F), 14));
        }
        else
        {
            Delta = static_cast<int16>(SignExtend(Lead, 7));
        }

        Value = static_cast<int16>(Value + Delta);
        --Frames;
    }
}

void FFFXMotionClip::Read(TConstArrayView<uint8> InRecord, FFFXMotionClip& Out)
{
    Out.Record     = TArray<uint8>(InRecord);
    Out.FrameCount = ReadAt<int16>(InRecord, 0x00);
    Out.BoneCount  = ReadAt<int16>(InRecord, 0x02);
    const int64 BitsOffset = ReadAt<uint32>(InRecord, 0x08);

    Out.Channels.SetNum(Out.BoneCount * ChannelsPerBone);
    Out.Checkpoints.Reset();

    int64 Cursor = ReadAt<uint32>(InRecord, 0x0C);
    for (int32 Index = 0; Index < Out.Channels.Num(); ++Index)
    {
        FChannel& Channel = Out.Channels[Index];
        const uint64 Pair = ReadAt<uint64>(InRecord, BitsOffset + Index / ChannelsPerPair * BitPairBytes);
        Channel.Type = static_cast<EChannelType>((Pair >> (Index % ChannelsPerPair * 2)) & 3);

        switch (Channel.Type)
        {
        case EChannelType::Zero:
        case EChannelType::One:
            break;

        case EChannelType::Constant:
            Channel.Constant = ReadAt<int16>(InRecord, Cursor);
            Cursor += sizeof(int16);
            break;

        case EChannelType::Stream:
        {
            const int16 StreamBytes = ReadAt<int16>(InRecord, Cursor);
            Out.IndexStream(int32(Cursor + sizeof(int16)), Channel);
            Cursor += StreamBytes / 2 * 2;
            break;
        }
        }
    }
}

// Bot: Checkpoint n holds the reader as it stands having read frame n * CheckpointFrames.
void FFFXMotionClip::IndexStream(int32 StreamStart, FChannel& Channel)
{
    Channel.FirstCheckpoint = Checkpoints.Num();

    FStreamReader Reader;
    Reader.Cursor = StreamStart;
    for (int32 Frame = 0; Frame < FrameCount; Frame += CheckpointFrames)
    {
        Reader.Advance(Record, Frame == 0 ? 1 : CheckpointFrames);
        Checkpoints.Add(Reader);
    }
}

float FFFXMotionClip::ChannelValue(int32 Frame, int32 Index) const
{
    const FChannel& Channel = Channels[Index];
    switch (Channel.Type)
    {
    case EChannelType::One:      return 1.0f;
    case EChannelType::Constant: return float(Channel.Constant * ValueScale);
    case EChannelType::Stream:
    {
        FStreamReader Reader = Checkpoints[Channel.FirstCheckpoint + Frame / CheckpointFrames];
        Reader.Advance(Record, Frame % CheckpointFrames);
        return float(Reader.Value * ValueScale);
    }
    default:                     return 0.0f;
    }
}

bool FFFXMotionClip::LoadFile(const FString& Path, FFFXMotionClip& Out, FString& Error)
{
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *Path))
    {
        Error = FString::Printf(TEXT("no clip dump %s"), *Path);
        return false;
    }

    if (Bytes.Num() < FxmcHeaderSize || ReadAt<uint32>(Bytes, 0) != FxmcMagic || ReadAt<uint32>(Bytes, 4) != FxmcVersion
        || ReadAt<int32>(Bytes, 20) < RecordHeaderSize || Bytes.Num() < FxmcHeaderSize + ReadAt<int32>(Bytes, 20))
    {
        Error = FString::Printf(TEXT("%s is not an FXMC v%u dump"), *Path, FxmcVersion);
        return false;
    }

    Read(TConstArrayView<uint8>(Bytes.GetData() + FxmcHeaderSize, ReadAt<int32>(Bytes, 20)), Out);
    Out.GlobalMotionId = ReadAt<int32>(Bytes, 12);
    return true;
}

FMatrix FFFXMotionClip::LocalMatrix(int32 Frame, int32 Bone, double TranslationFactor) const
{
    float Channel[ChannelsPerBone];
    for (int32 Index = 0; Index < ChannelsPerBone; ++Index) Channel[Index] = ChannelValue(Frame, Bone * ChannelsPerBone + Index);

    const double ToUnits = 4096.0 * TranslationFactor;

    return FFXBoneLocal::Compose(
        FVector(Channel[0], Channel[1], Channel[2]) * UE_DOUBLE_TWO_PI,
        FVector(Channel[3], Channel[4], Channel[5]) * ToUnits,
        FVector(Channel[6], Channel[7], Channel[8]));
}
