#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: UE5 side of FFX_UE5_GameAudio, written by the mod's GameAudioRing: FFX's mixed sound as stereo float frames.
// Read keeps a small margin of frames waiting behind the writer. FMOD's mixer runs on its own timer and UE5's on the
// device's clock, so the margin drifts; Read takes one frame more or less per callback to steer it back.
class FFXGameAudioRing
{
public:
    static constexpr int32 Channels = 2;
    static constexpr int32 SampleRate = 48000;

    bool Open();

    // Bot: Audio render thread only. Fills NumFrames frames, with silence wherever FFX's sound is missing.
    void Read(float* Out, int32 NumFrames);

private:
    enum class EState : uint8 { Waiting, Playing };

    bool HasWriter() const;
    uint32 ReadWrittenFrames() const;
    void CopyFrames(float* Out, int32 NumFrames, uint32 FromFrame) const;
    void ResampleFrames(float* Out, int32 NumFrames, int32 SourceFrames, uint32 FromFrame) const;

    FFXSharedMemoryChannel Channel;
    uint32 Session = 0;
    uint32 CapacityFrames = 0;
    uint32 ReadFrames = 0;
    EState State = EState::Waiting;
    float SmoothedLeftover = 0.0f;

};
