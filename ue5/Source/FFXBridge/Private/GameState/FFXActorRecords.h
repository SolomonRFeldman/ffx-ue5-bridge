#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "FFXActorRecords.generated.h"

// Bot: What an actor's head turns to look at, in render space, and that actor's slot when it is one.
USTRUCT()
struct FFFXActorGaze
{
    GENERATED_BODY()

    UPROPERTY() bool bLooks = false;
    UPROPERTY() FVector At = FVector::ZeroVector;
    UPROPERTY() int32 ActorSlot = INDEX_NONE;
};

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
    UPROPERTY() FFFXActorLookRecord Look;
    // Bot: How far FFX moves the actor each update, in field units.
    UPROPERTY() float Speed = 0.0f;
    UPROPERTY() bool bSwims = false;
    UPROPERTY() FFFXActorGaze Gaze;
};

// Bot: The channel ffx.actors: every slot of FFX's actor array. Each room has another array.
USTRUCT()
struct FFFXActorPlacements
{
    GENERATED_BODY()

    UPROPERTY() int32 ArrayNumber = 0;
    UPROPERTY() TArray<FFFXActorPlacement> Actors;
};

// Bot: What a record is in the world, in centimetres.
namespace FFXActorRecords
{
    // Bot: As sent, but for an actor attached to a point UE5 doesn't know, which stays where FFX puts it.
    FFFXActorPlacements Check(FFFXActorPlacements&& Sent);
    // Bot: All but AttachedTo and FrameId, which the record doesn't tell.
    FFFXActorPlacementState ToState(const FFFXActorPlacement& Record);
    // Bot: With its sweep heights in world Z.
    FFFXActorLookRecord ToLook(const FFFXActorLookRecord& Sent);
    FVector ToWorld(const FVector& RenderPoint);
    // Bot: In centimetres a second.
    float ToSpeed(float FieldUnitsPerUpdate);
}
