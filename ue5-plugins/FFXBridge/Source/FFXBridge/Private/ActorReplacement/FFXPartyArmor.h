#pragma once

#include "CoreMinimal.h"

// Bot: How FFX builds each party member's armor models on its model point 15, against the armor standard that a
// stand-in's armor_l bone rests on: X along the forearm to the wrist, Z the way the upper arm leaves the elbow, Y = Z ^ X.
// On a MetaHuman that is lowerarm_l's axes turned a quarter about X (Y = its +Z, Z = its -Y).
namespace FFXPartyArmor
{
    // Bot: The standard on FFX's armor model, in its own space: FFX's origin, the member's axes. Unset for any other
    // wearer model.
    TOptional<FTransform> FindStandardOnArmor(uint16 WearerModelId);
}
