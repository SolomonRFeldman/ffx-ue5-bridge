#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXCharacterSource.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXRetargetSourceCheck.h"
#include "Animation/AnimClassInterface.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimation/Pose/FFXActorPoseSource.h"
#include "CharacterAnimation/SkeletonProfiles/FFXVanillaSkeletonProfile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Retargeter/IKRetargeter.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXAnimNode_Pose)

FFFXAnimNode_Pose::FFFXAnimNode_Pose()
    : SourceSkeleton(UFFXVanillaSkeletonProfile::StaticClass())
{
}

const FFFXAnimNode_Pose* FFFXAnimNode_Pose::FindIn(const UAnimInstance& AnimInstance)
{
    const IAnimClassInterface* AnimClass = IAnimClassInterface::GetFromClass(AnimInstance.GetClass());
    if (!AnimClass) return nullptr;
    for (const FStructProperty* Property : AnimClass->GetAnimNodeProperties())
    {
        if (Property->Struct->IsChildOf(StaticStruct())) return Property->ContainerPtrToValuePtr<FFFXAnimNode_Pose>(&AnimInstance);
    }
    return nullptr;
}

void FFFXAnimNode_Pose::Initialize_AnyThread(const FAnimationInitializeContext& Context)
{
    FAnimNode_Base::Initialize_AnyThread(Context);
    if (!Runtime) Runtime = MakeShared<FRuntime>();
}

void FFFXAnimNode_Pose::PreUpdate(const UAnimInstance* InAnimInstance)
{
    if (!Runtime) return;
    FRuntime& State = *Runtime;

    if (State.Source && Retargeter != State.SourceRetargeter)
    {
        State.Source.Reset();
        State.Writer.ResetWarnings();
    }
    if (!State.Source && !State.bFailed) EnsureSource(*InAnimInstance, State);
    if (State.Source) State.Source->PreUpdate();
}

void FFFXAnimNode_Pose::EnsureSource(const UAnimInstance& AnimInstance, FRuntime& State) const
{
    const UWorld* World = AnimInstance.GetWorld();
    UFFXActorHub* Hub = World ? World->GetSubsystem<UFFXActorHub>() : nullptr;
    const AActor* Owner = AnimInstance.GetOwningActor();
    const FFFXActorHandle FfxActor = Hub ? Hub->GetBoundActor(Owner) : FFFXActorHandle();
    // Bot: Previews and actors the hub hasn't spawned (or bound yet) hold the ref pose.
    if (!FfxActor.IsSet()) return;

    const auto Fail = [&](const FString& Reason)
    {
        UE_LOG(LogTemp, Error, TEXT("[ffx-pose] %s on %s: %s"), *GetNameSafe(AnimInstance.GetClass()), *GetNameSafe(Owner), *Reason);
        State.bFailed = true;
    };

    if (!SourceSkeleton)
    {
        Fail(TEXT("Source Skeleton is empty"));
        return;
    }

    const UFFXSkeletonProfile& Profile = *SourceSkeleton.GetDefaultObject();
    // Bot: The hub logs why; asked again each frame, as FFX may yet send the model's skeleton.
    const TSharedPtr<const FFFXCharacterSource> CharacterSource = Hub->GetCharacterSource(FfxActor.ModelId, Profile, ReferenceStance);
    if (!CharacterSource) return;

    const TArray<FString> Problems = Retargeter ? FFXRetargetSourceCheck::FindProblems(*Retargeter, CharacterSource->Skeleton) : TArray<FString>();
    if (!Problems.IsEmpty())
    {
        Fail(FString::Printf(TEXT("Retargeter %s doesn't fit %s's %s skeleton: %s"), *Retargeter->GetName(),
                             *FFXModelPath::Describe(FfxActor.ModelId), *Profile.GetProfileName(), *FString::Join(Problems, TEXT("; "))));
        return;
    }

    State.Source = Hub->MakePoseSource(FfxActor, Profile, ReferenceStance);
    State.SourceRetargeter = Retargeter;
}

void FFFXAnimNode_Pose::Update_AnyThread(const FAnimationUpdateContext& Context)
{
    GetEvaluateGraphExposedInputs().Execute(Context);
    if (!Runtime) return;

    Runtime->Writer.Advance(Context.GetDeltaTime());
    if (Runtime->Source) Runtime->Source->Update(Context.GetDeltaTime());
}

void FFFXAnimNode_Pose::Evaluate_AnyThread(FPoseContext& Output)
{
    if (!Runtime || !Runtime->Source)
    {
        Output.ResetToRefPose();
        return;
    }

    FRuntime& State = *Runtime;
    const USkeletalMesh* TargetMesh = Output.AnimInstanceProxy->GetSkelMeshComponent()->GetSkeletalMeshAsset();
    if (!State.Writer.EnsureReady(State.Source->GetMesh(), TargetMesh, State.SourceRetargeter) || !State.Source->Evaluate(State.SourceLocalPose))
    {
        Output.ResetToRefPose();
        return;
    }

    State.Writer.Write(State.SourceLocalPose, Output);
}

void FFFXAnimNode_Pose::GatherDebugData(FNodeDebugData& DebugData)
{
    const bool bPlaying = Runtime && Runtime->Source;
    DebugData.AddDebugItem(FString::Printf(TEXT("%s (%s)"), *DebugData.GetNodeName(this), bPlaying ? TEXT("playing FFX") : TEXT("ref pose")));
}
