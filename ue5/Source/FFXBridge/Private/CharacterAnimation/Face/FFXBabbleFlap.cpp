#include "CharacterAnimation/Face/FFXBabbleFlap.h"

namespace
{
    // Bot: About four openings a second, as speech has syllables, with a pause for breath now and then.
    const FFloatInterval OpenTo(0.2f, 0.6f);
    const FFloatInterval ShutTo(0.0f, 0.1f);
    const FFloatInterval OpenSeconds(0.08f, 0.15f);
    const FFloatInterval ShutSeconds(0.07f, 0.13f);
    const FFloatInterval PauseSeconds(0.2f, 0.4f);
    constexpr float PauseChance = 0.15f;
    constexpr float SmoothingSeconds = 0.08f;
}

FFFXBabbleFlap::FFFXBabbleFlap()
{
    Random.GenerateNewSeed();
}

float FFFXBabbleFlap::Advance(float DeltaSeconds, bool bTalking)
{
    SecondsLeft -= DeltaSeconds;
    if (!bTalking)
    {
        Target = 0.0f;
        SecondsLeft = 0.0f;
        bOpening = false;
    }
    else if (SecondsLeft <= 0.0f)
    {
        NextBeat();
    }

    FMath::CriticallyDampedSmoothing(Open, OpenRate, Target, 0.0f, DeltaSeconds, SmoothingSeconds);
    return FMath::Clamp(Open, 0.0f, 1.0f);
}

void FFFXBabbleFlap::NextBeat()
{
    const auto Pick = [this](const FFloatInterval& Range) { return Random.FRandRange(Range.Min, Range.Max); };

    bOpening = !bOpening;
    const bool bPause = !bOpening && Random.FRand() < PauseChance;
    Target      = bPause ? 0.0f : Pick(bOpening ? OpenTo : ShutTo);
    SecondsLeft = Pick(bPause ? PauseSeconds : bOpening ? OpenSeconds : ShutSeconds);
}
