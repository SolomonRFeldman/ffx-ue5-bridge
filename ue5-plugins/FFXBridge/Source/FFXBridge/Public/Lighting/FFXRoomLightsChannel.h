#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: One of the three directional lights FFX's room rig lights characters with: its colour, intensity included, and
// the way it shines in FFX's render space.
struct FFFXRigLight
{
    FLinearColor  Colour = FLinearColor::Black;
    FVector       RenderDirection = FVector::ZeroVector;
};

// Bot: A point light FFX's room script places for its characters. FFX weights it 1 - (distance / Radius) ^
// FalloffExponent.
struct FFFXRoomLight
{
    FVector       FieldPosition = FVector::ZeroVector;
    FLinearColor  Colour = FLinearColor::Black;
    float         Radius = 0.0f;
    float         FalloffExponent = 0.0f;
};

// Bot: The fog FFX blends into its characters: toward Colour, by view depth in render units from Near to Far, raised to
// Curve and capped at Limit.
struct FFFXRoomFog
{
    FLinearColor  Colour = FLinearColor::Black;
    float         Near = 0.0f;
    float         Far = 1.0f;
    float         Curve = 1.0f;
    float         Limit = 0.0f;
};

// Bot: The lighting FFX gives its characters in the current room, as the mod's RoomLightsChannel published it.
struct FFFXRoomLighting
{
    FFFXRigLight           Rig[3];
    FLinearColor           Ambient = FLinearColor::Black;
    FFFXRoomFog            Fog;
    // Bot: How lit FFX finds the player's spot, scaling all of a character's light: 0.15 dark to 1 fully lit.
    float                  SpotLight = 1.0f;
    TArray<FFFXRoomLight>  PointLights;
};

// Bot: Reads FFX_UE5_RoomLights.
class FFXRoomLightsChannel
{
public:
    // Bot: True with the room's lighting when it changed since the last read.
    bool TryReadChanged(FFFXRoomLighting& Out);

private:
    FVector ReadVector(int32 Offset) const;
    FLinearColor ReadColour(int32 Offset) const;

    FFXSharedMemoryChannel Channel;
    uint32 ReadSerial = 0;
};
