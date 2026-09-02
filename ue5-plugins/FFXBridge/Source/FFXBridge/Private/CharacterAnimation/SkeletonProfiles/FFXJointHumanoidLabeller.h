#pragma once

#include "CoreMinimal.h"

class FFFXHumanoidShape;
class FFFXHumanoidLabelWriter;

// Bot: Labels a humanoid by walking its joint tree: tree shape, skin weights and bind positions decide.
// The recogniser for the HD party rigs, which are Softimage chains only in places.
namespace FFXJointHumanoidLabeller
{
    bool Label(const FFFXHumanoidShape& Shape, FFFXHumanoidLabelWriter& Writer);
}
