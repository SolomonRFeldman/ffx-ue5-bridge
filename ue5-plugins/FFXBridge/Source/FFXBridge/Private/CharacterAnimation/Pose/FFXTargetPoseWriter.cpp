#include "CharacterAnimation/Pose/FFXTargetPoseWriter.h"

#include "AnimationRuntime.h"
#include "Animation/AnimNodeBase.h"
#include "CharacterAnimation/Pose/FFXPoseValidator.h"
#include "Engine/SkeletalMesh.h"
#include "Retargeter/IKRetargeter.h"

bool FFFXTargetPoseWriter::EnsureReady(const USkeletalMesh* InSourceMesh, const USkeletalMesh* InTargetMesh, const UIKRetargeter* InRetargeter)
{
    SourceMesh = InSourceMesh;
    TargetMesh = InTargetMesh;
    Retargeter = InRetargeter;

    const bool bReady = SourceMesh && TargetMesh
        && (Retargeter ? PoseRetargeter.EnsureInitialized(SourceMesh, TargetMesh, Retargeter) : MapBonesByName());

    if (!bReady && !bWarnedNotReady)
    {
        bWarnedNotReady = true;
        UE_LOG(LogTemp, Warning, TEXT("[clip-play] holding ref pose: source=%s target=%s retargeter=%s"),
               *GetNameSafe(SourceMesh), *GetNameSafe(TargetMesh), Retargeter ? *Retargeter->GetName() : TEXT("none, copying by bone name"));
    }

    return bReady;
}

bool FFFXTargetPoseWriter::Write(const TArray<FTransform>& SourceLocalPose, FPoseContext& Output)
{
    const FReferenceSkeleton& SourceSkeleton = SourceMesh->GetRefSkeleton();
    if (!IsPoseValid(TEXT("sampled local"), SourceLocalPose, SourceSkeleton, Output)) return false;

    FAnimationRuntime::FillUpComponentSpaceTransforms(SourceSkeleton, SourceLocalPose, SourceGlobalPose);

    if (Retargeter) return RetargetOnto(Output);

    CopyByName(Output);
    PendingDeltaTime = 0.0f;
    return true;
}

void FFFXTargetPoseWriter::ResetWarnings()
{
    bWarnedNotReady = false;
    bWarnedInvalidPose = false;
}

bool FFFXTargetPoseWriter::IsPoseValid(const TCHAR* Stage, const TArray<FTransform>& Pose, const FReferenceSkeleton& PoseSkeleton, FPoseContext& Output)
{
    const FString Defect = FFFXPoseValidator::FindInvalidBone(Pose, PoseSkeleton);
    if (Defect.IsEmpty()) return true;

    if (!bWarnedInvalidPose)
    {
        bWarnedInvalidPose = true;
        UE_LOG(LogTemp, Error, TEXT("[clip-play] holding ref pose: %s pose, %s"), Stage, *Defect);
    }

    Output.ResetToRefPose();
    return false;
}

bool FFFXTargetPoseWriter::MapBonesByName()
{
    if (TargetMesh == MappedTarget && SourceMesh == MappedSource) return !SourceBoneByTargetBone.IsEmpty();

    MappedTarget = TargetMesh;
    MappedSource = SourceMesh;
    SourceBoneByTargetBone.Reset();

    const FReferenceSkeleton& TargetSkeleton = TargetMesh->GetRefSkeleton();
    const FReferenceSkeleton& SourceSkeleton = SourceMesh->GetRefSkeleton();

    int32 Matched = 0;
    TArray<int32> SourceBones;
    for (int32 Bone = 0; Bone < TargetSkeleton.GetNum(); ++Bone)
    {
        const int32 SourceBone = SourceSkeleton.FindBoneIndex(TargetSkeleton.GetBoneName(Bone));
        SourceBones.Add(SourceBone);
        if (SourceBone != INDEX_NONE) ++Matched;
    }

    if (Matched == 0)
    {
        UE_LOG(LogTemp, Error, TEXT("[clip-play] %s shares no bone name with the FFX skeleton (%s); name its bones after FFX's joints"),
               *TargetMesh->GetName(), *SourceSkeleton.GetBoneName(0).ToString());
        return false;
    }

    SourceBoneByTargetBone = MoveTemp(SourceBones);
    return true;
}

bool FFFXTargetPoseWriter::RetargetOnto(FPoseContext& Output)
{
    // Bot: The retargeter takes unscaled bones; their scale is already in the translations.
    for (FTransform& Bone : SourceGlobalPose)
    {
        Bone.SetScale3D(FVector::OneVector);
    }

    if (!IsPoseValid(TEXT("source global"), SourceGlobalPose, SourceMesh->GetRefSkeleton(), Output)) return false;

    const TArray<FTransform>& TargetGlobalPose = PoseRetargeter.Retarget(SourceGlobalPose, PendingDeltaTime, Output);
    PendingDeltaTime = 0.0f;

    if (!IsPoseValid(TEXT("target global"), TargetGlobalPose, TargetMesh->GetRefSkeleton(), Output)) return false;

    // Bot: The retargeter returns bones without their rest scale.
    PlaceBones(Output, EBoneScale::OnRest, [&TargetGlobalPose](int32 MeshBone)
    {
        return TargetGlobalPose.IsValidIndex(MeshBone) ? &TargetGlobalPose[MeshBone] : nullptr;
    });
    return true;
}

void FFFXTargetPoseWriter::CopyByName(FPoseContext& Output) const
{
    PlaceBones(Output, EBoneScale::AsGiven, [this](int32 MeshBone)
    {
        const int32 SourceBone = SourceBoneByTargetBone.IsValidIndex(MeshBone) ? SourceBoneByTargetBone[MeshBone] : INDEX_NONE;
        return SourceBone != INDEX_NONE ? &SourceGlobalPose[SourceBone] : nullptr;
    });
}

void FFFXTargetPoseWriter::PlaceBones(FPoseContext& Output, EBoneScale Scale, TFunctionRef<const FTransform*(int32 MeshBone)> PoseOf)
{
    Output.ResetToRefPose();
    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();

    // Bot: Component-space transforms so far; a bone comes after its parent.
    TArray<FTransform> Placed;
    Placed.Reserve(Output.Pose.GetNumBones());
    for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
    {
        FTransform& Local = Output.Pose[Bone];
        const FTransform Parent = Bone.IsRootBone() ? FTransform::Identity : Placed[Output.Pose.GetParentBoneIndex(Bone).GetInt()];
        const FTransform* Pose = PoseOf(Bones.MakeMeshPoseIndex(Bone).GetInt());
        Placed.Add(Pose ? *Pose : Local * Parent);
        if (!Pose) continue;

        const FVector RestScale = Local.GetScale3D();
        Local = Pose->GetRelativeTransform(Parent);
        Local.NormalizeRotation();
        if (Scale == EBoneScale::OnRest) Local.MultiplyScale3D(RestScale);
    }
}
