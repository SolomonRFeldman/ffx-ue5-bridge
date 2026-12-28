#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXRoomTypes.h"
#include "FFXRoomRecords.generated.h"

// Bot: The channels ffx.room and ffx.room.exits, from the mod's RoomRecord.cs, in FFX's units.

USTRUCT()
struct FFFXRoomRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = INDEX_NONE;
    UPROPERTY() FString LevelName;
    UPROPERTY() FString PlaceName;
    UPROPERTY() int32 PreviousRoomId = INDEX_NONE;
    UPROPERTY() int32 Entrance = INDEX_NONE;
    UPROPERTY() bool bUnderwater = false;
};

USTRUCT()
struct FFFXExitRecord
{
    GENERATED_BODY()

    UPROPERTY() FVector Start = FVector::ZeroVector;
    UPROPERTY() FVector End = FVector::ZeroVector;
    UPROPERTY() bool bArmed = false;
    UPROPERTY() TArray<FFFXExitDestination> Destinations;
};

USTRUCT()
struct FFFXExitsRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXExitRecord> Exits;
};

// Bot: What each record is in the world, in centimetres.
namespace FFXRoomRecords
{
    TArray<FFFXRoomExit> ToExits(const FFFXExitsRecord& Record);
}
