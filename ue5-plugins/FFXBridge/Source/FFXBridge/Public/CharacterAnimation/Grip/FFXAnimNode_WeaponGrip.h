#pragma once

#include "CoreMinimal.h"
#include "BoneControllers/AnimNode_SkeletalControlBase.h"
#include "CharacterAnimation/Grip/FFXGripTargets.h"
#include "FFXAnimNode_WeaponGrip.generated.h"

class FFFXHandsOnWeapon;

// Puts a MetaHuman's hands on the weapon FFX gives it: turns hand_r so the weapon attached to it sits at FFX's angle,
// then reaches the left arm to the weapon by two-bone IK, sliding along the shaft to the nearest spot in reach. Each is
// weighted by how much FFX holds the weapon this frame. The node finds the weapon itself, through the FFX actor its
// mesh's owner stands in for. A character without an FFX_WeaponHand socket gets one made from its palm when its
// Animation Blueprint starts. Works on Epic's standard skeleton (MetaHumans, the UE5 mannequins) only.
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
    virtual void InitializeBoneReferences(const FBoneContainer& RequiredBones) override;

    TSharedPtr<FFFXHandsOnWeapon> Grip;
    FFFXGripTargets Targets;

    FBoneReference WeaponHand;
    FBoneReference OffUpperArm;
    FBoneReference OffLowerArm;
    FBoneReference OffHand;
    bool bReportedMissingBones = false;

    static FVector WithinReach(const FVector& Spot, const FVector& Shaft, const FVector& Shoulder, double Reach);
};
