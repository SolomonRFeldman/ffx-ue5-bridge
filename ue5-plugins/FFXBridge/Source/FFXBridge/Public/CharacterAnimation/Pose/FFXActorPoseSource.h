#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"
#include "CharacterAnimation/Pose/FFXPoseSource.h"
#include "UObject/GCObject.h"

class FFFXSourcePoseMapper;

// Bot: An FFX actor's live clip, mapped onto a skeleton profile's source mesh. On a clip switch the pose
// blends from a snapshot of the last pose given, as FFX moves current values toward the new clip.
class FFXBRIDGE_API FFFXActorPoseSource : public FFFXPoseSource, public FGCObject
{
public:
    // Bot: Called in PreUpdate, on the game thread: the actor's FFFXActorClipPlayer pose, brought up to date.
    using FCurrentPose = TFunction<const FFFXActorClipPose&()>;

    FFFXActorPoseSource(USkeletalMesh* InSourceMesh, TSharedRef<const FFFXSourcePoseMapper> InPoseMapper, FCurrentPose InCurrentPose);

    virtual const USkeletalMesh* GetMesh() const override;
    virtual void PreUpdate() override;
    virtual void Update(float DeltaSeconds) override {}
    virtual bool Evaluate(TArray<FTransform>& OutLocalPose) override;

    virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
    virtual FString GetReferencerName() const override { return TEXT("FFFXActorPoseSource"); }

private:
    void BlendFromSnapshot(TArray<FTransform>& LocalPose);

    TObjectPtr<USkeletalMesh> SourceMesh;
    TSharedRef<const FFFXSourcePoseMapper> PoseMapper;
    FCurrentPose CurrentPose;

    FFFXActorClipPose ActorPose;
    TArray<FTransform> JointPose;
    TArray<FTransform> BlendSnapshot;
    TArray<FTransform> LastShownPose;
    uint32 LastSwitchSerial = 0;
};
