#include "CharacterExtract/FFXRuntimeSkeleton.h"

#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

void FFFXRuntimeSkeleton::BuildRefSkeleton(const TArray<FFFXRuntimeJoint>& Joints, FReferenceSkeleton& Out)
{
    Out.Empty();
    FReferenceSkeletonModifier Modifier(Out, nullptr);
    for (const FFFXRuntimeJoint& Joint : Joints)
    {
        Modifier.Add(FMeshBoneInfo(Joint.Name, Joint.Name.ToString(), Joint.ParentIndex), Joint.LocalTransform);
    }
}

USkeletalMesh* FFFXRuntimeSkeleton::Build(const TArray<FFFXRuntimeJoint>& Joints, UObject* Outer)
{
    FReferenceSkeleton RefSkeleton;
    BuildRefSkeleton(Joints, RefSkeleton);

    USkeletalMesh* Mesh = NewObject<USkeletalMesh>(Outer, NAME_None, RF_Transient);
    Mesh->SetRefSkeleton(RefSkeleton);
    Mesh->CalculateInvRefMatrices();

    // Bot: The retarget ops dereference SkeletalMesh->GetSkeleton() without a null check, so a mesh
    // with no skeleton crashes inside the pelvis op rather than failing to initialize.
    USkeleton* Skeleton = NewObject<USkeleton>(Outer, NAME_None, RF_Transient);
    Skeleton->MergeAllBonesToBoneTree(Mesh, /*bShowProgress*/ false);
    Mesh->SetSkeleton(Skeleton);
    return Mesh;
}
