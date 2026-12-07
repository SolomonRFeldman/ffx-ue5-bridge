#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"

class AActor;
class USceneComponent;

// Bot: Where a named point is on a stand-in: a socket (or bone) of one of its components, or a component of that name.
struct FFXBRIDGE_API FFFXPointSocket
{
    USceneComponent* Parent = nullptr;
    FName            Socket;

    FTransform GetWorldTransform() const;
};

// Bot: The point names a stand-in uses for FFX's model points, so mods join up by name alone: FFX_<Point> on a
// character (FFX_WeaponHand for point 14; a point FFX puts on another's bone goes by that one's name, see
// FFXModelPoints::NamedAs), FFX_AttachPoint where an actor FFX attaches to another's point sits on it, and
// FFX_OffHandGrip where the off hand takes a weapon. A point is a socket or bone of that name, or a component of that
// name.
namespace FFXPointSockets
{
    FFXBRIDGE_API extern const FName AttachPoint;
    FFXBRIDGE_API extern const FName OffHandGrip;

    FFXBRIDGE_API FName ForPoint(EFFXModelPoint Point);

    // Bot: The actors' point of that name; on a follower mesh's shared socket, its leader's, the mesh that animates. The
    // first found wins, as with Unreal's own sockets. False when none has it.
    FFXBRIDGE_API bool FindPoint(TConstArrayView<AActor*> Actors, FName Name, FFFXPointSocket& Out);

    FFXBRIDGE_API bool Find(TConstArrayView<AActor*> Actors, EFFXModelPoint Point, FFFXPointSocket& Out);

    // Bot: Where Actor's FFX_AttachPoint is in its own space, its location as it lies with the actor at ActorScale; its
    // origin without one.
    FFXBRIDGE_API FTransform AttachPointOf(const AActor& Actor, const FVector& ActorScale);

    // Bot: Moves each of Points, by EFFXModelPoint, to where the actors have it.
    FFXBRIDGE_API void PlaceAtSockets(TConstArrayView<AActor*> Actors, TArray<FVector>& Points);
}
