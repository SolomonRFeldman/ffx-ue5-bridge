#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"

class AActor;
class USceneComponent;

// Bot: The socket names a stand-in's meshes use for FFX's model points, so mods join up by name alone: FFX_<Point>
// on a character (FFX_WeaponHand for point 14).
namespace FFXPointSockets
{
    FFXBRIDGE_API FName ForPoint(EFFXModelPoint Point);

    // Bot: The first of the actors' components with the socket, bone or mesh socket alike; null if none has it.
    FFXBRIDGE_API USceneComponent* FindOwnerOf(TConstArrayView<AActor*> Actors, FName Socket);

    // Bot: Moves each of Points, by EFFXModelPoint, to the actors' FFX_<Point> socket where they have one.
    FFXBRIDGE_API void PlaceAtSockets(TConstArrayView<AActor*> Actors, TArray<FVector>& Points);
}
