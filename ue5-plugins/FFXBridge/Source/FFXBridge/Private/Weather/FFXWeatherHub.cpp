#include "Weather/FFXWeatherHub.h"

namespace
{
    // Bot: Wind speed, in m/s, at FFX strength 1. FFX pushes in step with its strength and air pushes in step with its
    // speed squared, so the speed follows the strength's square root. Measured: in the intro (strength 0.4) FFX's
    // Brotherhood flag flies 29 degrees out, as a finely meshed Chaos Cloth copy of it with stock settings and density
    // 0.3 does at 5.6 m/s.
    constexpr float MetresPerSecondAtStrengthOne = 8.8f;
}

bool UFFXWeatherHub::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

FFFXWindState UFFXWeatherHub::GetWind()
{
    if (ReadOnFrame == GFrameCounter) return Wind;
    ReadOnFrame = GFrameCounter;

    FFFXWind Read;
    if (!Channel.TryRead(Read)) return Wind;

    Wind.Direction       = Read.Direction();
    Wind.Strength        = Read.Strength;
    Wind.MetresPerSecond = MetresPerSecondAtStrengthOne * FMath::Sqrt(FMath::Max(Read.Strength, 0.0f));
    return Wind;
}
