#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"
#include "CharacterAnimation/Pose/FFXPoseSource.h"
#include "UObject/GCObject.h"

class FFFXSourcePoseMapper;

// Bot: An FFX actor's live clip, mapped onto a skeleton profile's source mesh.
class FFXBRIDGE_API FFFXActorPoseSource : public FFFXPoseSource, public FGCObject
{
public:
    // Bot: Called in PreUpdate, on the game thread: the actor's FFFXActorClipPlayer pose, brought up to date.
    using FCurrentPose = TFunction<const FFFXActorClipPose&()>;

    // Bot: Called in PreUpdate too, for a model worn on another actor's arm: that actor's pose, or false while nobody wears it.
    using FWearerPose = TFunction<bool(FFFXActorClipPose&)>;

    // Bot: InWearerPose is empty for any model but Rikku's claws.
    FFFXActorPoseSource(USkeletalMesh* InSourceMesh, TSharedRef<const FFFXSourcePoseMapper> InPoseMapper, FCurrentPose InCurrentPose, FWearerPose InWearerPose);

    virtual const USkeletalMesh* GetMesh() const override;
    virtual void PreUpdate() override;
    virtual void Update(float DeltaSeconds) override {}
    virtual bool Evaluate(TArray<FTransform>& OutLocalPose) override;

    // Bot: The pose PreUpdate took, until the next one.
    const FFFXActorClipPose& GetActorPose() const { return ActorPose; }
    // Bot: Evaluates the clip on its own until the next PreUpdate, for a consumer crossfading into it itself.
    void DropCrossfade() { ActorPose.BlendFrom.Reset(); }
    // Bot: FFX's joints in component space, as the last Evaluate sampled them.
    const TArray<FTransform>& GetJointPose() const { return JointPose; }

    virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
    virtual FString GetReferencerName() const override { return TEXT("FFFXActorPoseSource"); }

private:
    TObjectPtr<USkeletalMesh> SourceMesh;
    TSharedRef<const FFFXSourcePoseMapper> PoseMapper;
    FCurrentPose CurrentPose;
    FWearerPose WearerPose;

    FFFXActorClipPose ActorPose;
    FFFXActorClipPose Wearer;
    bool bWorn = false;
    TArray<FTransform> JointPose;
};
