#include "Audio/FFXImaAdpcm.h"

namespace
{
    constexpr int32 FramesPerBlock = 64;
    constexpr int32 GroupLength = 4;
    constexpr int32 FramesPerGroup = 8;
    constexpr int32 ChannelBlockLength = 36;
    constexpr int32 LastStep = 88;

    // Bot: The IMA standard's step sizes: each about a tenth larger than the one before.
    constexpr int32 StepSizes[LastStep + 1] = {
        7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
        130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
        1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484,
        7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

    class FImaChannel
    {
    public:
        explicit FImaChannel(const uint8* State)
            : Sample(static_cast<int16>(State[0] | State[1] << 8))
            , Step(FMath::Min<int32>(State[2], LastStep))
        {}

        int16 Current() const { return static_cast<int16>(Sample); }

        void Advance(uint8 Code)
        {
            const int32 Size = StepSizes[Step];
            int32 Change = Size >> 3;
            if (Code & 1) Change += Size >> 2;
            if (Code & 2) Change += Size >> 1;
            if (Code & 4) Change += Size;
            Sample = FMath::Clamp(Code & 8 ? Sample - Change : Sample + Change, MIN_int16, MAX_int16);

            constexpr int32 StepChanges[] = {-1, -1, -1, -1, 2, 4, 6, 8};
            Step = FMath::Clamp(Step + StepChanges[Code & 7], 0, LastStep);
        }

    private:
        int32 Sample;
        int32 Step;
    };
}

int64 FFXImaAdpcm::EncodedLength(int32 Frames, int32 Channels)
{
    return FMath::DivideAndRoundUp<int64>(Frames, FramesPerBlock) * ChannelBlockLength * Channels;
}

TArray<int16> FFXImaAdpcm::DecodeToStereo(TConstArrayView64<uint8> Encoded, int32 Frames, int32 Channels)
{
    const float Level = Channels == 1 ? UE_INV_SQRT_2 : 1.0f;
    TArray<int16> Samples;
    Samples.SetNumUninitialized(Frames * 2);
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const int32 Channel = FMath::Min(Side, Channels - 1);
        for (int32 First = 0; First < Frames; First += FramesPerBlock)
        {
            const uint8* const Block = Encoded.GetData() + int64(First / FramesPerBlock) * ChannelBlockLength * Channels;
            FImaChannel State(Block + Channel * GroupLength);
            // Bot: The state is the block's first frame, so its last step goes unused.
            for (int32 Frame = 0; Frame < FMath::Min(FramesPerBlock, Frames - First); ++Frame)
            {
                Samples[(First + Frame) * 2 + Side] = static_cast<int16>(State.Current() * Level);
                const uint8* const Group = Block + ((1 + Frame / FramesPerGroup) * Channels + Channel) * GroupLength;
                const uint8 Codes = Group[Frame % FramesPerGroup / 2];
                State.Advance(Frame % 2 == 0 ? Codes & 0xF : Codes >> 4);
            }
        }
    }
    return Samples;
}
