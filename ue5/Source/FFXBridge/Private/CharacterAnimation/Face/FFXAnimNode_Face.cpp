#include "CharacterAnimation/Face/FFXAnimNode_Face.h"

#include "ActorReplacement/FFXActorPoses.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimation/Face/FFXBabbleFlap.h"
#include "CharacterAnimation/Face/FFXFaceCurves.h"
#include "CharacterAnimation/Face/FFXFacePreviewClip.h"
#include "CharacterAnimation/Face/FFXFaceSolver.h"
#include "CharacterAnimation/Face/FFXMetaHumanFace.h"
#include "CharacterAnimation/Face/FFXRandomBlink.h"
#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"
#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXAnimNode_Face)

// Bot: The solver measured from the mesh's rig. PreUpdate, on the game thread, only notes where the bound FFX actor's clip
// is this frame and whether it is talking; Update samples the clip there (or the preview clip, unbound) and solves Curves,
// or blinks for a model with no face, then flaps the jaw over them; Evaluate reads them.
struct FFFXAnimNode_Face::FRuntime
{
    FFFXFaceCurves Reader;
    TSharedPtr<const FFFXFaceSolver> Solver;
    TWeakObjectPtr<USkeletalMesh> SolvedMesh;
    TArray<TPair<FName, float>> Curves;
    TArray<FTransform> JointPose;
    bool bBound = false;
    TSharedPtr<const FFFXMotionClipLibrary> BoundMotion;
    FFFXActorClipPose BoundPose;
    FFFXRandomBlink Blink;
    FFFXBabbleFlap Flap;
    bool bTalking = false;
#if WITH_EDITOR
    TSharedPtr<const FFFXFacePreviewClip> Preview;
    FString PreviewPath;
    double PreviewSeconds = 0.0;
#endif
};

void FFFXAnimNode_Face::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    FAnimNode_Base::Initialize_AnyThread(Context);
    Source.Initialize(Context);
    if (!Runtime) Runtime = MakeShared<FRuntime>();

    const USkeletalMeshComponent* Component = Context.AnimInstanceProxy->GetSkelMeshComponent();
    USkeletalMesh* Mesh = Component ? Component->GetSkeletalMeshAsset() : nullptr;
    if (Mesh == Runtime->SolvedMesh.Get() && Runtime->Solver) return;
    Runtime->SolvedMesh = Mesh;
    Runtime->Solver.Reset();
    if (!Mesh) return;

    FString Error;
    const TSharedPtr<FFFXMetaHumanFace> Face = FFFXMetaHumanFace::Load(*Mesh);
    if (Face) Runtime->Solver = FFFXFaceSolver::Measure(*Face, Error);
    else Error = TEXT("it carries no MetaHuman DNA");
    if (!Runtime->Solver) UE_LOG(LogTemp, Error, TEXT("[ffx-face] %s can't play FFX's face: %s"), *Mesh->GetPathName(), *Error);
}

void FFFXAnimNode_Face::CacheBones_AnyThread(const FAnimationCacheBonesContext& Context)
{
    Source.CacheBones(Context);
}

void FFFXAnimNode_Face::PreUpdate(const UAnimInstance* InAnimInstance)
{
    if (!Runtime || !Runtime->Solver) return;
    Runtime->BoundMotion.Reset();
    Runtime->BoundPose = FFFXActorClipPose();
    Runtime->bTalking = false;

    const AActor* StandIn = InAnimInstance->GetOwningActor();
    const UWorld* World = StandIn ? StandIn->GetWorld() : nullptr;
    const UFFXActorSubsystem* Actors = World ? World->GetSubsystem<UFFXActorSubsystem>() : nullptr;
    const UFFXActor* FfxActor = Actors ? Actors->GetActorOf(StandIn) : nullptr;
    Runtime->bBound = FfxActor != nullptr;
    if (!Runtime->bBound) return;

    UFFXActorPoses& Poses = *World->GetSubsystem<UFFXActorPoses>();
    if (Poses.TryGetClipPose(*FfxActor, Runtime->BoundPose)) Runtime->BoundMotion = Poses.GetMotionLibrary(FfxActor->GetModelId());
    Runtime->bTalking = FfxActor->IsBabbling();
}

void FFFXAnimNode_Face::Update_AnyThread(const FAnimationUpdateContext& Context)
{
    Source.Update(Context);
    if (!Runtime || !Runtime->Solver) return;
    Runtime->Curves.Reset();

    const FFFXModelSkeleton* Model = nullptr;
    if (Runtime->bBound)
    {
        if (Runtime->BoundMotion && Runtime->Reader.HasFace(Runtime->BoundMotion->GetModel()))
        {
            Runtime->BoundPose.SampleJointPose(Runtime->JointPose);
            Model = &Runtime->BoundMotion->GetModel();
        }
        else if (const float Shut = Runtime->Blink.Advance(Context.GetDeltaTime()); Shut > UE_KINDA_SMALL_NUMBER)
        {
            FFFXFaceCurves::ShutEyes(Shut, Runtime->Curves);
        }
    }
#if WITH_EDITOR
    else
    {
        Model = SamplePreview(Context.GetDeltaTime());
    }
#endif
    if (Model) Runtime->Reader.Convert(*Model, Runtime->JointPose, *Runtime->Solver, Runtime->Curves);

    const float JawOpen = Runtime->Flap.Advance(Context.GetDeltaTime(), Runtime->bTalking);
    if (JawOpen > UE_KINDA_SMALL_NUMBER) FFFXFaceCurves::OpenJaw(JawOpen, Runtime->Curves);
}

#if WITH_EDITOR
const FFFXModelSkeleton* FFFXAnimNode_Face::SamplePreview(float DeltaSeconds)
{
    if (PreviewClip.FilePath != Runtime->PreviewPath)
    {
        Runtime->PreviewPath = PreviewClip.FilePath;
        Runtime->PreviewSeconds = 0.0;
        Runtime->Preview.Reset();

        FString Error;
        if (!Runtime->PreviewPath.IsEmpty()) Runtime->Preview = FFFXFacePreviewClip::Load(Runtime->PreviewPath, Error);
        if (!Runtime->PreviewPath.IsEmpty() && !Runtime->Preview) UE_LOG(LogTemp, Error, TEXT("[ffx-face] Preview Clip: %s"), *Error);
    }
    if (!Runtime->Preview) return nullptr;

    // Bot: Sampled before advancing, so the first update shows the clip's first frame.
    Runtime->Preview->Sample(Runtime->PreviewSeconds, Runtime->JointPose);
    Runtime->PreviewSeconds += DeltaSeconds;
    return &Runtime->Preview->GetModel();
}
#endif

void FFFXAnimNode_Face::Evaluate_AnyThread(FPoseContext& Output)
{
    if (Source.GetLinkNode()) Source.Evaluate(Output);
    else Output.ResetToRefPose();
    if (!Runtime) return;

    // Bot: A curve Source carries has faded by its own share already, so FFX's only makes up the rest. A Source without
    // FFX Pose keeps every curve it carries.
    bool bHasFfxPose = false;
    const float FfxShare = 1.0f - Output.Curve.Get(FFFXAnimNode_Pose::ReplacedCurve, bHasFfxPose, 1.0f);
    for (const auto& [Name, FfxValue] : Runtime->Curves)
    {
        bool bCarried = false;
        const float Carried = Output.Curve.Get(Name, bCarried);
        Output.Curve.Set(Name, bCarried ? Carried + FfxShare * FfxValue : FfxValue);
    }
}

void FFFXAnimNode_Face::GatherDebugData(FNodeDebugData& DebugData)
{
    const TCHAR* Playing = !Runtime || Runtime->Curves.IsEmpty() ? TEXT("ref pose") : Runtime->bBound ? TEXT("following the FFX actor") : TEXT("previewing a clip");
    DebugData.AddDebugItem(FString::Printf(TEXT("%s (%s)"), *DebugData.GetNodeName(this), Playing));
    Source.GatherDebugData(DebugData);
}
