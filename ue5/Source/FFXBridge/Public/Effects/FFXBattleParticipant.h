#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"
#include "FFXBattleParticipant.generated.h"

// Bot: A battle character by chr id. With bHasActor: ActorSlot is its actor's slot in FFX's actor array,
// RenderMatrix where FFX draws its model (row-vector) and Points its model points by EFFXModelPoint, both in
// FFX render space.
USTRUCT()
struct FFFXBattleParticipant
{
    GENERATED_BODY()

    UPROPERTY() int32 Chr = 0;
    UPROPERTY() bool bHasActor = false;
    UPROPERTY() int32 ActorSlot = INDEX_NONE;
    UPROPERTY() FMatrix RenderMatrix = FMatrix::Identity;
    UPROPERTY() TArray<FVector> Points;
};
