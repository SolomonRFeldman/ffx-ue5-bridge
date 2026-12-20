#pragma once

#include "CoreMinimal.h"
#include "BoneControllers/AnimNode_SkeletalControlBase.h"
#include "CharacterAnimation/Grip/FFXArmBones.h"
#include "CharacterAnimation/HandsOn/FFXItemTargets.h"
#include "FFXAnimNode_HandsOnItem.generated.h"

class FFFXHandsOnItem;

// Bot: Brings a stand-in's right hand to FFX's while FFX draws an item in it itself, such as a cloister's sphere: the arm
// reaches so the mesh's weapon_r, which the FFX Pose node moves as FFX's clips move what the hand holds, lands on FFX's
// point 5, where the item hangs, and the hand keeps its own turn, which is FFX's. An item shown in UE5 comes to the hand instead, and weapons are FFX Weapon
// Grip's. An animation playing in place of FFX's clip places its hands itself. Works on Epic's standard skeleton
// (MetaHumans, the UE5 mannequins) with a weapon_r bone only.
USTRUCT(BlueprintInternalUseOnly)
struct FFXBRIDGE_API FFFXAnimNode_HandsOnItem : public FAnimNode_SkeletalControlBase
{
    GENERATED_BODY()

    virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
    virtual void EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms) override;
    virtual bool IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones) override;
    virtual bool HasPreUpdate() const override { return true; }
    virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;

private:
    virtual void InitializeBoneReferences(const FBoneContainer& RequiredBones) override;

    TSharedPtr<FFFXHandsOnItem> Item;
    FFFXItemTargets Targets;
    // Bot: From weapon_r to FFX's point 5; an arm letting go eases back from the last.
    FVector ToFfxHand = FVector::ZeroVector;

    FBoneReference Weapon;
    FFFXArmBones Arm;
    bool bReportedMissingBones = false;
};
