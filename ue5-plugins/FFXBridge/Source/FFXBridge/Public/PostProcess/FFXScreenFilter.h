#pragma once

#include "CoreMinimal.h"

// Values must match ScreenFilterMode in the mod (PostProcess/ScreenFilterTable.cs).
enum class EFFXScreenFilterMode : uint8
{
    CrossFade             = 0,
    BlendFrame            = 1,
    FadeInFromBlack       = 2,
    FadeOutToBlack        = 3,
    FadeInFromWhite       = 4,
    FadeOutToWhite        = 5,
    ColourFlash           = 6,
    ColourOverlay         = 7,
    ColourOverlayAdditive = 8,
};
