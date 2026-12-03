#include "Audio/FFXGameAudioRing.h"

namespace
{
    // Bot: Mirrored by the mod's GameAudioRing.cs.
    constexpr TCHAR GameAudioMemoryName[] = TEXT("FFX_UE5_GameAudio");
    constexpr uint32 GameAudioMagic = 0x55415846;
    constexpr int32 RingHeaderSize = 64;
    constexpr int32 RingMaxCapacityFrames = 16384;
    constexpr int32 GameAudioMemorySize = RingHeaderSize + RingMaxCapacityFrames * FFXGameAudioRing::Channels * sizeof(float);
    constexpr int32 RingMagicOffset = 0;
    constexpr int32 RingSessionOffset = 4;
    constexpr int32 RingCapacityFramesOffset = 16;
    constexpr int32 RingWrittenFramesOffset = 20;

    constexpr float RingLeftoverSmoothing = 0.05f;

    // Bot: FFX's sound kept waiting behind FMOD's mixer, to ride out its timing: 15 ms. Less underruns.
    constexpr uint32 GameAudioMarginFrames = FFXGameAudioRing::SampleRate * 15 / 1000;
}

bool FFXGameAudioRing::Open()
{
    return Channel.Open(GameAudioMemoryName, GameAudioMemorySize, false);
}

void FFXGameAudioRing::Read(float* Out, int32 NumFrames)
{
    if (!HasWriter())
    {
        FMemory::Memzero(Out, NumFrames * Channels * sizeof(float));
        State = EState::Waiting;
        return;
    }

    const uint32 Written = ReadWrittenFrames();
    const uint32 WriterSession = Channel.ReadUInt32(RingSessionOffset);
    if (WriterSession != Session)
    {
        Session = WriterSession;
        CapacityFrames = FMath::Min<uint32>(Channel.ReadUInt32(RingCapacityFramesOffset), RingMaxCapacityFrames);
        ReadFrames = Written;
        State = EState::Waiting;
    }

    const uint32 Margin = GameAudioMarginFrames;
    const uint32 Settled = static_cast<uint32>(NumFrames) + Margin;
    uint32 Available = Written - ReadFrames;

    const bool bFellBehind = Available + NumFrames > CapacityFrames || (State == EState::Playing && SmoothedLeftover > 4.0f * Margin);
    if (State == EState::Waiting || bFellBehind)
    {
        if (Available < Settled)
        {
            FMemory::Memzero(Out, NumFrames * Channels * sizeof(float));
            return;
        }

        ReadFrames = Written - Settled;
        Available = Settled;
        SmoothedLeftover = static_cast<float>(Margin);
        State = EState::Playing;
    }

    if (Available < static_cast<uint32>(NumFrames))
    {
        CopyFrames(Out, Available, ReadFrames);
        FMemory::Memzero(Out + Available * Channels, (NumFrames - Available) * Channels * sizeof(float));
        ReadFrames += Available;
        State = EState::Waiting;
        return;
    }

    const uint32 Leftover = Available - NumFrames;
    SmoothedLeftover += RingLeftoverSmoothing * (static_cast<float>(Leftover) - SmoothedLeftover);

    const float Slack = 0.25f * Margin;
    int32 SourceFrames = NumFrames;
    if (SmoothedLeftover > Margin + Slack && Leftover > 0) SourceFrames = NumFrames + 1;
    else if (SmoothedLeftover < Margin - Slack) SourceFrames = NumFrames - 1;

    if (SourceFrames == NumFrames) CopyFrames(Out, NumFrames, ReadFrames);
    else ResampleFrames(Out, NumFrames, SourceFrames, ReadFrames);

    ReadFrames += SourceFrames;
}

bool FFXGameAudioRing::HasWriter() const
{
    return Channel.IsOpen() && Channel.ReadUInt32(RingMagicOffset) == GameAudioMagic;
}

uint32 FFXGameAudioRing::ReadWrittenFrames() const
{
    return static_cast<uint32>(FPlatformAtomics::AtomicRead(reinterpret_cast<const volatile int32*>(Channel.BytesAt(RingWrittenFramesOffset))));
}

void FFXGameAudioRing::CopyFrames(float* Out, int32 NumFrames, uint32 FromFrame) const
{
    const float* Samples = reinterpret_cast<const float*>(Channel.BytesAt(RingHeaderSize));
    const int32 Start = static_cast<int32>(FromFrame % CapacityFrames);
    const int32 First = FMath::Min<int32>(NumFrames, CapacityFrames - Start);

    FMemory::Memcpy(Out, Samples + Start * Channels, First * Channels * sizeof(float));
    FMemory::Memcpy(Out + First * Channels, Samples, (NumFrames - First) * Channels * sizeof(float));
}

void FFXGameAudioRing::ResampleFrames(float* Out, int32 NumFrames, int32 SourceFrames, uint32 FromFrame) const
{
    const float* Samples = reinterpret_cast<const float*>(Channel.BytesAt(RingHeaderSize));
    const float Step = static_cast<float>(SourceFrames - 1) / static_cast<float>(NumFrames - 1);

    for (int32 Frame = 0; Frame < NumFrames; ++Frame)
    {
        const float Position = Frame * Step;
        const int32 Before = FMath::FloorToInt32(Position);
        const int32 After = FMath::Min(Before + 1, SourceFrames - 1);
        const float Blend = Position - Before;
        const int32 BeforeIndex = static_cast<int32>((FromFrame + Before) % CapacityFrames) * Channels;
        const int32 AfterIndex = static_cast<int32>((FromFrame + After) % CapacityFrames) * Channels;

        for (int32 ChannelIndex = 0; ChannelIndex < Channels; ++ChannelIndex)
        {
            Out[Frame * Channels + ChannelIndex] = FMath::Lerp(Samples[BeforeIndex + ChannelIndex], Samples[AfterIndex + ChannelIndex], Blend);
        }
    }
}
