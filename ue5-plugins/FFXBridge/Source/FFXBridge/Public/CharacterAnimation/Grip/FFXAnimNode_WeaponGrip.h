#pragma once

#include "CoreMinimal.h"
#include "BoneControllers/AnimNode_SkeletalControlBase.h"
#include "CharacterAnimation/Grip/FFXGripTargets.h"
#include "FFXAnimNode_WeaponGrip.generated.h"

class FFFXHandsOnWeapon;

// Puts a MetaHuman's hands on the weapon FFX gives its party member. The weapon rides the weapon hand as the FFX Pose
// node's retargeter places it, off FFX_WeaponHand as FFX's sits off the spot on FFX's palm that the retargeter carries onto
// that grip, so it twirls, spins and slides as FFX's does with the weapon arm left as retargeted. The left arm reaches the
// weapon by two-bone IK while FFX's off hand is on it, sliding along the shaft to keep the bend the retargeter gave it,
// and otherwise to the nearest spot in reach, easing off short of full extension. The node finds the weapon itself, through the FFX actor its mesh's owner stands in for. A
// character without an FFX_WeaponHand socket gets one made from its palm when its Animation Blueprint starts. Works on
// Epic's standard skeleton (MetaHumans, the UE5 mannequins) only.
USTRUCT(BlueprintInternalUseOnly)
struct FFXBRIDGE_API FFFXAnimNode_WeaponGrip : public FAnimNode_SkeletalControlBase
{
    GENERATED_BODY()

    virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
    virtual void EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms) override;
    virtual bool IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones) override;
    virtual bool HasPreUpdate() const override { return true; }
    virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;
    virtual bool NeedsOnInitializeAnimInstance() const override { return true; }
    virtual void OnInitializeAnimInstance(const FAnimInstanceProxy* InProxy, const UAnimInstance* InAnimInstance) override;

private:
    struct FArmBones
    {
        FBoneReference Upper;
        FBoneReference Lower;
        FBoneReference Hand;
    };

    virtual void InitializeBoneReferences(const FBoneContainer& RequiredBones) override;

    // Bot: Reaches the arm's hand to Spot by two-bone IK, weighted by Alpha, adding its bones.
    static void Reach(FComponentSpacePoseContext& Output, const FArmBones& Arm, const FVector& Spot, const FQuat& Rotation, float Alpha,
                      TArray<FBoneTransform>& OutBoneTransforms);

    TSharedPtr<FFFXHandsOnWeapon> Grip;
    FFFXGripTargets Targets;

    FBoneReference WeaponHand;
    FArmBones OffArm;
    bool bReportedMissingBones = false;

    // Bot: Past this share of the arm's length a reach eases toward full extension, so the elbow keeps a bend.
    static constexpr double SoftReachStart = 0.9;

    // Bot: How far along Shaft from Spot the off hand keeps the bend the retargeter gave its arm.
    static double KeepingBend(const FVector& Spot, const FVector& Shaft, const FVector& Shoulder, const FVector& Wrist);
    static FVector WithinReach(const FVector& Spot, const FVector& Shaft, const FVector& Shoulder, double Reach);
    static FVector Softened(const FVector& Spot, const FVector& Shoulder, double ArmLength);
};
