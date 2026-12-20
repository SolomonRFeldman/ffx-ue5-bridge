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
// FFXModelPoints::NamedAs), and on a weapon FFX_OffHandGrip, where the off hand takes it, and FFX_TrailStart and
// FFX_TrailEnd, where its trail runs from and to (the weapon model's points 14 and 1). A point is a socket or bone of
// that name, or a component of that name.
namespace FFXPointSockets
{
    FFXBRIDGE_API extern const FName OffHandGrip;
    FFXBRIDGE_API extern const FName TrailStart;
    FFXBRIDGE_API extern const FName TrailEnd;

    FFXBRIDGE_API FName ForPoint(EFFXModelPoint Point);

    // Bot: The name a weapon gives one of its model points: TrailStart for 14 and TrailEnd for 1, the points FFX's
    // trail runs between (effect instruction 0x85's arguments 0x800E and 0x8001), else NAME_None.
    FFXBRIDGE_API FName ForWeaponPoint(EFFXModelPoint Point);

    // Bot: The actors' point of that name; on a follower mesh's shared socket, its leader's, the mesh that animates. The
    // first found wins, as with Unreal's own sockets. False when none has it.
    FFXBRIDGE_API bool FindPoint(TConstArrayView<AActor*> Actors, FName Name, FFFXPointSocket& Out);

    FFXBRIDGE_API bool Find(TConstArrayView<AActor*> Actors, EFFXModelPoint Point, FFFXPointSocket& Out);

    // Bot: Moves each of Points, by EFFXModelPoint, to where the actors have it.
    FFXBRIDGE_API void PlaceAtSockets(TConstArrayView<AActor*> Actors, TArray<FVector>& Points);
}
