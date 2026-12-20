#pragma once

#include "CoreMinimal.h"

class FFFXHumanoidShape;
class FFFXHumanoidLabelWriter;
class FFFXSoftimageChains;

// Bot: Labels a humanoid from its Softimage chains: spine up to the arms and neck, arms as clavicle, arm and
// hand chains, legs as the two-bone chains a foot chain or tip hangs from. Serves NPCs and most party rigs.
namespace FFXChainHumanoidLabeller
{
    bool Label(const FFFXHumanoidShape& Shape, const FFFXSoftimageChains& Chains, FFFXHumanoidLabelWriter& Writer);
}
