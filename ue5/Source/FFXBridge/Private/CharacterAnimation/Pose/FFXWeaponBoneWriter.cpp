#include "CharacterAnimation/Pose/FFXWeaponBoneWriter.h"

#include "Animation/AnimNodeBase.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "Engine/SkeletalMesh.h"

void FFFXWeaponBoneWriter::Prepare(const FFFXCharacterSource& Source, const USkeletalMesh& Mesh, const UIKRetargeter* Retargeter)
{
    if (PreparedMesh.Get() == &Mesh) return;

    PreparedMesh = &Mesh;
    FString Error;
    Hold = FFFXRightHandHold::Make(Source, Mesh, Retargeter, Error);
    if (!Error.IsEmpty()) UE_LOG(LogTemp, Error, TEXT("[ffx-pose] %s: %s; its weapon_r stays at rest"), *Mesh.GetName(), *Error);

    const FReferenceSkeleton& Bones = Mesh.GetRefSkeleton();
    LowerArm = Bones.FindBoneIndex(FFXGripBones::WeaponArm().LowerArm);
    Hand     = Bones.FindBoneIndex(FFXGripBones::WeaponArm().Hand);
    Weapon   = Bones.FindBoneIndex(FFXGripBones::WeaponBone());
}

void FFFXWeaponBoneWriter::Write(const TArray<FTransform>& FfxPose, FPoseContext& Output) const
{
    if (!Hold || !Hold->FitsPose(FfxPose)) return;

    const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
    const auto Compact = [&Bones](int32 MeshBone) { return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshBone)); };
    const FCompactPoseBoneIndex LowerArmBone = Compact(LowerArm), HandBone = Compact(Hand), WeaponBone = Compact(Weapon);
    if (!LowerArmBone.IsValid() || !HandBone.IsValid() || !WeaponBone.IsValid()) return;

    const double ArmLength = Output.Pose[LowerArmBone].GetLocation().Size() + Output.Pose[HandBone].GetLocation().Size();
    Output.Pose[WeaponBone] = Hold->OffGrip(FfxPose, ArmLength) * Hold->GetWeaponBoneRest();
}
