#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;
struct FReferenceSkeleton;

// Bot: One joint of a skeleton built at runtime; LocalTransform is parent-relative.
struct FFFXRuntimeJoint
{
    FName      Name;
    int32      ParentIndex = INDEX_NONE;
    FTransform LocalTransform = FTransform::Identity;
};

// Bot: Builds a transient, geometry-free USkeletalMesh and its USkeleton for an IK retarget source; the
// retarget processor reads only GetRefSkeleton(). Joints come one root first, parents before children.
class FFXBRIDGE_API FFFXRuntimeSkeleton
{
public:
    static USkeletalMesh* Build(const TArray<FFFXRuntimeJoint>& Joints, UObject* Outer);

    static void BuildRefSkeleton(const TArray<FFFXRuntimeJoint>& Joints, FReferenceSkeleton& Out);
};
