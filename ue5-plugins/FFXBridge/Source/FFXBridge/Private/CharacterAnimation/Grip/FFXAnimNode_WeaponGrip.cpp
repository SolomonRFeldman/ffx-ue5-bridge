#include "CharacterAnimation/Grip/FFXAnimNode_WeaponGrip.h"

#include "ActorReplacement/FFXHandsOnWeapon.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXAnimNode_WeaponGrip)

void FFFXAnimNode_WeaponGrip::InitializeBoneReferences(const FBoneContainer& RequiredBones)
{
    Weapon = FBoneReference(FFXGripBones::WeaponBone());
    Weapon.Initialize(RequiredBones);
    OffArm.Initialize(FFXGripBones::OffArm(), RequiredBones);

    TArray<FString> Missing;
    OffArm.FindMissing(RequiredBones, Missing);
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

void FFFXAnimNode_WeaponGrip::PreUpdate(const UAnimInstance* InAnimInstance)
{
    USkeletalMeshComponent* Mesh = InAnimInstance->GetSkelMeshComponent();
    const UWorld* World = Mesh ? Mesh->GetWorld() : nullptr;
    if (Grip && World) Targets = Grip->Update(*InAnimInstance, *Mesh, World->GetDeltaSeconds());
}

bool FFFXAnimNode_WeaponGrip::IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones)
{
    if (Targets.OffHandAlpha <= 0.0f) return false;
    return Weapon.IsValidToEvaluate(RequiredBones) && OffArm.IsValidToEvaluate(RequiredBones);
}

void FFFXAnimNode_WeaponGrip::EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms)
{
    const float FfxShare = 1.0f - Output.Curve.Get(FFFXAnimNode_Pose::ReplacedCurve);
    if (FfxShare <= 0.0f) return;

    const FBoneContainer& Bones = Output.Pose.GetPose().GetBoneContainer();
    const FTransform Held  = Output.Pose.GetComponentSpaceTransform(Weapon.GetCompactPoseIndex(Bones));
    const FVector    Shaft = Held.GetRotation().RotateVector(Targets.ShaftInWeaponBone).GetSafeNormal();

    const FVector Shoulder  = Output.Pose.GetComponentSpaceTransform(OffArm.Upper.GetCompactPoseIndex(Bones)).GetLocation();
    const FVector Elbow     = Output.Pose.GetComponentSpaceTransform(OffArm.Lower.GetCompactPoseIndex(Bones)).GetLocation();
    const FVector Wrist     = Output.Pose.GetComponentSpaceTransform(OffArm.Hand.GetCompactPoseIndex(Bones)).GetLocation();
    const double ArmLength  = FVector::Dist(Shoulder, Elbow) + FVector::Dist(Elbow, Wrist);

    FTransform OffHand = Targets.OffHandInWeaponBone * Held;
    const double Slide = FMath::Clamp(KeepingBend(OffHand.GetLocation(), Shaft, Shoulder, Wrist), Targets.OffHandSlideBack, Targets.OffHandSlideAhead);
    OffHand.AddToTranslation(Shaft * Slide);
    const FVector OnWeapon  = FFFXArmBones::Softened(WithinReach(OffHand.GetLocation(), Shaft, Shoulder, ArmLength), Shoulder, ArmLength);
    const FQuat   Animated  = Output.Pose.GetComponentSpaceTransform(OffArm.Hand.GetCompactPoseIndex(Bones)).GetRotation();
    const double  OnShare   = Targets.OffHandAlpha * FfxShare;
    const FVector Spot      = FMath::Lerp(Wrist, OnWeapon, OnShare);
    OffArm.Reach(Output, Spot, FQuat::Slerp(Animated, OffHand.GetRotation(), float(OnShare)), SwungElbow(Shoulder, Elbow, Wrist, Spot), OutBoneTransforms);
    OutBoneTransforms.Sort(FCompareBoneTransformIndex());
}

FVector FFFXAnimNode_WeaponGrip::SwungElbow(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist, const FVector& Spot)
{
    // Bot: The elbow swings with the arm from the animated hand onto Spot, so the bend keeps the animated side. On a
    // nearly straight arm the animated elbow sits almost on the shoulder-to-Spot line, and its side of that line flips
    // with the slightest move of the hand.
    const FQuat Swing = FQuat::FindBetweenVectors(Wrist - Shoulder, Spot - Shoulder);
    return Shoulder + Swing.RotateVector(Elbow - Shoulder);
}

double FFFXAnimNode_WeaponGrip::KeepingBend(const FVector& Spot, const FVector& Shaft, const FVector& Shoulder, const FVector& Wrist)
{
    // Bot: A two-bone arm's bend follows from its reach alone, so of the shaft's points no farther from the shoulder than
    // the retargeted wrist, the one nearest that wrist; the shaft's point nearest the shoulder when the shaft passes
    // beyond. It moves only as the wrist does, never jumping between two points on the shaft.
    const FVector FromShoulder = Spot - Shoulder;
    const double Nearest  = -(FromShoulder | Shaft);
    const double Spare    = Nearest * Nearest - (FromShoulder.SizeSquared() - FVector::DistSquared(Wrist, Shoulder));
    if (Spare < 0.0) return Nearest;

    const double TowardWrist = (Wrist - Spot) | Shaft;
    return FMath::Clamp(TowardWrist, Nearest - FMath::Sqrt(Spare), Nearest + FMath::Sqrt(Spare));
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
