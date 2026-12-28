#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXStoryTypes.h"
#include "FFXStoryRecords.generated.h"

// Bot: The channels ffx.story and ffx.story.save, from the mod's StoryRecord.cs.

USTRUCT()
struct FFFXCaptureRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<int32> MonsterIds;
    UPROPERTY() int32 Count = 0;
};

USTRUCT()
struct FFFXStoryRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Progress = 0;
    UPROPERTY() uint32 Primers = 0;
    UPROPERTY() uint32 JechtSpheres = 0;
    UPROPERTY() uint32 OptionalAeons = 0;
    UPROPERTY() uint32 AirshipPlaces = 0;
    UPROPERTY() TArray<EFFXCelestialWeapon> CelestialWeapons;
    UPROPERTY() TArray<int32> Affection;
    UPROPERTY() TArray<FFFXCaptureRecord> Captures;
};

USTRUCT()
struct FFFXSaveRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<uint8> Bytes;
};
