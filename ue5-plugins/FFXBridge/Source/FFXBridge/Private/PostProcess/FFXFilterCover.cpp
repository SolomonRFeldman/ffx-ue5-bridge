#include "PostProcess/FFXFilterCover.h"

#include "PostProcess/FFXFilterRamp.h"

namespace
{
    float RemainingFraction(const FFXScreenFilterSlotState& Slot, float SecondsSinceFrame)
    {
        if (Slot.FramesLeft <= 1 || Slot.Duration <= 0) return 0.0f;

        const FFXFilterRamp Ramp
        {
            static_cast<float>(Slot.FramesLeft) / Slot.Duration,
            -30.0f / Slot.Duration,
            0.0f
        };

        return FMath::Clamp(Ramp.At(SecondsSinceFrame), 0.0f, 1.0f);
    }

    FLinearColor WithAlpha(const FLinearColor& Colour, float Alpha)
    {
        return FLinearColor(Colour.R, Colour.G, Colour.B, FMath::Clamp(Alpha, 0.0f, 1.0f));
    }
}

FLinearColor FFXFilterCover::Of(const FFXScreenFilterSlotState& Slot, float SecondsSinceFrame)
{
    if (!Slot.bActive) return FLinearColor::Transparent;

    const float Remaining = RemainingFraction(Slot, SecondsSinceFrame);

    switch (Slot.Mode)
    {
    case EFFXScreenFilterMode::FadeInFromBlack:
        return WithAlpha(FLinearColor::Black, Remaining);

    case EFFXScreenFilterMode::FadeInFromWhite:
        return WithAlpha(FLinearColor::White, Remaining);

    case EFFXScreenFilterMode::FadeOutToBlack:
        return WithAlpha(FLinearColor::Black, 1.0f - Remaining);

    case EFFXScreenFilterMode::FadeOutToWhite:
        return WithAlpha(FLinearColor::White, 1.0f - Remaining);

    case EFFXScreenFilterMode::ColourFlash:
        return WithAlpha(Slot.Colour, Remaining);

    case EFFXScreenFilterMode::ColourOverlay:
    case EFFXScreenFilterMode::ColourOverlayAdditive:
        return WithAlpha(Slot.Colour, Slot.Duration / 127.0f);

    default:
        return FLinearColor::Transparent;
    }
}
