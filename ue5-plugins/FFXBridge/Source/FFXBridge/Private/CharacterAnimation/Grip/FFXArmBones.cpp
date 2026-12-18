#include "CharacterAnimation/Grip/FFXArmBones.h"

#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "TwoBoneIK.h"

void FFFXArmBones::Initialize(const FFXGripBones::FArm& Arm, const FBoneContainer& RequiredBones)
{
    Upper = FBoneReference(Arm.UpperArm);
    Lower = FBoneReference(Arm.LowerArm);
    Hand  = FBoneReference(Arm.Hand);
    for (FBoneReference* Bone : { &Upper, &Lower, &Hand }) Bone->Initialize(RequiredBones);
}

bool FFFXArmBones::IsValidToEvaluate(const FBoneContainer& RequiredBones) const
{
    return Upper.IsValidToEvaluate(RequiredBones) && Lower.IsValidToEvaluate(RequiredBones) && Hand.IsValidToEvaluate(RequiredBones);
}

void FFFXArmBones::FindMissing(const FBoneContainer& RequiredBones, TArray<FString>& Missing) const
{
    for (const FBoneReference* Bone : { &Upper, &Lower, &Hand })
    {
        if (RequiredBones.GetReferenceSkeleton().FindBoneIndex(Bone->BoneName) == INDEX_NONE) Missing.Add(Bone->BoneName.ToString());
    }
}

void FFFXArmBones::Reach(FComponentSpacePoseContext& Output, const FVector& Spot, const FQuat& Rotation, const FVector& ElbowToward,
                         TArray<FBoneTransform>& OutBoneTransforms) const
{
    const FBoneContainer& Bones = Output.Pose.GetPose().GetBoneContainer();
    const FCompactPoseBoneIndex UpperIndex = Upper.GetCompactPoseIndex(Bones);
    const FCompactPoseBoneIndex LowerIndex = Lower.GetCompactPoseIndex(Bones);
    const FCompactPoseBoneIndex HandIndex  = Hand.GetCompactPoseIndex(Bones);

    FTransform UpperPose = Output.Pose.GetComponentSpaceTransform(UpperIndex);
    FTransform LowerPose = Output.Pose.GetComponentSpaceTransform(LowerIndex);
    FTransform HandPose  = Output.Pose.GetComponentSpaceTransform(HandIndex);

    AnimationCore::SolveTwoBoneIK(UpperPose, LowerPose, HandPose, ElbowToward, Spot, false, 1.0, 1.0);
    HandPose.SetRotation(Rotation);

    OutBoneTransforms.Add(FBoneTransform(UpperIndex, UpperPose));
    OutBoneTransforms.Add(FBoneTransform(LowerIndex, LowerPose));
    OutBoneTransforms.Add(FBoneTransform(HandIndex, HandPose));
}

FVector FFFXArmBones::Softened(const FVector& Spot, const FVector& Shoulder, double ArmLength)
{
    const double SoftStart = SoftReachStart * ArmLength;
    const double ToSpot    = FVector::Dist(Shoulder, Spot);
    if (ToSpot <= SoftStart) return Spot;

    // Bot: Soft IK: the reach past SoftStart closes on full extension exponentially, never arriving.
    const double Easing = ArmLength - SoftStart;
    const double Eased  = SoftStart + Easing * (1.0 - FMath::Exp(-(ToSpot - SoftStart) / Easing));
    return Shoulder + (Spot - Shoulder) / ToSpot * Eased;
}

FVector FFFXArmBones::SwungElbow(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist, const FVector& Spot)
{
    // Bot: The elbow swings with the arm from the animated hand onto Spot, so the bend keeps the animated side. On a
    // nearly straight arm the animated elbow sits almost on the shoulder-to-Spot line, and its side of that line flips
    // with the slightest move of the hand.
    const FQuat Swing = FQuat::FindBetweenVectors(Wrist - Shoulder, Spot - Shoulder);
    return Shoulder + Swing.RotateVector(Elbow - Shoulder);
}
