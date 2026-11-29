#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNodeBase.h"
#include "CharacterAnimation/Pose/FFXTargetPoseWriter.h"
#include "Templates/SubclassOf.h"
#include "FFXAnimNode_Pose.generated.h"

class FFFXActorPoseSource;
class UFFXSkeletonProfile;
class UIKRetargeter;

// Outputs the FFX animation of the FFX actor this mesh's actor stands in for, retargeted onto the mesh.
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

    FFFXAnimNode_Pose();

    // Bot: The first FFX Pose node of AnimInstance's Animation Blueprint, or null.
    static const FFFXAnimNode_Pose* FindIn(const UAnimInstance& AnimInstance);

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
        FFFXTargetPoseWriter Writer;
        TArray<FTransform> SourceLocalPose;
        const UIKRetargeter* SourceRetargeter = nullptr;
        bool bFailed = false;
    };

    // Bot: Game thread. Logs once and stays failed when the actor's model can't play on this node's settings.
    void EnsureSource(const UAnimInstance& AnimInstance, FRuntime& State) const;

    TSharedPtr<FRuntime> Runtime;
};
