#pragma once

#include "CoreMinimal.h"
#include "Retargeter/IKRetargetProcessor.h"
#include "Retargeter/IKRetargetProfile.h"
#include "StructUtils/PropertyBag.h"

class UIKRetargeter;
class USkeletalMesh;
struct FPoseContext;

// Bot: Runs the IK retarget processor on a source pose sampled outside any skeletal mesh component.
class FFXBRIDGE_API FFFXPoseRetargeter
{
public:
    bool EnsureInitialized(const USkeletalMesh* SourceMesh, const USkeletalMesh* TargetMesh, const UIKRetargeter* Retargeter);

    // Bot: Returns the target skeleton's component-space pose. SourceGlobalPose is scaled in place by
    // the retargeter's source-scale op first.
    const TArray<FTransform>& Retarget(TArray<FTransform>& SourceGlobalPose, float DeltaTime, FPoseContext& Output);

private:
    FIKRetargetProcessor Processor;
    FRetargetProfile Profile;
    FInstancedPropertyBag RuntimeVariables;
    TMap<FName, float> BoundCurveValues;
    const UIKRetargeter* Asset = nullptr;
};
