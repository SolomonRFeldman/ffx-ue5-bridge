#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class IFFXStandInTarget;
class SWidget;

// Bot: An FFX Effects row's stand-in picker: FFX's effect (no rule at the row), hide only, or a checklist of actor
// Blueprints under /Game, as an actor's Replaced By: every one ticked spawns.
namespace FFXStandInMenu
{
    TSharedRef<SWidget> Make(TSharedRef<IFFXStandInTarget> Target);
}

#endif
