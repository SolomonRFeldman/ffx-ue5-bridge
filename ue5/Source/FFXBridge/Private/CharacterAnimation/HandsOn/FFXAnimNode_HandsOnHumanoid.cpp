#include "CharacterAnimation/HandsOn/FFXAnimNode_HandsOnHumanoid.h"

#include "ActorReplacement/FFXHandsOnBodies.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "Components/SkeletalMeshComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXAnimNode_HandsOnHumanoid)

namespace
{
    // Bot: In centimetres and degrees a second: a whole nudge takes a sixth of one.
    constexpr double NudgeSpeed = 60.0;
    constexpr double TurnSpeed  = 120.0;
}

void FFFXTouchNudge::EaseTo(const FVector& ToMove, const FQuat& ToTurn, float DeltaSeconds)
{
    Move = FMath::VInterpConstantTo(Move, ToMove, DeltaSeconds, NudgeSpeed);
    Turn = FMath::QInterpConstantTo(Turn, ToTurn, DeltaSeconds, FMath::DegreesToRadians(TurnSpeed));
}

void FFFXAnimNode_HandsOnHumanoid::InitializeBoneReferences(const FBoneContainer& RequiredBones)
{
    OffArm.Initialize(FFXGripBones::OffArm(), RequiredBones);
    WeaponArm.Initialize(FFXGripBones::WeaponArm(), RequiredBones);

    TArray<FString> Missing;
    OffArm.FindMissing(RequiredBones, Missing);
    WeaponArm.FindMissing(RequiredBones, Missing);
    if (!Missing.IsEmpty() && !bReportedMissingBones)
    {
        bReportedMissingBones = true;
        UE_LOG(LogTemp, Error, TEXT("[touch] %s lacks %s; the FFX Hands On Humanoid IK node works on Epic's standard skeleton only and does nothing here"),
               *GetNameSafe(RequiredBones.GetSkeletonAsset()), *FString::Join(Missing, TEXT(", ")));
    }
}

void FFFXAnimNode_HandsOnHumanoid::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    FAnimNode_SkeletalControlBase::Initialize_AnyThread(Context);
    if (!Bodies) Bodies = MakeShared<FFFXHandsOnBodies>();
}

void FFFXAnimNode_HandsOnHumanoid::PreUpdate(const UAnimInstance* InAnimInstance)
{
    const USkeletalMeshComponent* Mesh = InAnimInstance->GetSkelMeshComponent();
    if (!Bodies || !Mesh) return;

    Touches = Bodies->Update(*Mesh, Untouched);
    if (!IsNudging()) Untouched = FFFXUntouchedArms();
}

bool FFFXAnimNode_HandsOnHumanoid::IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones)
{
    return IsNudging() && OffArm.IsValidToEvaluate(RequiredBones) && WeaponArm.IsValidToEvaluate(RequiredBones);
}

void FFFXAnimNode_HandsOnHumanoid::UpdateInternal(const FAnimationUpdateContext& Context)
{
    FAnimNode_SkeletalControlBase::UpdateInternal(Context);
    SecondsSinceEvaluated += Context.GetDeltaTime();
}

void FFFXAnimNode_HandsOnHumanoid::EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms)
{
    Untouched = FFFXUntouchedArms();
    const float DeltaSeconds = SecondsSinceEvaluated;
    SecondsSinceEvaluated = 0.0f;

    Touch(Output, WeaponArm, Touches.Right, DeltaSeconds, WeaponNudge, Untouched.Right, OutBoneTransforms);
    Touch(Output, OffArm, Touches.Left, DeltaSeconds, OffNudge, Untouched.Left, OutBoneTransforms);
    OutBoneTransforms.Sort(FCompareBoneTransformIndex());
}

void FFFXAnimNode_HandsOnHumanoid::Touch(FComponentSpacePoseContext& Output, const FFFXArmBones& Arm, const FFFXTouchTarget& Target, float DeltaSeconds,
                                         FFFXTouchNudge& Nudge, TOptional<FFFXArmPose>& OutUntouched, TArray<FBoneTransform>& OutBoneTransforms)
{
    if (Target.Alpha <= 0.0f && Nudge.IsNone()) return;

    const FBoneContainer& Bones = Output.Pose.GetPose().GetBoneContainer();
    const FFFXArmPose& Was = OutUntouched.Emplace(FFFXArmPose{ Output.Pose.GetComponentSpaceTransform(Arm.Upper.GetCompactPoseIndex(Bones)),
                                                               Output.Pose.GetComponentSpaceTransform(Arm.Lower.GetCompactPoseIndex(Bones)),
                                                               Output.Pose.GetComponentSpaceTransform(Arm.Hand.GetCompactPoseIndex(Bones)) });
    const FVector Shoulder = Was.Upper.GetLocation();
    const FVector Elbow    = Was.Lower.GetLocation();
    const FTransform& Hand = Was.Hand;
    const double ArmLength = FVector::Dist(Shoulder, Elbow) + FVector::Dist(Elbow, Hand.GetLocation());

    const FVector Forearm = Hand.GetLocation() - Elbow;
    const FVector Palm    = Hand.TransformPosition(Target.PalmInHand);
    const FVector Wanted  = (Target.PalmSpot - Palm) * Target.Share;
    // Bot: How much of the way the hand gets, which is how much it turns.
    const double Reached  = FMath::Min(1.0, FFFXTouchTarget::MaxNudge / FMath::Max(Wanted.Size(), UE_KINDA_SMALL_NUMBER));
    const FQuat Rotation  = FQuat::Slerp(Hand.GetRotation(), Target.HandRotation, Target.Alpha * Reached);
    const FVector Landed  = Palm + Wanted * Reached - Rotation.RotateVector(Target.PalmInHand * Hand.GetScale3D());
    const FVector Spot    = FMath::Lerp(Hand.GetLocation(), FFFXArmBones::Softened(Landed, Shoulder, ArmLength), double(Target.Alpha));
    Nudge.EaseTo(Spot - Hand.GetLocation(), Rotation * Hand.GetRotation().Inverse(), DeltaSeconds);

    const FVector Eased = Hand.GetLocation() + Nudge.Move;
    Arm.Reach(Output, Eased, Nudge.Turn * Hand.GetRotation(), Eased - Forearm, OutBoneTransforms);
}
