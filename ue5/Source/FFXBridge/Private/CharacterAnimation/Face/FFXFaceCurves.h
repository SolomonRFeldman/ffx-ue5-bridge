#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Face/FFXFaceRest.h"
#include "CharacterAnimation/Face/FFXFaceRig.h"

class FFFXFaceSolver;
struct FFFXModelSkeleton;

// Bot: Turns an FFX model's face, as posed, into MetaHuman expression curves: the curves Solver finds to move the
// MetaHuman's face as FFX's face moves from the model's neutral, and the look curves for its eyeballs' turns. One per
// anim node instance, on whichever thread updates it.
class FFFXFaceCurves
{
public:
    // Bot: False for a model with no face rig (field models, monsters), whose pose needn't be sampled.
    bool HasFace(const FFFXModelSkeleton& Model) { return RigOf(Model).IsFound(); }

    // Bot: Opens the jaw in Curves to Open, 0 to 1, where they leave it less open.
    static void OpenJaw(float Open, TArray<TPair<FName, float>>& InOutCurves);

    // Bot: Adds both eyes shut by Shut, 0 to 1, to Curves that don't move them yet.
    static void ShutEyes(float Shut, TArray<TPair<FName, float>>& InOutCurves);

    // Bot: Model's face posed as JointPose, a component-space transform per FFX joint. Empty for a model with no face rig
    // or no measured face.
    void Convert(const FFFXModelSkeleton& Model, TConstArrayView<FTransform> JointPose, const FFFXFaceSolver& Solver,
                 TArray<TPair<FName, float>>& OutCurves);

private:
    const FFFXFaceRig& RigOf(const FFFXModelSkeleton& Model);
    // Bot: Null for a model MetaHumanFaceRest() doesn't measure.
    const FFFXFaceRest* RestOf(uint16 ModelId);
    void HoldStill(uint16 ModelId, const TCHAR* Why);

    TMap<uint16, FFFXFaceRig> RigByModel;
    TMap<uint16, const FFFXFaceRest*> RestByModel;
    TArray<FVector> Targets;
    TArray<TPair<FName, float>> Solved;
    TMap<FName, float> Sums;
    TSet<uint16> HeldStill;
};
