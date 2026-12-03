#include "Audio/FFXGameAudioComponent.h"

#include "Audio/FFXGameAudioRing.h"

namespace
{
    // Bot: Hands the mixer FFX's newest sound, one mixer block per call.
    class FFXGameAudioGenerator : public ISoundGenerator
    {
    public:
        FFXGameAudioGenerator(TSharedPtr<FFXGameAudioRing, ESPMode::ThreadSafe> InRing, int32 InSamplesPerCallback)
            : Ring(MoveTemp(InRing)), SamplesPerCallback(InSamplesPerCallback) {}

        virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override
        {
            Ring->Read(OutAudio, NumSamples / FFXGameAudioRing::Channels);
            return NumSamples;
        }

        virtual int32 GetDesiredNumSamplesToRenderPerCallback() const override { return SamplesPerCallback; }

    private:
        TSharedPtr<FFXGameAudioRing, ESPMode::ThreadSafe> Ring;
        int32 SamplesPerCallback;
    };
}

UFFXGameAudioComponent::UFFXGameAudioComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bAllowSpatialization = false;
    bIsUISound = true;
}

bool UFFXGameAudioComponent::Init(int32& SampleRate)
{
    SampleRate = FFXGameAudioRing::SampleRate;
    NumChannels = FFXGameAudioRing::Channels;

    Ring = MakeShared<FFXGameAudioRing, ESPMode::ThreadSafe>();
    if (!Ring->Open())
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: couldn't open FFX's game audio ring; FFX's sound won't play."));
    }
    return true;
}

ISoundGeneratorPtr UFFXGameAudioComponent::CreateSoundGenerator(const FSoundGeneratorInitParams& InParams)
{
    // Bot: InParams.NumFramesPerCallback is always MONO_PCM_BUFFER_SAMPLES (100 ms), which would hold FFX's sound that
    // long in UE5; the mixer's own block size keeps it to one block.
    return MakeShared<FFXGameAudioGenerator, ESPMode::ThreadSafe>(Ring, InParams.AudioMixerNumOutputFrames * FFXGameAudioRing::Channels);
}
