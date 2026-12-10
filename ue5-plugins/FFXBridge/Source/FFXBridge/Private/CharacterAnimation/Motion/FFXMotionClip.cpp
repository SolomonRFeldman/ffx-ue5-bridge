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

    enum class EFfxChannelType : uint8 { Zero = 0, One = 1, Constant = 2, Stream = 3 };

    template <typename T>
    T Read(TConstArrayView<uint8> Bytes, int64 Offset)
    {
        T Value;
        FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(T));
        return Value;
    }

    EFfxChannelType ChannelType(TConstArrayView<uint8> Record, int64 BitsOffset, int32 Channel)
    {
        const uint64 Pair = Read<uint64>(Record, BitsOffset + Channel / ChannelsPerPair * BitPairBytes);
        return static_cast<EFfxChannelType>((Pair >> (Channel % ChannelsPerPair * 2)) & 3);
    }

    int32 SignExtend(int32 Value, int32 Bits)
    {
        const int32 Shift = 32 - Bits;
        return (Value << Shift) >> Shift;
    }

    // Bot: A channel's stream is per-frame deltas. 0xxxxxxx sets a 7-bit delta, 11xxxxxx yyyyyyyy a 14-bit one, and
    // 10nnnnnn keeps the delta for this frame and n more. Frame 0 is the state after the first step.
    void DecodeStream(TConstArrayView<uint8> Record, int64 Cursor, FFFXMotionClip& Clip, int32 Channel)
    {
        int32 Run = 0, Delta = 0;
        int16 Value = 0;

        for (int32 Frame = 0; Frame < Clip.FrameCount; ++Frame)
        {
            if (Run == 0)
            {
                const uint8 Lead = Record[Cursor++];
                if ((Lead & 0xC0) == 0x80)
                {
                    Run = Lead & 0x3F;
                }
                else if (Lead & 0x80)
                {
                    Delta = SignExtend((int32(Record[Cursor++]) << 6) | (Lead & 0x3F), 14);
                }
                else
                {
                    Delta = SignExtend(Lead, 7);
                }
            }
            else
            {
                --Run;
            }

            Value = static_cast<int16>(Value + Delta);
            Clip.Values[(Frame * Clip.BoneCount * FFFXMotionClip::ChannelsPerBone) + Channel] = float(Value * ValueScale);
        }
    }
}

void FFFXMotionClip::Decode(TConstArrayView<uint8> Record, FFFXMotionClip& Out)
{
    Out.FrameCount = Read<int16>(Record, 0x00);
    Out.BoneCount  = Read<int16>(Record, 0x02);
    const int64 BitsOffset = Read<uint32>(Record, 0x08);

    const int32 ChannelCount = Out.BoneCount * ChannelsPerBone;
    Out.Values.SetNumZeroed(Out.FrameCount * ChannelCount);

    int64 Cursor = Read<uint32>(Record, 0x0C);
    for (int32 Channel = 0; Channel < ChannelCount; ++Channel)
    {
        switch (ChannelType(Record, BitsOffset, Channel))
        {
        case EFfxChannelType::Zero:
            break;

        case EFfxChannelType::One:
            for (int32 Frame = 0; Frame < Out.FrameCount; ++Frame) Out.Values[Frame * ChannelCount + Channel] = 1.0f;
            break;

        case EFfxChannelType::Constant:
        {
            const float Constant = float(Read<int16>(Record, Cursor) * ValueScale);
            for (int32 Frame = 0; Frame < Out.FrameCount; ++Frame) Out.Values[Frame * ChannelCount + Channel] = Constant;
            Cursor += sizeof(int16);
            break;
        }

        case EFfxChannelType::Stream:
        {
            const int16 StreamBytes = Read<int16>(Record, Cursor);
            DecodeStream(Record, Cursor + sizeof(int16), Out, Channel);
            Cursor += StreamBytes / 2 * 2;
            break;
        }
        }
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

    if (Bytes.Num() < FxmcHeaderSize || Read<uint32>(Bytes, 0) != FxmcMagic || Read<uint32>(Bytes, 4) != FxmcVersion
        || Read<int32>(Bytes, 20) < RecordHeaderSize || Bytes.Num() < FxmcHeaderSize + Read<int32>(Bytes, 20))
    {
        Error = FString::Printf(TEXT("%s is not an FXMC v%u dump"), *Path, FxmcVersion);
        return false;
    }

    Decode(TConstArrayView<uint8>(Bytes.GetData() + FxmcHeaderSize, Read<int32>(Bytes, 20)), Out);
    Out.GlobalMotionId = Read<int32>(Bytes, 12);
    return true;
}

const float* FFFXMotionClip::BoneValues(int32 Frame, int32 Bone) const
{
    return Values.GetData() + (Frame * BoneCount + Bone) * ChannelsPerBone;
}

FMatrix FFFXMotionClip::LocalMatrix(int32 Frame, int32 Bone, double TranslationFactor) const
{
    const float* Channel = BoneValues(Frame, Bone);

    const double ToUnits = 4096.0 * TranslationFactor;

    return FFXBoneLocal::Compose(
        FVector(Channel[0], Channel[1], Channel[2]) * UE_DOUBLE_TWO_PI,
        FVector(Channel[3], Channel[4], Channel[5]) * ToUnits,
        FVector(Channel[6], Channel[7], Channel[8]));
}
