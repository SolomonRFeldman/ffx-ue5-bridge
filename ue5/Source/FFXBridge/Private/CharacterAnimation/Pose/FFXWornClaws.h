#pragma once

#include "CoreMinimal.h"

struct FFFXActorClipPose;

// Bot: Rikku's claws, worn over the right arm: FFX hangs them off the shoulder and turns their first joints with the
// wearer's arm (FUN_00838c90).
namespace FFXWornClaws
{
    bool IsClaws(uint16 ModelId);

    // Bot: Gives ClawJoints, the claws' joints as Claws samples them, the arm turns of the Wearer's pose.
    void TurnWithArm(const FFFXActorClipPose& Claws, const FFFXActorClipPose& Wearer, TArray<FTransform>& ClawJoints);
}
