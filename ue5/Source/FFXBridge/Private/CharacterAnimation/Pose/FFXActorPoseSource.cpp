#include "CharacterAnimation/Pose/FFXActorPoseSource.h"

#include "CharacterAnimation/Pose/FFXSourcePoseMapper.h"
#include "CharacterAnimation/Pose/FFXWornClaws.h"
#include "Engine/SkeletalMesh.h"

FFFXActorPoseSource::FFFXActorPoseSource(USkeletalMesh* InSourceMesh, TSharedRef<const FFFXSourcePoseMapper> InPoseMapper, FCurrentPose InCurrentPose, FWearerPose InWearerPose)
    : SourceMesh(InSourceMesh)
    , PoseMapper(MoveTemp(InPoseMapper))
    , CurrentPose(MoveTemp(InCurrentPose))
    , WearerPose(MoveTemp(InWearerPose))
{
}

const USkeletalMesh* FFFXActorPoseSource::GetMesh() const
{
    return SourceMesh;
}

void FFFXActorPoseSource::PreUpdate()
{
    ActorPose = CurrentPose();
    bWorn     = WearerPose && WearerPose(Wearer);
}

bool FFFXActorPoseSource::Evaluate(TArray<FTransform>& OutLocalPose)
{
    if (!ActorPose.IsValid()) return false;

    ActorPose.SampleJointPose(JointPose);
    if (bWorn) FFXWornClaws::TurnWithArm(ActorPose, Wearer, JointPose);
    PoseMapper->LocalPose(JointPose, OutLocalPose);
    return true;
}

void FFFXActorPoseSource::AddReferencedObjects(FReferenceCollector& Collector)
{
    Collector.AddReferencedObject(SourceMesh);
}
