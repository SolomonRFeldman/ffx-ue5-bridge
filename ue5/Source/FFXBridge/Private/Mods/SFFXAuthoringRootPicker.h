#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Widgets/SCompoundWidget.h"

// Bot: Picks the authoring root, whose stand-ins the FFX Actors and FFX Effects tabs show and edit and where New FFX
// Room Level makes room levels: the project's or a mod's from Mods/loadorder.
class SFFXAuthoringRootPicker : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXAuthoringRootPicker) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
};

#endif
