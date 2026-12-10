#pragma once

#include "CoreMinimal.h"

class FRigInstance;
class FRigLogic;
class USkeletalMesh;

// A MetaHuman face's own rig, its RigLogic run from expression curves away from any anim graph, to learn what each curve
// does to the face.
class FFFXMetaHumanFace
{
public:
    // Bot: Null for a mesh carrying no MetaHuman DNA.
    static TSharedPtr<FFFXMetaHumanFace> Load(USkeletalMesh& Mesh);
    ~FFFXMetaHumanFace();

    // Bot: The curves RigLogic reads, as the face's anim graph names them: CTRL_expressions_jawOpen and the like.
    const TArray<FName>& GetCurves() const { return Curves; }
    int32 FindBone(FName Bone) const;

    // Bot: Each bone's component-space transform with Curves set and every other curve at 0.
    void Pose(TConstArrayView<TPair<FName, float>> Curves, TArray<FTransform>& OutComponentSpace) const;

private:
    FFFXMetaHumanFace() = default;

    TSharedPtr<FRigLogic> RigLogic;
    TUniquePtr<FRigInstance> Instance;
    TArray<FName> Curves;
    TArray<FName> BoneNames;
    TArray<int32> BoneParents;
    TArray<FTransform> RefLocal;
    // Bot: Bone index of each DNA joint, INDEX_NONE where the mesh lacks it.
    TArray<int32> BoneByJoint;
};
