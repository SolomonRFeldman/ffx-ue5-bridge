#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class IFFXStandInTarget;
class SWidget;

// Bot: An FFX Effects row's stand-in picker: FFX's effect (no stand-in at the row) or a checklist of the authoring
// root's actor Blueprints, as an actor's Replaced By: every one ticked spawns.
namespace FFXStandInMenu
{
    TSharedRef<SWidget> Make(TSharedRef<IFFXStandInTarget> Target);
}

#endif
