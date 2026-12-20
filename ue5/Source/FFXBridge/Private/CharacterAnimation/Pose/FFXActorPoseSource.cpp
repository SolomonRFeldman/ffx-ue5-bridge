#include "CharacterAnimation/Pose/FFXActorPoseSource.h"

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

    ActorPose.SampleJointPose(JointPose);
    PoseMapper->LocalPose(JointPose, OutLocalPose);
    return true;
}

void FFFXActorPoseSource::AddReferencedObjects(FReferenceCollector& Collector)
{
    Collector.AddReferencedObject(SourceMesh);
}
