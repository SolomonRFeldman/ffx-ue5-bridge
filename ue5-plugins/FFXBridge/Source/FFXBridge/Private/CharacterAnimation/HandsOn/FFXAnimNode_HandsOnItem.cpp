#include "CharacterAnimation/HandsOn/FFXAnimNode_HandsOnItem.h"

#include "ActorReplacement/FFXHandsOnItem.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXAnimNode_HandsOnItem)

void FFFXAnimNode_HandsOnItem::InitializeBoneReferences(const FBoneContainer& RequiredBones)
{
    Weapon = FBoneReference(FFXGripBones::WeaponBone());
    Weapon.Initialize(RequiredBones);
    Arm.Initialize(FFXGripBones::WeaponArm(), RequiredBones);

    TArray<FString> Missing;
    Arm.FindMissing(RequiredBones, Missing);
    if (RequiredBones.GetReferenceSkeleton().FindBoneIndex(Weapon.BoneName) == INDEX_NONE) Missing.Add(Weapon.BoneName.ToString());
    if (!Missing.IsEmpty() && !bReportedMissingBones)
    {
        bReportedMissingBones = true;
        UE_LOG(LogTemp, Error, TEXT("[item-hold] %s lacks %s; the FFX Hands On Item IK node works on Epic's standard skeleton with a weapon_r bone only and does nothing here"),
               *GetNameSafe(RequiredBones.GetSkeletonAsset()), *FString::Join(Missing, TEXT(", ")));
    }
}

void FFFXAnimNode_HandsOnItem::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    FAnimNode_SkeletalControlBase::Initialize_AnyThread(Context);
    if (!Item) Item = MakeShared<FFFXHandsOnItem>();
}

void FFFXAnimNode_HandsOnItem::PreUpdate(const UAnimInstance* InAnimInstance)
{
    const USkeletalMeshComponent* Mesh = InAnimInstance->GetSkelMeshComponent();
    const UWorld* World = Mesh ? Mesh->GetWorld() : nullptr;
    if (Item && World) Targets = Item->Update(*Mesh, World->GetDeltaSeconds());
}

bool FFFXAnimNode_HandsOnItem::IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones)
{
    return Targets.HoldAlpha > 0.0f && Weapon.IsValidToEvaluate(RequiredBones) && Arm.IsValidToEvaluate(RequiredBones);
}

void FFFXAnimNode_HandsOnItem::EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms)
{
    const double FfxShare = 1.0 - Output.Curve.Get(FFFXAnimNode_Pose::ReplacedCurve);
    if (FfxShare <= 0.0) return;

    const FBoneContainer& Bones = Output.Pose.GetPose().GetBoneContainer();
    if (Targets.FfxRightHand) ToFfxHand = *Targets.FfxRightHand - Output.Pose.GetComponentSpaceTransform(Weapon.GetCompactPoseIndex(Bones)).GetLocation();

    const FVector Shoulder = Output.Pose.GetComponentSpaceTransform(Arm.Upper.GetCompactPoseIndex(Bones)).GetLocation();
    const FVector Elbow    = Output.Pose.GetComponentSpaceTransform(Arm.Lower.GetCompactPoseIndex(Bones)).GetLocation();
    const FTransform Hand  = Output.Pose.GetComponentSpaceTransform(Arm.Hand.GetCompactPoseIndex(Bones));
    const FVector Wrist    = Hand.GetLocation();
    const double ArmLength = FVector::Dist(Shoulder, Elbow) + FVector::Dist(Elbow, Wrist);

    const FVector Reached = FMath::Lerp(Wrist, FFFXArmBones::Softened(Wrist + ToFfxHand, Shoulder, ArmLength), Targets.HoldAlpha * FfxShare);
    Arm.Reach(Output, Reached, Hand.GetRotation(), FFFXArmBones::SwungElbow(Shoulder, Elbow, Wrist, Reached), OutBoneTransforms);
    OutBoneTransforms.Sort(FCompareBoneTransformIndex());
}
