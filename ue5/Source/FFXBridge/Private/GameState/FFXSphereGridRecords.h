#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXSphereGridTypes.h"
#include "FFXSphereGridRecords.generated.h"

// Bot: The channels ffx.sphere-grid, .nodes and .layout, from the mod's SphereGridRecord.cs.

USTRUCT()
struct FFFXSphereGridRecord
{
    GENERATED_BODY()

    UPROPERTY() bool bOpen = false;
    UPROPERTY() EFFXSphereGrid Grid = EFFXSphereGrid::Original;
    UPROPERTY() TArray<int32> CurrentNodes;
};

USTRUCT()
struct FFFXSphereNodeRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Kind = 0;
    UPROPERTY() int32 ActivatedBy = 0;
};

USTRUCT()
struct FFFXSphereNodesRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXSphereNodeRecord> Nodes;
};

USTRUCT()
struct FFFXSphereNodePlace
{
    GENERATED_BODY()

    UPROPERTY() int32 X = 0;
    UPROPERTY() int32 Y = 0;
};

USTRUCT()
struct FFFXSphereGridLayoutRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXSphereNodePlace> Nodes;
    UPROPERTY() TArray<FFFXSphereNodeLink> Links;
};
