#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"
#include "FFXActorTypes.generated.h"

class UFFXActor;

// Bot: How FFX colours an actor's model, as the mod's ActorModelLook sends it.
USTRUCT()
struct FFFXActorLookRecord
{
    GENERATED_BODY()

    UPROPERTY() FLinearColor Colour = FLinearColor::White;
    // Bot: Hue, saturation and value in 256ths; FFX shifts by them unless the last number is negative.
    UPROPERTY() FVector4 HsvScale = FVector4(0.0, 0.0, 0.0, -1.0);
    // Bot: The colour sweep's: Origin at the height Now, Modify at Now + Gradient.
    UPROPERTY() FLinearColor VertexColourOrigin = FLinearColor::White;
    UPROPERTY() FLinearColor VertexColourModify = FLinearColor::White;
    UPROPERTY() float VertexColourHeightNow = 0.0f;
    UPROPERTY() float VertexColourHeightGradient = 1.0f;

    bool operator==(const FFFXActorLookRecord&) const = default;
};

// Bot: Whether FFX runs an actor's cloth this frame, whether by its battle rules, and whether the cloth rests on the ground
// at the actor's feet.
USTRUCT()
struct FFFXActorCloth
{
    GENERATED_BODY()

    UPROPERTY() bool bRuns = false;
    UPROPERTY() bool bInBattle = false;
    UPROPERTY() bool bOnFloor = false;
};

// Bot: Where FFX draws an actor in the frame the bridge camera shows. Transform places a root whose
// meshes sit unrotated under it, as a MetaHuman Blueprint lays out its body.
struct FFFXActorPlacementState
{
    FTransform Transform;
    bool       bDrawn = false;
    FFFXActorCloth Cloth;
    uint32     FrameId = 0;

    // Bot: The FFX actor whose model point FFX attached this one to (a weapon in a hand), and the point; null if none.
    UFFXActor*      AttachedTo = nullptr;
    EFFXModelPoint  AttachedToPoint = EFFXModelPoint::Root;
    // Bot: What FFX resolved the point to: a joint of the holder's model, and where this actor's origin sits in that
    // joint's space, a translation in component centimetres (as FFXModelBasis maps the model).
    int32           AttachedToJoint = INDEX_NONE;
    FVector         AttachedOffset = FVector::ZeroVector;
};
