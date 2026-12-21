#include "CharacterAnimation/Face/FFXMetaHumanFace.h"

#include "AnimationRuntime.h"
#include "DNA.h"
#include "DNAAsset.h"
#include "DNAAssetUserData.h"
#include "DNAReader.h"
#include "Engine/SkeletalMesh.h"
#include "RigInstance.h"
#include "RigLogic.h"
#include "SharedRigRuntimeContext.h"

namespace
{
    // Bot: A face's rig as FAnimNode_RigLogic finds it: the Creator's DNA data, else the legacy DNA asset.
    TSharedPtr<FSharedRigRuntimeContext> RigOf(USkeletalMesh& Mesh)
    {
        if (const UDNAAssetUserData* Data = Mesh.GetAssetUserData<UDNAAssetUserData>()) return Data->DNAAsset ? Data->DNAAsset->GetRigRuntimeContext() : nullptr;
        UDNAAsset* Legacy = Mesh.GetAssetUserData<UDNAAsset>();
        return Legacy ? Legacy->GetRigRuntimeContext() : nullptr;
    }

    // Bot: RigLogic gives ten values per joint: translation, quaternion, scale.
    constexpr int32 AttributesPerJoint = 10;

    FTransform JointAt(TConstArrayView<float> Values, int32 Joint)
    {
        const TConstArrayView<float> Value = Values.Slice(Joint * AttributesPerJoint, AttributesPerJoint);
        return FTransform(FQuat(Value[3], Value[4], Value[5], Value[6]), FVector(Value[0], Value[1], Value[2]), FVector(Value[7], Value[8], Value[9]));
    }

    // Bot: A raw control is named <object>.<attribute>; the anim graph's curve joins them with an underscore.
    FName CurveOf(const FString& RawControl)
    {
        FString Object, Attribute;
        return RawControl.Split(TEXT("."), &Object, &Attribute) ? FName(Object + TEXT("_") + Attribute) : FName(RawControl);
    }
}

TSharedPtr<FFFXMetaHumanFace> FFFXMetaHumanFace::Load(USkeletalMesh& Mesh)
{
    const TSharedPtr<FSharedRigRuntimeContext> Context = RigOf(Mesh);
    if (!Context || !Context->RigLogic || !Context->DNAReader) return nullptr;

    TSharedPtr<FFFXMetaHumanFace> Face = MakeShareable(new FFFXMetaHumanFace());
    Face->RigLogic = Context->RigLogic;
    Face->Instance = MakeUnique<FRigInstance>(Face->RigLogic.Get());

    const IDNAReader& Reader = *Context->DNAReader;
    for (uint16 Control = 0; Control < Reader.GetRawControlCount(); ++Control) Face->Curves.Add(CurveOf(Reader.GetRawControlName(Control)));

    Face->Skeleton = Mesh.GetRefSkeleton();
    for (uint16 Joint = 0; Joint < Reader.GetJointCount(); ++Joint) Face->BoneByJoint.Add(Face->Skeleton.FindBoneIndex(FName(Reader.GetJointName(Joint))));
    return Face;
}

FFFXMetaHumanFace::~FFFXMetaHumanFace() = default;

void FFFXMetaHumanFace::Pose(TConstArrayView<TPair<FName, float>> Set, TArray<FTransform>& OutComponentSpace) const
{
    for (int32 Control = 0; Control < Curves.Num(); ++Control) Instance->SetRawControl(Control, 0.0f);
    for (const TPair<FName, float>& Curve : Set)
    {
        const int32 Control = Curves.IndexOfByKey(Curve.Key);
        if (Control != INDEX_NONE) Instance->SetRawControl(Control, Curve.Value);
    }
    RigLogic->Calculate(Instance.Get());

    TArray<FTransform> Local = Skeleton.GetRefBonePose();
    const TArrayView<const float> Neutral = RigLogic->GetNeutralJointValues();
    const TArrayView<const float> Delta = Instance->GetJointOutputs();
    for (int32 Joint = 0; Joint < BoneByJoint.Num(); ++Joint)
    {
        const int32 Bone = BoneByJoint[Joint];
        if (Bone == INDEX_NONE) continue;

        const FTransform Rest = JointAt(Neutral, Joint);
        const FTransform Change = JointAt(Delta, Joint);
        Local[Bone] = FTransform(Rest.GetRotation() * Change.GetRotation(), Rest.GetTranslation() + Change.GetTranslation(), Rest.GetScale3D() + Change.GetScale3D());
    }

    FAnimationRuntime::FillUpComponentSpaceTransforms(Skeleton, Local, OutComponentSpace);
}
