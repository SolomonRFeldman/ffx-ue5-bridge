#pragma once

#include "CoreMinimal.h"
#include "ReferenceSkeleton.h"

class FRigInstance;
class FRigLogic;
class USkeletalMesh;

// Bot: A MetaHuman face's own rig, its RigLogic run from expression curves away from any anim graph, to learn what each
// curve does to the face.
class FFFXMetaHumanFace
{
public:
    // Bot: Null for a mesh carrying no MetaHuman DNA.
    static TSharedPtr<FFFXMetaHumanFace> Load(USkeletalMesh& Mesh);
    ~FFFXMetaHumanFace();

    // Bot: An expression's curve as the face's anim graph names it: jawOpen is CTRL_expressions_jawOpen.
    static FName ExpressionCurve(const TCHAR* Expression) { return FName(FString(TEXT("CTRL_expressions_")) + Expression); }

    // Bot: The curves RigLogic reads, as the face's anim graph names them.
    const TArray<FName>& GetCurves() const { return Curves; }
    int32 FindBone(FName Bone) const { return Skeleton.FindBoneIndex(Bone); }

    // Bot: Each bone's component-space transform with Curves set and every other curve at 0.
    void Pose(TConstArrayView<TPair<FName, float>> Curves, TArray<FTransform>& OutComponentSpace) const;

private:
    FFFXMetaHumanFace() = default;

    TSharedPtr<FRigLogic> RigLogic;
    TUniquePtr<FRigInstance> Instance;
    TArray<FName> Curves;
    FReferenceSkeleton Skeleton;
    // Bot: Bone index of each DNA joint, INDEX_NONE where the mesh lacks it.
    TArray<int32> BoneByJoint;
};
