#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"

#include "ActorReplacement/FFXActorPoses.h"
#include "ActorReplacement/FFXCharacterSource.h"
#include "ActorReplacement/FFXRetargetSourceCheck.h"
#include "Animation/AnimClassInterface.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CharacterAnimation/Pose/FFXActorPoseSource.h"
#include "CharacterAnimation/Pose/FFXWeaponBoneWriter.h"
#include "CharacterAnimation/SkeletonProfiles/FFXVanillaSkeletonProfile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "Retargeter/IKRetargeter.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXAnimNode_Pose)

const FName FFFXAnimNode_Pose::ReplacedCurve(TEXT("FFXMotionReplaced"));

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
    if (!State.Source) return;

    State.Source->PreUpdate();
    const USkeletalMesh* Mesh = InAnimInstance->GetSkelMeshComponent()->GetSkeletalMeshAsset();
    if (!Mesh) return;

    State.WeaponBone->Prepare(*State.CharacterSource, *Mesh, State.SourceRetargeter);
    FollowMotion(*Mesh, State);
}

void FFFXAnimNode_Pose::FollowMotion(const USkeletalMesh& Mesh, FRuntime& State)
{
    const FFFXActorClipPose& FfxPose = State.Source->GetActorPose();

    // Bot: FFX's clips blend among themselves; a switch from or to an animation, from one still fading out, or from a pose held for
    // one, is ours to blend.
    const bool bWasFading = State.Crossfade.IsFading();
    const bool bShowedOurs = State.Animation.IsPlaying() || State.Animation.IsLoading() || bWasFading;
    const EFFXClipChange Change = State.Animation.Follow(FfxPose, Mesh);
    if (Change != EFFXClipChange::None)
    {
        const bool bOurs = bShowedOurs || State.Animation.IsPlaying();
        const bool bPoseJumps = Change == EFFXClipChange::Started || bWasFading;
        if (bOurs && bPoseJumps && FfxPose.BlendFrom.IsValid()) State.Crossfade.Begin();
        else State.Crossfade.End();
    }
    if (State.Animation.IsLoading()) return;

    State.Crossfade.SetWeight(FfxPose.BlendWeight);
    if (State.Crossfade.IsFading()) State.Source->DropCrossfade();
}

void FFFXAnimNode_Pose::EnsureSource(const UAnimInstance& AnimInstance, FRuntime& State) const
{
    const UWorld* World = AnimInstance.GetWorld();
    const UFFXActorSubsystem* Actors = World ? World->GetSubsystem<UFFXActorSubsystem>() : nullptr;
    const AActor* Owner = AnimInstance.GetOwningActor();
    const UFFXActor* FfxActor = Actors ? Actors->GetActorOf(Owner) : nullptr;
    // Bot: Previews and actors that stand in for none of FFX's hold the ref pose.
    if (!FfxActor) return;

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
    // Bot: UFFXActorPoses logs why; asked again each frame, as FFX may yet send the model's skeleton.
    UFFXActorPoses& Poses = *World->GetSubsystem<UFFXActorPoses>();
    const TSharedPtr<const FFFXCharacterSource> CharacterSource = Poses.GetCharacterSource(FfxActor->GetModelId(), Profile, ReferenceStance);
    if (!CharacterSource) return;

    const TArray<FString> Problems = Retargeter ? FFXRetargetSourceCheck::FindProblems(*Retargeter, CharacterSource->Skeleton) : TArray<FString>();
    if (!Problems.IsEmpty())
    {
        Fail(FString::Printf(TEXT("Retargeter %s doesn't fit %s's %s skeleton: %s"), *Retargeter->GetName(),
                             *FfxActor->GetModel(), *Profile.GetProfileName(), *FString::Join(Problems, TEXT("; "))));
        return;
    }

    State.Source = Poses.MakePoseSource(*FfxActor, Profile, ReferenceStance);
    State.SourceRetargeter = Retargeter;
    State.CharacterSource = CharacterSource;
    State.WeaponBone = MakeShared<FFFXWeaponBoneWriter>();
}

void FFFXAnimNode_Pose::Update_AnyThread(const FAnimationUpdateContext& Context)
{
    GetEvaluateGraphExposedInputs().Execute(Context);
    if (!Runtime) return;

    const bool bRetargeting = !Runtime->Animation.IsPlaying() && !Runtime->Animation.IsLoading();
    if (bRetargeting) Runtime->Writer.Advance(Context.GetDeltaTime());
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
    if (State.Animation.IsLoading())
    {
        State.Crossfade.Hold(Output);
        return;
    }

    if (State.Animation.IsPlaying()) State.Animation.Evaluate(Output);
    else EvaluateFfxClip(State, Output);
    Output.Curve.Set(ReplacedCurve, State.Animation.IsPlaying() ? 1.0f : 0.0f);

    State.Crossfade.Apply(Output);
}

void FFFXAnimNode_Pose::EvaluateFfxClip(FRuntime& State, FPoseContext& Output)
{
    const USkeletalMesh* TargetMesh = Output.AnimInstanceProxy->GetSkelMeshComponent()->GetSkeletalMeshAsset();
    if (!State.Writer.EnsureReady(State.Source->GetMesh(), TargetMesh, State.SourceRetargeter) || !State.Source->Evaluate(State.SourceLocalPose))
    {
        Output.ResetToRefPose();
        return;
    }

    if (State.Writer.Write(State.SourceLocalPose, Output)) State.WeaponBone->Write(State.Source->GetJointPose(), Output);
}

void FFFXAnimNode_Pose::GatherDebugData(FNodeDebugData& DebugData)
{
    const TCHAR* Playing = TEXT("playing FFX");
    if (!Runtime || !Runtime->Source) Playing = TEXT("ref pose");
    else if (Runtime->Animation.IsLoading()) Playing = TEXT("holding for a mod's animation");
    else if (Runtime->Animation.IsPlaying()) Playing = TEXT("playing a mod's animation");

    DebugData.AddDebugItem(FString::Printf(TEXT("%s (%s)"), *DebugData.GetNodeName(this), Playing));
}
