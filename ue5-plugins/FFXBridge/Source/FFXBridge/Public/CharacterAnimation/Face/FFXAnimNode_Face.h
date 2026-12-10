#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNodeBase.h"
#include "CharacterAnimation/Face/FFXFaceRest.h"
#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"
#include "FFXAnimNode_Face.generated.h"

class FFFXFaceCurves;
class FFFXFacePreviewClip;
class FFFXFaceSolver;
class FFFXMotionClipLibrary;
class USkeletalMesh;
struct FFFXModelSkeleton;

// Outputs a MetaHuman face's reference pose carrying the expression curves of the face FFX poses on the FFX actor this
// mesh's actor stands in for. The face's post-process Anim Blueprint feeds them to RigLogic.
USTRUCT(BlueprintInternalUseOnly)
struct FFXBRIDGE_API FFFXAnimNode_Face : public FAnimNode_Base
{
    GENERATED_BODY()

    // Where each FFX model holds its face, per model.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FFFXFaceRest> Rest;

#if WITH_EDITORONLY_DATA
    // A clip from Dump FFX's motion folder, e.g. m0066_g2/c0.fxmc, that the face plays, looping, on the model whose bank
    // holds it while no FFX actor drives this mesh: in the Animation Blueprint editor and on a stand-in placed by hand.
    UPROPERTY(EditAnywhere, Category = "Preview", meta = (FilePathFilter = "FFX clip dump (*.fxmc)|*.fxmc"))
    FFilePath PreviewClip;
#endif

    FFFXAnimNode_Face();

    virtual void Initialize_AnyThread(const FAnimationInitializeContext& Context) override;
    virtual void Update_AnyThread(const FAnimationUpdateContext& Context) override;
    virtual void Evaluate_AnyThread(FPoseContext& Output) override;
    virtual void GatherDebugData(FNodeDebugData& DebugData) override;
    virtual bool HasPreUpdate() const override { return true; }
    virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;

private:
    // Bot: Per instance, made in Initialize_AnyThread, so copies of the node never share it, with the solver measured from
    // the mesh's rig. PreUpdate, on the game thread, only notes where the bound FFX actor's clip is this frame; Update
    // samples it there (or the preview clip, unbound) and solves Curves; Evaluate reads them.
    struct FRuntime
    {
        TSharedPtr<FFFXFaceCurves> Reader;
        TSharedPtr<const FFFXFaceSolver> Solver;
        TWeakObjectPtr<USkeletalMesh> SolvedMesh;
        TArray<TPair<FName, float>> Curves;
        TArray<FTransform> JointPose;
        bool bBound = false;
        TSharedPtr<const FFFXMotionClipLibrary> BoundMotion;
        FFFXActorClipPose BoundPose;
#if WITH_EDITOR
        TSharedPtr<const FFFXFacePreviewClip> Preview;
        FString PreviewPath;
        double PreviewSeconds = 0.0;
#endif
    };

    TSharedPtr<FRuntime> Runtime;

#if WITH_EDITOR
    // Bot: The preview clip's pose this update, into the runtime's JointPose, and the model it poses; null with no clip.
    const FFFXModelSkeleton* SamplePreview(float DeltaSeconds);
#endif
};
