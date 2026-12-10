#include "CharacterAnimation/Face/FFXRandomBlink.h"

namespace
{
    // Bot: FFX's own wait between blinks, and the speed of the blinks recorded in Epic's MetaHuman idle.
    const FFloatInterval WaitSeconds(2.0f, 5.0f);
    constexpr float ShutAt = 0.04f;
    constexpr float OpeningAt = 0.07f;
    constexpr float OpenAt = 0.19f;
}

FFFXRandomBlink::FFFXRandomBlink()
{
    Random.GenerateNewSeed();
    WaitForNext();
}

float FFFXRandomBlink::Advance(float DeltaSeconds)
{
    Seconds += DeltaSeconds;
    if (Seconds > OpenAt) WaitForNext();
    return FMath::SmoothStep(0.0f, ShutAt, Seconds) - FMath::SmoothStep(OpeningAt, OpenAt, Seconds);
}

void FFFXRandomBlink::WaitForNext()
{
    Seconds = -Random.FRandRange(WaitSeconds.Min, WaitSeconds.Max);
}
