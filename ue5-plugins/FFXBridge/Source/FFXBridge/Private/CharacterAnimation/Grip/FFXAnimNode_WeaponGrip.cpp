#include "CharacterAnimation/Grip/FFXAnimNode_WeaponGrip.h"

#include "ActorReplacement/FFXHandsOnWeapon.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "CharacterAnimation/Grip/FFXWeaponHandPoint.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "TwoBoneIK.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXAnimNode_WeaponGrip)

void FFFXAnimNode_WeaponGrip::InitializeBoneReferences(const FBoneContainer& RequiredBones)
{
    const FFXGripBones::FArm& Weapon = FFXGripBones::WeaponArm();
    const FFXGripBones::FArm& Off    = FFXGripBones::OffArm();
    WeaponHand  = FBoneReference(Weapon.Hand);
    OffUpperArm = FBoneReference(Off.UpperArm);
    OffLowerArm = FBoneReference(Off.LowerArm);
    OffHand     = FBoneReference(Off.Hand);

    TArray<FString> Missing;
    for (FBoneReference* Bone : { &WeaponHand, &OffUpperArm, &OffLowerArm, &OffHand })
    {
        Bone->Initialize(RequiredBones);
        if (RequiredBones.GetReferenceSkeleton().FindBoneIndex(Bone->BoneName) == INDEX_NONE) Missing.Add(Bone->BoneName.ToString());
    }
    if (!Missing.IsEmpty() && !bReportedMissingBones)
    {
        bReportedMissingBones = true;
        UE_LOG(LogTemp, Error, TEXT("[weapon-grip] %s lacks %s; the FFX Weapon Grip node works on Epic's standard skeleton only and does nothing here"),
               *GetNameSafe(RequiredBones.GetSkeletonAsset()), *FString::Join(Missing, TEXT(", ")));
    }
}

void FFFXAnimNode_WeaponGrip::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    FAnimNode_SkeletalControlBase::Initialize_AnyThread(Context);
    if (!Grip) Grip = MakeShared<FFFXHandsOnWeapon>();
}

void FFFXAnimNode_WeaponGrip::OnInitializeAnimInstance(const FAnimInstanceProxy* InProxy, const UAnimInstance* InAnimInstance)
{
    FAnimNode_SkeletalControlBase::OnInitializeAnimInstance(InProxy, InAnimInstance);
    if (USkeletalMeshComponent* Mesh = InAnimInstance->GetSkelMeshComponent()) FFXWeaponHandPoint::Offer(*Mesh);
}

void FFFXAnimNode_WeaponGrip::PreUpdate(const UAnimInstance* InAnimInstance)
{
    USkeletalMeshComponent* Mesh = InAnimInstance->GetSkelMeshComponent();
    const UWorld* World = Mesh ? Mesh->GetWorld() : nullptr;
    if (Grip && World) Targets = Grip->Update(*Mesh, World->GetDeltaSeconds());
}

bool FFFXAnimNode_WeaponGrip::IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones)
{
    return (Targets.WeaponHandAlpha > 0.0f || Targets.OffHandAlpha > 0.0f)
        && WeaponHand.IsValidToEvaluate(RequiredBones) && OffUpperArm.IsValidToEvaluate(RequiredBones)
        && OffLowerArm.IsValidToEvaluate(RequiredBones) && OffHand.IsValidToEvaluate(RequiredBones);
}

void FFFXAnimNode_WeaponGrip::EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms)
{
    const FBoneContainer& Bones = Output.Pose.GetPose().GetBoneContainer();
    const FCompactPoseBoneIndex Weapon = WeaponHand.GetCompactPoseIndex(Bones);
    const FCompactPoseBoneIndex Upper  = OffUpperArm.GetCompactPoseIndex(Bones);
    const FCompactPoseBoneIndex Lower  = OffLowerArm.GetCompactPoseIndex(Bones);
    const FCompactPoseBoneIndex Hand   = OffHand.GetCompactPoseIndex(Bones);

    FTransform Holding = Output.Pose.GetComponentSpaceTransform(Weapon);
    Holding.SetRotation(FQuat::Slerp(Holding.GetRotation(), Targets.WeaponHandRotation.Quaternion(), Targets.WeaponHandAlpha).GetNormalized());
    OutBoneTransforms.Add(FBoneTransform(Weapon, Holding));

    if (Targets.OffHandAlpha > 0.0f)
    {
        const FTransform Reach = Targets.OffHandInWeaponHand * Holding;
        const FVector    Shaft = Holding.GetRotation().RotateVector(Targets.ShaftInWeaponHand).GetSafeNormal();

        const FTransform UpperBefore = Output.Pose.GetComponentSpaceTransform(Upper);
        const FTransform LowerBefore = Output.Pose.GetComponentSpaceTransform(Lower);
        const FTransform HandBefore  = Output.Pose.GetComponentSpaceTransform(Hand);
        FTransform UpperPose = UpperBefore, LowerPose = LowerBefore, HandPose = HandBefore;

        const double ArmLength = FVector::Dist(UpperPose.GetLocation(), LowerPose.GetLocation()) + FVector::Dist(LowerPose.GetLocation(), HandPose.GetLocation());
        const FVector Spot = WithinReach(Reach.GetLocation(), Shaft, UpperPose.GetLocation(), ArmLength);
        AnimationCore::SolveTwoBoneIK(UpperPose, LowerPose, HandPose, LowerPose.GetLocation(), Spot, false, 1.0, 1.0);
        HandPose.SetRotation(Reach.GetRotation());

        const auto Blend = [this](const FTransform& Before, const FTransform& After)
        {
            FTransform Blended;
            Blended.Blend(Before, After, Targets.OffHandAlpha);
            return Blended;
        };
        OutBoneTransforms.Add(FBoneTransform(Upper, Blend(UpperBefore, UpperPose)));
        OutBoneTransforms.Add(FBoneTransform(Lower, Blend(LowerBefore, LowerPose)));
        OutBoneTransforms.Add(FBoneTransform(Hand, Blend(HandBefore, HandPose)));
    }

    OutBoneTransforms.Sort(FCompareBoneTransformIndex());
}

FVector FFFXAnimNode_WeaponGrip::WithinReach(const FVector& Spot, const FVector& Shaft, const FVector& Shoulder, double Reach)
{
    if (FVector::Dist(Spot, Shoulder) <= Reach) return Spot;

    // Bot: Of the shaft's points the arm reaches, the one nearest Spot; the shaft's nearest point when none is in reach.
    const double ToNearest  = (Shoulder - Spot) | Shaft;
    const double NearestGap = FVector::Dist(Spot + ToNearest * Shaft, Shoulder);
    if (NearestGap >= Reach) return Spot + ToNearest * Shaft;
    const double Inside = FMath::Sqrt(Reach * Reach - NearestGap * NearestGap);
    return Spot + (ToNearest - FMath::Sign(ToNearest) * Inside) * Shaft;
}
