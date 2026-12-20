#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

// Bot: The screen over the play view while FFX starts, or after it failed to: one centred message on black.
class SFFXLaunchStatusOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXLaunchStatusOverlay) {}
        SLATE_ATTRIBUTE(FText, Message)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
};
