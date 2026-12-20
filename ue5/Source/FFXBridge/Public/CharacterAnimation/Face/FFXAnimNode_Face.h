#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNodeBase.h"
#include "FFXAnimNode_Face.generated.h"

struct FFFXModelSkeleton;

// Adds to Source, or to a MetaHuman face's reference pose with none, the expression curves of the face FFX poses on the FFX actor this
// mesh's actor stands in for, or of random blinks for a model with no face. Either way the jaw flaps while the FFX actor
// talks. The face's post-process Anim Blueprint feeds the curves to RigLogic.
// With the body's pose and curves copied into Source, an animation replacing FFX's motion plays its own expressions, and
// FFX's fill in only the curves it lacks.
USTRUCT(BlueprintInternalUseOnly)
struct FFXBRIDGE_API FFFXAnimNode_Face : public FAnimNode_Base
{
    GENERATED_BODY()

    // The pose and curves FFX's expressions go on, such as a Copy Pose From Mesh of the body. Leave empty for the reference pose.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Links)
    FPoseLink Source;

#if WITH_EDITORONLY_DATA
    // A clip from Dump FFX's motion folder, e.g. m0066_g2/c0.fxmc, that the face plays, looping, on the model whose bank
    // holds it while no FFX actor drives this mesh: in the Animation Blueprint editor and on a stand-in placed by hand.
    UPROPERTY(EditAnywhere, Category = "Preview", meta = (FilePathFilter = "FFX clip dump (*.fxmc)|*.fxmc"))
    FFilePath PreviewClip;
#endif

    virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
    virtual void CacheBones_AnyThread(const FAnimationCacheBonesContext& Context) override;
    virtual void Update_AnyThread(const FAnimationUpdateContext& Context) override;
    virtual void Evaluate_AnyThread(FPoseContext& Output) override;
    virtual void GatherDebugData(FNodeDebugData& DebugData) override;
    virtual bool HasPreUpdate() const override { return true; }
    virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;

private:
    // Bot: Per instance, made in Initialize_AnyThread, so copies of the node never share it.
    struct FRuntime;
    TSharedPtr<FRuntime> Runtime;

#if WITH_EDITOR
    // Bot: The preview clip's pose this update, into the runtime's JointPose, and the model it poses; null with no clip.
    const FFFXModelSkeleton* SamplePreview(float DeltaSeconds);
#endif
};
