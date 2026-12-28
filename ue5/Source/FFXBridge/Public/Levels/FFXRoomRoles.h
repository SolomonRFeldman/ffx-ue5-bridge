#pragma once

#include "CoreMinimal.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXRoomReplacementComponent.h"

class ULevel;

// Bot: Settles who keeps each of FFX's things in a room: every shape, room part and replaced actor goes to the highest
// mod in the load order to claim it (an actor holds itself for its own mod). An actor whose mod lost any of its claims
// leaves, unless it has nothing to show, which just gives up what it lost; what it leaves behind goes on down the load
// order.
class FFXRoomRoles
{
public:
    // Bot: Levels are one room's. Index-aligned with Levels: the actors that leave each level.
    static TArray<TSet<FName>> Resolve(const TArray<FFXRoomLevelAsset>& Levels);

    // Bot: As Resolve, without logging who gives what to whom, for the editor's room preview, which settles on every edit.
    static TArray<TSet<FName>> Leaving(const TArray<FFXRoomLevelAsset>& Levels);

    // Bot: The parts of the room that Levels, one room's, replace.
    static TSet<EFFXRoomPart> KeptParts(const TArray<FFXRoomLevelAsset>& Levels);

    // Bot: Every room's (level, shape) pairs its kept claims hide: what UE5 stops drawing. A kept
    // backdrop is one pair with no shape name; kept character shadows are one named ChrY0Shadow.
    static TArray<TPair<FString, FString>> KeptShapes(const TArray<FFXRoomLevelAsset>& RoomLevels);

    // Bot: Every room whose actors a kept FFX Realized Actors realizes, by FFX's name for it, with the models it leaves
    // to FFX.
    static TMap<FString, TSet<FString>> RealizedRooms(const TArray<FFXRoomLevelAsset>& RoomLevels);

    static void RemoveLeaving(ULevel& Level, const TSet<FName>& Leaving);
};
