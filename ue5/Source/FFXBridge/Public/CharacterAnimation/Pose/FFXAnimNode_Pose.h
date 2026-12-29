#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNodeBase.h"
#include "CharacterAnimation/Pose/FFXMotionAnimationPlayer.h"
#include "CharacterAnimation/Pose/FFXPoseCrossfade.h"
#include "CharacterAnimation/Pose/FFXTargetPoseWriter.h"
#include "CharacterAnimation/SkeletonProfiles/FFXReferenceStance.h"
#include "Templates/SubclassOf.h"
#include "FFXAnimNode_Pose.generated.h"

class FFFXActorPoseSource;
class FFFXWeaponBoneWriter;
class UFFXSkeletonProfile;
class UIKRetargeter;
struct FFFXCharacterSource;

// Outputs the FFX animation of the FFX actor this mesh's actor stands in for, retargeted onto the mesh, or the animation a mod's
// motion set plays in its place. A mesh with a weapon_r bone right under its right hand also gets that bone where FFX's clips
// hold things in the hand; a mod's animation moves it itself.
USTRUCT(BlueprintInternalUseOnly)
struct FFXBRIDGE_API FFFXAnimNode_Pose : public FAnimNode_Base
{
    GENERATED_BODY()

    // The skeleton profile FFX's animations play on. Use the one your Retargeter's source IK rig was built on.
    UPROPERTY(EditAnywhere, NoClear, Category = "FFX")
    TSubclassOf<UFFXSkeletonProfile> SourceSkeleton;

    // Retargets FFX's animations onto this mesh. Leave empty to copy them onto bones with the same names.
    UPROPERTY(EditAnywhere, Category = "FFX", meta = (PinHiddenByDefault))
    TObjectPtr<UIKRetargeter> Retargeter;

    // The FFX model your Retargeter was tuned on, such as c101. Every model then rests in its stance, so their own lean and arm
    // rest reach the Retargeter. Leave empty to retarget each model against its own rest. A humanoid one needs separate fingers, which most
    // NPCs lack. Measured from the dev dump at the first compile, then kept with the node; to measure again, compile with it empty, then set.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FName ReferenceModel;

    // Bot: ReferenceModel's stance as the Source Skeleton profile measures it, measured by the editor's FFX Pose node.
    UPROPERTY()
    FFFXReferenceStance ReferenceStance;

    FFFXAnimNode_Pose();

    // Bot: The first FFX Pose node of AnimInstance's Animation Blueprint, or null.
    static const FFFXAnimNode_Pose* FindIn(const UAnimInstance& AnimInstance);

    // Bot: The curve FFX Pose puts on its pose: 1 while an animation plays in place of FFX's clip, 0 on FFX's clip, between
    // them as one fades to the other. Nodes that add what FFX's clip does to weapon and face leave an animation's own alone.
    static const FName ReplacedCurve;

    // Bot: Game thread. The animation playing in place of FFX's clip, or null.
    const UAnimSequenceBase* GetReplacementAnimation() const { return Runtime ? Runtime->Animation.GetAnimation() : nullptr; }

    virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
    virtual void Update_AnyThread(const FAnimationUpdateContext& Context) override;
    virtual void Evaluate_AnyThread(FPoseContext& Output) override;
    virtual void GatherDebugData(FNodeDebugData& DebugData) override;
    virtual bool HasPreUpdate() const override { return true; }
    virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;

private:
    // Bot: Per instance, made in Initialize_AnyThread, so copies of the node never share it.
    struct FRuntime
    {
        TSharedPtr<FFFXActorPoseSource> Source;
        TSharedPtr<const FFFXCharacterSource> CharacterSource;
        FFFXTargetPoseWriter Writer;
        TSharedPtr<FFFXWeaponBoneWriter> WeaponBone;
        TArray<FTransform> SourceLocalPose;
        FFFXMotionAnimationPlayer Animation;
        FFFXPoseCrossfade Crossfade;
        const UIKRetargeter* SourceRetargeter = nullptr;
        bool bFailed = false;
    };

    // Bot: Game thread. Logs once and stays failed when the actor's model can't play on this node's settings.
    void EnsureSource(const UAnimInstance& AnimInstance, FRuntime& State) const;
    // Bot: Game thread: whether an animation or FFX's clip shows this frame, and the crossfade between them.
    static void FollowMotion(const USkeletalMesh& Mesh, FRuntime& State);
    static void EvaluateFfxClip(FRuntime& State, FPoseContext& Output);

    TSharedPtr<FRuntime> Runtime;
};
