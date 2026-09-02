#include "CharacterAnimation/Pose/FFXActorPoseSource.h"

#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"
#include "CharacterAnimation/Pose/FFXSourcePoseMapper.h"
#include "Engine/SkeletalMesh.h"

FFFXActorPoseSource::FFFXActorPoseSource(USkeletalMesh* InSourceMesh, TSharedRef<const FFFXSourcePoseMapper> InPoseMapper, FCurrentPose InCurrentPose)
    : SourceMesh(InSourceMesh)
    , PoseMapper(MoveTemp(InPoseMapper))
    , CurrentPose(MoveTemp(InCurrentPose))
{
}

const USkeletalMesh* FFFXActorPoseSource::GetMesh() const
{
    return SourceMesh;
}

void FFFXActorPoseSource::PreUpdate()
{
    ActorPose = CurrentPose();
}

bool FFFXActorPoseSource::Evaluate(TArray<FTransform>& OutLocalPose)
{
    if (!ActorPose.IsValid()) return false;

    ActorPose.Sampler->SampleJointPose(ActorPose.FrameA, ActorPose.FrameB, ActorPose.FrameAlpha, JointPose, ActorPose.Held.Get());
    PoseMapper->LocalPose(JointPose, OutLocalPose);
    BlendFromSnapshot(OutLocalPose);
    return true;
}

void FFFXActorPoseSource::BlendFromSnapshot(TArray<FTransform>& LocalPose)
{
    if (ActorPose.SwitchSerial != LastSwitchSerial)
    {
        LastSwitchSerial = ActorPose.SwitchSerial;
        BlendSnapshot = LastShownPose;
    }

    if (ActorPose.BlendWeight < 1.0f && BlendSnapshot.Num() == LocalPose.Num())
    {
        for (int32 Bone = 0; Bone < LocalPose.Num(); ++Bone)
        {
            LocalPose[Bone].Blend(BlendSnapshot[Bone], LocalPose[Bone], ActorPose.BlendWeight);
        }
    }

    LastShownPose = LocalPose;
}

void FFFXActorPoseSource::AddReferencedObjects(FReferenceCollector& Collector)
{
    Collector.AddReferencedObject(SourceMesh);
}
