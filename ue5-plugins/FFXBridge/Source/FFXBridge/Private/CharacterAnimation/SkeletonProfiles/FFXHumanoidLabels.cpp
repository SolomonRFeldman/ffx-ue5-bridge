#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidLabels.h"

#include "CharacterAnimation/SkeletonProfiles/FFXChainHumanoidLabeller.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidLabelWriter.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidShape.h"
#include "CharacterAnimation/SkeletonProfiles/FFXJointHumanoidLabeller.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSoftimageChains.h"

bool FFFXHumanoidLabels::Label(const TArray<FFFXSkeletonJoint>& Joints, TMap<FName, int32>& OutJointByLabel, FString& Error)
{
    const FFFXHumanoidShape Shape(Joints);
    const FFFXSoftimageChains Chains(Joints, Shape);

    FString ChainError, JointError;
    OutJointByLabel.Reset();
    FFFXHumanoidLabelWriter ChainWriter(Shape, OutJointByLabel, ChainError);
    if (FFXChainHumanoidLabeller::Label(Shape, Chains, ChainWriter)) return true;

    OutJointByLabel.Reset();
    FFFXHumanoidLabelWriter JointWriter(Shape, OutJointByLabel, JointError);
    if (FFXJointHumanoidLabeller::Label(Shape, JointWriter)) return true;

    OutJointByLabel.Reset();
    Error = FString::Printf(TEXT("as Softimage chains, %s; as joints, %s"), *ChainError, *JointError);
    return false;
}
