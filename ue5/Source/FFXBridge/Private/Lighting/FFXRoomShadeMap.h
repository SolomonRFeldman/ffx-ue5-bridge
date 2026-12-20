#pragma once

#include "CoreMinimal.h"
#include "Lighting/FFXRoomShadeChannel.h"

class UTexture2D;

// Bot: The room's walkmesh shade seen from above: how lit FFX finds each spot (0.15 dark to 1 fully lit, display
// values in a linear G8 texture) over the world rectangle Origin..Origin + Size, spread past the walkmesh's edges
// to the nearest painted spot; and the light it leaves on average over the walkmesh, as UE5 linear light.
struct FFFXRoomShadeMap
{
    UTexture2D* Texture = nullptr;
    FVector2D   Origin = FVector2D::ZeroVector;
    FVector2D   Size = FVector2D::UnitVector;
    float       MeanLight = 1.0f;
};

namespace FFXRoomShadeMap
{
    // Bot: Where walkmesh floors overlap, the highest one's shade wins: it's the one a light from above reaches.
    FFFXRoomShadeMap Create(const TArray<FFFXShadedTriangle>& Triangles);
}
