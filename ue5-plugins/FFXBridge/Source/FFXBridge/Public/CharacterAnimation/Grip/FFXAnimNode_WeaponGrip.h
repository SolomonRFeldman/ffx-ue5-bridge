#pragma once

#include "CoreMinimal.h"
#include "BoneControllers/AnimNode_SkeletalControlBase.h"
#include "CharacterAnimation/Grip/FFXArmBones.h"
#include "CharacterAnimation/Grip/FFXGripTargets.h"
#include "FFXAnimNode_WeaponGrip.generated.h"

class FFFXHandsOnWeapon;

// Bot: Puts a MetaHuman's left hand on the weapon FFX gives its party member. The weapon rides the mesh's weapon_r, right
// under its weapon hand, which the FFX Pose node before this one moves as FFX's clips move the weapon.
// The left arm reaches the weapon by two-bone IK while FFX's off hand is on it, sliding along the
// shaft to keep the bend the retargeter gave it, and otherwise to the nearest spot in reach, easing off short of full
// extension. An animation playing in place of FFX's clip holds the weapon as it was made to: the node only acts on FFX's
// share of the pose. The node finds the weapon itself, through the FFX actor its mesh's owner stands in for, on the character's
// FFX_WeaponHand riding weapon_r (authored, or from FFX Meta Human Points). Works on Epic's standard skeleton
// (MetaHumans, the UE5 mannequins) only.
USTRUCT(BlueprintInternalUseOnly)
struct FFXBRIDGE_API FFFXAnimNode_WeaponGrip : public FAnimNode_SkeletalControlBase
{
    GENERATED_BODY()

    virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
    virtual void EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms) override;
    virtual bool IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones) override;
    virtual bool HasPreUpdate() const override { return true; }
    virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;

private:
    virtual void InitializeBoneReferences(const FBoneContainer& RequiredBones) override;

    TSharedPtr<FFFXHandsOnWeapon> Grip;
    FFFXGripTargets Targets;

    FBoneReference Weapon;
    FFFXArmBones OffArm;
    bool bReportedMissingBones = false;

    // Bot: Where the arm's elbow goes as the arm swings from Wrist onto Spot.
    static FVector SwungElbow(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist, const FVector& Spot);
    // Bot: How far along Shaft from Spot the off hand keeps at least the bend the retargeter gave its arm.
    static double KeepingBend(const FVector& Spot, const FVector& Shaft, const FVector& Shoulder, const FVector& Wrist);
    static FVector WithinReach(const FVector& Spot, const FVector& Shaft, const FVector& Shoulder, double Reach);
};
