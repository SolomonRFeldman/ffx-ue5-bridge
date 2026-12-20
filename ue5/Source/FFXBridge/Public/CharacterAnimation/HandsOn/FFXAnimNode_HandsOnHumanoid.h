#pragma once

#include "CoreMinimal.h"
#include "BoneControllers/AnimNode_SkeletalControlBase.h"
#include "CharacterAnimation/Grip/FFXArmBones.h"
#include "CharacterAnimation/HandsOn/FFXTouchTargets.h"
#include "FFXAnimNode_HandsOnHumanoid.generated.h"

class FFFXHandsOnBodies;

// Bot: How far a touch holds a hand from its animated pose, in component space. It changes at a limited speed, so a touch
// that comes, goes or jumps never pops the elbow, while the animation under it keeps its own.
struct FFFXTouchNudge
{
    FVector Move = FVector::ZeroVector;
    FQuat   Turn = FQuat::Identity;

    bool IsNone() const { return Move.IsNearlyZero() && Turn.IsIdentity(); }
    void EaseTo(const FVector& ToMove, const FQuat& ToTurn, float DeltaSeconds);
};

// Bot: While a field script holds the player, lands the character's hands on the bodies FFX's hands touch: a palm FFX
// rests on another character goes to the same spot on that character's stand-in, or on FFX's own body when it has none,
// turned as FFX's palm. Two hands on each other meet halfway. A hand on a weapon is left to FFX Weapon Grip, which goes
// after this node, and an animation playing in place of FFX's clip places its hands itself. Works on Epic's standard
// skeleton (MetaHumans, the UE5 mannequins) only.
USTRUCT(BlueprintInternalUseOnly)
struct FFXBRIDGE_API FFFXAnimNode_HandsOnHumanoid : public FAnimNode_SkeletalControlBase
{
    GENERATED_BODY()

    virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
    virtual void UpdateInternal(const FAnimationUpdateContext& Context) override;
    virtual void EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms) override;
    virtual bool IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones) override;
    virtual bool HasPreUpdate() const override { return true; }
    virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;

private:
    virtual void InitializeBoneReferences(const FBoneContainer& RequiredBones) override;

    // Bot: Eases the arm's palm to Target's spot, at most MaxNudge away, turned as Target is, short of full extension.
    static void Touch(FComponentSpacePoseContext& Output, const FFFXArmBones& Arm, const FFFXTouchTarget& Target, float DeltaSeconds,
                      FFFXTouchNudge& Nudge, TOptional<FFFXArmPose>& OutUntouched, TArray<FBoneTransform>& OutBoneTransforms);
    bool IsNudging() const { return Touches.IsTouching() || !OffNudge.IsNone() || !WeaponNudge.IsNone(); }

    TSharedPtr<FFFXHandsOnBodies> Bodies;
    FFFXTouchTargets Touches;
    FFFXUntouchedArms Untouched;
    FFFXTouchNudge OffNudge;
    FFFXTouchNudge WeaponNudge;
    float SecondsSinceEvaluated = 0.0f;

    FFFXArmBones OffArm;
    FFFXArmBones WeaponArm;
    bool bReportedMissingBones = false;
};
