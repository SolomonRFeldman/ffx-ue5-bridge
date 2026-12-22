#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"

// Bot: Names one FFX actor for as long as it holds its slot. Once FFX frees the slot or gives it to
// another model the handle stops resolving, so it never reads the new occupant.
struct FFXBRIDGE_API FFFXActorHandle
{
    int32  Slot = INDEX_NONE;
    uint32 Generation = 0;
    uint16 ModelId = 0;

    bool IsSet() const { return Slot != INDEX_NONE; }
};

// Bot: The look FFX gives an actor's model, as FFXBattleLookPublisher.h hands it to stand-ins. Colour multiplies the
// model, alpha its opacity (a death fades it to blue, then out; spells fade it). HsvScale offsets its saturation and value
// (petrify). The vertex colour sweep (Threaten) multiplies in VertexColourOrigin at world height VertexColourHeightNow,
// blending to VertexColourModify at VertexColourHeightNow + VertexColourHeightGradient, both Unreal world Z.
struct FFXBRIDGE_API FFFXActorLook
{
    FLinearColor Colour = FLinearColor::White;
    FVector4f    HsvScale = FVector4f(0.0f, 0.0f, 0.0f, -1.0f);
    FLinearColor VertexColourOrigin = FLinearColor::White;
    FLinearColor VertexColourModify = FLinearColor::White;
    float        VertexColourHeightNow = 0.0f;
    float        VertexColourHeightGradient = 1.0f;

    bool operator==(const FFFXActorLook&) const = default;
};

// Bot: Whether FFX runs an actor's cloth this frame, whether by its battle rules, and whether the cloth rests on the ground
// at the actor's feet.
struct FFXBRIDGE_API FFFXActorCloth
{
    bool bRuns = false;
    bool bInBattle = false;
    bool bOnFloor = false;
};

// Bot: Where FFX draws an actor in the frame the bridge camera shows. Transform places a root whose
// meshes sit unrotated under it, as a MetaHuman Blueprint lays out its body.
struct FFXBRIDGE_API FFFXActorPlacementState
{
    FTransform Transform;
    bool       bDrawn = false;
    FFFXActorCloth Cloth;
    uint32     FrameId = 0;

    // Bot: The FFX actor whose model point FFX attached this one to (a weapon in a hand), and the point; unset if none.
    FFFXActorHandle AttachedTo;
    EFFXModelPoint  AttachedToPoint = EFFXModelPoint::Root;
    // Bot: What FFX resolved the point to: a joint of the holder's model, and where this actor's origin sits in that
    // joint's space, a translation in component centimetres (as FFXModelBasis maps the model).
    int32           AttachedToJoint = INDEX_NONE;
    FVector         AttachedOffset = FVector::ZeroVector;

    FFFXActorLook   Look;
};
