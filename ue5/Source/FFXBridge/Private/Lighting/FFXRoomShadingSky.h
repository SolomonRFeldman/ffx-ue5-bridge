#pragma once

#include "CoreMinimal.h"

struct FFFXLevelLighting;
class UTextureCube;

// Bot: One of FFX's rig lights as a real UE5 directional light: TowardLight in UE5 world space, Colour in UE5's linear
// light, the share of the rig light a Lambert light can carry without the room shading brighter than FFX anywhere.
struct FFFXKeyLight
{
    FVector       TowardLight = FVector::UpVector;
    FLinearColor  Colour = FLinearColor::Black;
};

// Bot: FFX's room rig split for UE5: three directional key lights, which give replacements real highlights and
// shadows, and a sky for UE5's sky light carrying the rest, so that together, unshadowed, they shade each surface the
// way FFX's character shader (PhyreChrLitShader) does: its ambient plus each rig light's ((n.l + 1) / 2)^2, as UE5's
// linear light (FFXDisplayLight), the sky in the three SH bands UE5's sky light keeps.
struct FFFXRoomShading
{
    UTextureCube*  Sky = nullptr;
    FFFXKeyLight   Keys[3];
};

namespace FFXRoomShadingSky
{
    FFFXRoomShading Create(const FFFXLevelLighting& Lighting);
}
