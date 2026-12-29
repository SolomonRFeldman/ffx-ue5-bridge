#include "GameState/FFXActorRecords.h"

#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "SceneCapture/FFXWorldTransform.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorRecords)

namespace
{
    constexpr double UpdatesPerSecond = 30.0;
}

FFFXActorPlacements FFXActorRecords::Check(FFFXActorPlacements&& Sent)
{
    FFFXActorPlacements Checked = MoveTemp(Sent);
    for (int32 Slot = 0; Slot < Checked.Actors.Num(); ++Slot)
    {
        FFFXActorPlacement& Placement = Checked.Actors[Slot];
        const bool bKnownPoint = Placement.AttachedToSlot == INDEX_NONE || ensureMsgf(Placement.AttachedToPoint < FFXModelPoints::Count,
            TEXT("[actors] FFX attaches slot %d to model point %u, past the %d points UE5 knows; it stays where FFX puts it"),
            Slot, Placement.AttachedToPoint, FFXModelPoints::Count);
        if (!bKnownPoint) Placement.AttachedToSlot = INDEX_NONE;
    }
    return Checked;
}

FFFXActorPlacementState FFXActorRecords::ToState(const FFFXActorPlacement& Record)
{
    FFFXActorPlacementState State;
    State.Transform       = FFXModelBasis::ToWorld(Record.RenderMatrix);
    State.bDrawn          = Record.bDrawn;
    State.Cloth           = Record.Cloth;
    State.AttachedToPoint = static_cast<EFFXModelPoint>(Record.AttachedToPoint);
    State.AttachedToJoint = Record.AttachedToJoint;
    State.AttachedOffset  = FFXModelBasis::PointMatrix().TransformVector(Record.AttachedOffset);
    return State;
}

// Bot: The heights are along FFX render space's y, which lands on Unreal's Z axis as a scaled world Z.
FFFXActorLookRecord FFXActorRecords::ToLook(const FFFXActorLookRecord& Sent)
{
    static const double WorldZPerHeight = FFXWorldTransform::PointMatrix().TransformVector(FVector::UnitY()).Z;

    FFFXActorLookRecord Look = Sent;
    Look.VertexColourHeightNow      = static_cast<float>(Sent.VertexColourHeightNow * WorldZPerHeight);
    Look.VertexColourHeightGradient = static_cast<float>(Sent.VertexColourHeightGradient * WorldZPerHeight);
    return Look;
}

FVector FFXActorRecords::ToWorld(const FVector& RenderPoint)
{
    return FFXWorldTransform::PointMatrix().TransformPosition(RenderPoint);
}

float FFXActorRecords::ToSpeed(float FieldUnitsPerUpdate)
{
    return static_cast<float>(FieldUnitsPerUpdate * FMath::Abs(FFXWorldTransform::PositionScale) * UpdatesPerSecond);
}
