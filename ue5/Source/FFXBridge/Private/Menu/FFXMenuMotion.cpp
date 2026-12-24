#include "Menu/FFXMenuMotion.h"

#include "Framework/Application/SlateApplication.h"

namespace
{
    constexpr double FramesPerSecond = 60.0;
    constexpr double SwayRadiansPerSecond = 8.0;
    constexpr float SwayDistance = 15.0f;
    constexpr double FramesBetweenSlides = 4.0;
    constexpr double SlideLeftAfterFrame = 0.68;
    constexpr float SlideArrived = 0.002f;
    constexpr double UnfoldFrames = 11.0;
}

double FFXMenuMotion::Now()
{
    return FSlateApplication::Get().GetCurrentTime();
}

float FFXMenuMotion::CursorSway()
{
    return FMath::Cos(Now() * SwayRadiansPerSecond) * SwayDistance;
}

float FFXMenuMotion::SlideLeft(double Seconds, int32 Order)
{
    const double Frames = FMath::Max(0.0, Seconds * FramesPerSecond - Order * FramesBetweenSlides);
    const float Left = FMath::Pow(SlideLeftAfterFrame, Frames);
    return Left > SlideArrived ? Left : 0.0f;
}

float FFXMenuMotion::Unfolded(double Seconds)
{
    return FMath::Clamp(Seconds * FramesPerSecond / UnfoldFrames, 0.0, 1.0);
}
