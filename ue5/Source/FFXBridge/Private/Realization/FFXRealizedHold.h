#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"

class AActor;

// Bot: How FFX's own models hold and are held, against the standard a mod's weapon and armor are made to: FFX hangs a model on its
// holder's joint, whose axes differ by party member.
namespace FFXRealizedHold
{
    // Bot: The standard at Point, in the space of the holder's joint and so of the FFX model that hangs there. None for a point or a
    // holder that has no standard.
    FTransform StandardOnJoint(EFFXModelPoint Point, uint16 HolderModelId);

    // Bot: Where Held, which shows an FFX model, has that model against its own origin: turned back to the joint while it is attached
    // to a holder's point, which has the standard's axes.
    FTransform ModelOnPoint(const AActor& Held);
}
