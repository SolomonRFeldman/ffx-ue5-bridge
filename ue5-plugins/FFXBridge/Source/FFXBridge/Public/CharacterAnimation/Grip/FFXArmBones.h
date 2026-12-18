#pragma once

#include "CoreMinimal.h"
#include "BoneControllers/AnimNode_SkeletalControlBase.h"

namespace FFXGripBones { struct FArm; }

// Bot: One arm of a mesh on Epic's standard skeleton, in a pose, and its two-bone reach.
struct FFFXArmBones
{
    FBoneReference Upper;
    FBoneReference Lower;
    FBoneReference Hand;

    // Bot: Past this share of the arm's length a reach eases toward full extension, so the elbow keeps a bend.
    static constexpr double SoftReachStart = 0.9;

    void Initialize(const FFXGripBones::FArm& Arm, const FBoneContainer& RequiredBones);
    bool IsValidToEvaluate(const FBoneContainer& RequiredBones) const;
    // Bot: Adds the names of the arm's bones the skeleton lacks to Missing.
    void FindMissing(const FBoneContainer& RequiredBones, TArray<FString>& Missing) const;

    // Bot: Reaches the hand to Spot by two-bone IK, turned to Rotation, its elbow toward ElbowToward, adding its bones.
    void Reach(FComponentSpacePoseContext& Output, const FVector& Spot, const FQuat& Rotation, const FVector& ElbowToward,
               TArray<FBoneTransform>& OutBoneTransforms) const;

    // Bot: Spot pulled in toward Shoulder so an arm of ArmLength reaches it short of full extension.
    static FVector Softened(const FVector& Spot, const FVector& Shoulder, double ArmLength);

    // Bot: Where the arm's elbow goes as the arm swings from Wrist onto Spot.
    static FVector SwungElbow(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist, const FVector& Spot);
};
