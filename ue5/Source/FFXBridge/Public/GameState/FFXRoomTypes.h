#pragma once

#include "CoreMinimal.h"
#include "FFXRoomTypes.generated.h"

// Which room an event is about: FFX's number for it, by which exits lead to it, and FFX's own name for the level it is played on,
// e.g. "map/bsil/bsil05". In the events ending in -ing, before the room is in, the name is worked out from the room's script:
// empty for a few rooms, and another level's for a few scenes.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXRoomEvent, int32, RoomId, const FString&, LevelName);

// Bot: The channel ffx.room.next, from the mod's NextRoom.cs: the room FFX is on its way to, -1 while it is in one.
USTRUCT()
struct FFFXNextRoomRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = INDEX_NONE;
    UPROPERTY() FString LevelName;
};

// Where an exit leads: a room and the entrance there. -1 for one the room's script works out only as it is taken.
USTRUCT(BlueprintType)
struct FFFXExitDestination
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Room = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Entrance = INDEX_NONE;
};

// A line on the ground that takes the player to another room as they cross it.
USTRUCT(BlueprintType)
struct FFFXRoomExit
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector Start = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector End = FVector::ZeroVector;

    // False while the room's script has it switched off.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bArmed = false;

    // Usually one; more where the story picks between them.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXExitDestination> Destinations;
};
