#include "CharacterAnimation/Pose/FFXWornClaws.h"

#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"

namespace
{
    // Bot: w061 to w065.
    constexpr uint16 FirstClaws = 0x403D;
    constexpr uint16 LastClaws  = 0x4041;

    struct FTurnedJoint
    {
        int32 Claw;
        int32 Arm;
    };
    constexpr FTurnedJoint TurnedJoints[] = { { 1, 9 }, { 2, 10 }, { 3, 11 } };
}

bool FFXWornClaws::IsClaws(uint16 ModelId)
{
    return ModelId >= FirstClaws && ModelId <= LastClaws;
}

void FFXWornClaws::TurnWithArm(const FFFXActorClipPose& Claws, const FFFXActorClipPose& Wearer, TArray<FTransform>& ClawJoints)
{
    TArray<FTransform> WearerJoints, WearerLocal, ClawLocal;
    Wearer.SampleJointPose(WearerJoints);
    Wearer.Sampler->ToLocal(WearerJoints, WearerLocal);
    Claws.Sampler->ToLocal(ClawJoints, ClawLocal);

    for (const FTurnedJoint& Joint : TurnedJoints) ClawLocal[Joint.Claw].SetRotation(WearerLocal[Joint.Arm].GetRotation());
    Claws.Sampler->ToComponent(ClawLocal, ClawJoints);
}
