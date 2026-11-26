#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class UActorComponent;

// Bot: Checks a stand-in's animation against each dumped model it claims: every mesh whose Animation Blueprint runs FFX
// Pose has that node's Source Skeleton build the model, and its Retargeter fit it or the mesh share bone names with it.
namespace FFXStandInAnimationCheck
{
    struct FResult
    {
        TArray<FString> Problems;
        // Bot: Claimed models not dumped yet, so nothing could be checked against them.
        TArray<FString> Unverified;
    };

    FResult Check(const UActorComponent& StandIn, TConstArrayView<FString> Models);
}

#endif
