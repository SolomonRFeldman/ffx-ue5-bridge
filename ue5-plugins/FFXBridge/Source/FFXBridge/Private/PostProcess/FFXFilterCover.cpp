#include "PostProcess/FFXFilterCover.h"

namespace
{
    float RemainingFraction(const FFXScreenFilterSlotState& Slot)
    {
        if (Slot.FramesLeft <= 1 || Slot.Duration <= 0) return 0.0f;

        return FMath::Clamp(static_cast<float>(Slot.FramesLeft) / Slot.Duration, 0.0f, 1.0f);
    }

    FLinearColor WithAlpha(const FLinearColor& Colour, float Alpha)
    {
        return FLinearColor(Colour.R, Colour.G, Colour.B, FMath::Clamp(Alpha, 0.0f, 1.0f));
    }
}

FLinearColor FFXFilterCover::Of(const FFXScreenFilterSlotState& Slot)
{
    if (!Slot.bActive) return FLinearColor::Transparent;

    const float Remaining = RemainingFraction(Slot);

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
        return WithAlpha(Slot.Colour, Slot.Duration / 128.0f);

    default:
        return FLinearColor::Transparent;
    }
}
