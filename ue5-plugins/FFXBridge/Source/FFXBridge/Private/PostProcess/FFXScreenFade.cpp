#include "PostProcess/FFXScreenFade.h"

namespace
{
    bool IsFade(EFFXScreenFilterMode Mode)
    {
        return Mode == EFFXScreenFilterMode::FadeInFromBlack || Mode == EFFXScreenFilterMode::FadeOutToBlack
            || Mode == EFFXScreenFilterMode::FadeInFromWhite || Mode == EFFXScreenFilterMode::FadeOutToWhite;
    }

    bool StartsCovered(EFFXScreenFilterMode Mode)
    {
        return Mode == EFFXScreenFilterMode::FadeInFromBlack || Mode == EFFXScreenFilterMode::FadeInFromWhite;
    }

    FLinearColor FadeColour(EFFXScreenFilterMode Mode)
    {
        const bool bWhite = Mode == EFFXScreenFilterMode::FadeInFromWhite || Mode == EFFXScreenFilterMode::FadeOutToWhite;
        return bWhite ? FLinearColor::White : FLinearColor::Black;
    }
}

void FFXScreenFade::Handle(const FFXScreenFilter& Filter)
{
    if (!IsFade(Filter.Mode))
        return;

    if (Filter.bEnded)
    {
        Alpha = FromAlpha = ToAlpha = 0.0f;
        Elapsed = Duration = 0.0f;
        return;
    }

    Colour = FadeColour(Filter.Mode);

    FromAlpha = Alpha;
    ToAlpha = StartsCovered(Filter.Mode) ? 0.0f : 1.0f;
    Elapsed = 0.0f;
    Duration = Filter.DurationSeconds() * FMath::Abs(ToAlpha - FromAlpha);

    if (Duration <= KINDA_SMALL_NUMBER)
    {
        Alpha = ToAlpha;
    }
}

void FFXScreenFade::Tick(float DeltaSeconds)
{
    if (Elapsed >= Duration)
        return;

    Elapsed += DeltaSeconds;
    Alpha = FMath::Lerp(FromAlpha, ToAlpha, FMath::Clamp(Elapsed / Duration, 0.0f, 1.0f));
}
