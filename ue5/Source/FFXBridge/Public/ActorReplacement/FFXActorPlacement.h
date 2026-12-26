#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "FFXActorPlacement.generated.h"

// Bot: One actor's placement as FFX sends it, by the names of the mod's ActorPlacement.cs. RenderMatrix is the world matrix
// FFX hands Phyre for the character, in FFX render space, row-vector.
USTRUCT()
struct FFFXActorPlacement
{
    GENERATED_BODY()

    UPROPERTY() uint16 ModelId = 0;
    UPROPERTY() bool bEnabled = false;
    UPROPERTY() bool bDrawn = false;
    UPROPERTY() FFFXActorCloth Cloth;
    UPROPERTY() FMatrix RenderMatrix = FMatrix::Identity;
    // Bot: For an actor FFX attached to another's model point (a weapon in a hand): that actor's slot; else INDEX_NONE.
    UPROPERTY() int32 AttachedToSlot = INDEX_NONE;
    UPROPERTY() uint8 AttachedToPoint = 0;
    // Bot: What FFX resolved that point to: a joint of the holder's model, and an offset in its space, FFX model units.
    UPROPERTY() int32 AttachedToJoint = INDEX_NONE;
    UPROPERTY() FVector AttachedOffset = FVector::ZeroVector;
    // Bot: The model's battle look, its sweep heights along FFX render space's y.
    UPROPERTY() FFFXActorLook Look;
};

// Bot: The channel ffx.actors: every slot of FFX's actor array.
USTRUCT()
struct FFFXActorPlacements
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXActorPlacement> Actors;
};
