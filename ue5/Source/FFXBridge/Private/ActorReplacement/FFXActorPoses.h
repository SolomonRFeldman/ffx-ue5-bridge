#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/SkeletonProfiles/FFXReferenceStance.h"
#include "Effects/FFXModelPoint.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXActorPoses.generated.h"

class FFFXActorClipFeed;
class FFFXActorMotionCache;
class FFFXActorPoseSource;
class FFFXMotionClipLibrary;
class UFFXActor;
class UFFXSkeletonProfile;
struct FFFXActorClipPose;
struct FFFXCharacterSource;

// Bot: The pose each FFX actor holds, built from the clip UFFXActorSubsystem says FFX shows on it and the skeletons and motions FFX
// sends. Game thread.
UCLASS()
class UFFXActorPoses : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    // Bot: The model's FFX motion, no skeleton profile involved: its joints and every clip it plays, for an
    // FFFXActorClipPlayer. Built once per model and shared until FFX releases it; null, logged once, for a model with no
    // mirrored skeleton.
    TSharedPtr<FFFXMotionClipLibrary> GetMotionLibrary(uint16 ModelId);

    // Bot: GetMotionLibrary's motion on a skeleton profile's skeleton, conformed to Reference when it is set, built once per
    // model, profile and reference; null, logged once, for a model with none or one the profile does not serve.
    TSharedPtr<const FFFXCharacterSource> GetCharacterSource(uint16 ModelId, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference = {});

    // Bot: A new pose source on the FFX actor's clips, on Profile's skeleton, for one consumer such as an anim instance or
    // node. Every source on one actor shares its clip player. Null, logged, for a gone actor or a model the profile does not
    // serve.
    TSharedPtr<FFFXActorPoseSource> MakePoseSource(const UFFXActor& FfxActor, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference = {});

    // Bot: The FFX actor's clip pose this frame, the one its pose sources give: a component-space transform per FFX joint,
    // Unreal basis. Before FFX starts a clip, the held rest pose FFX draws it in. False for a gone actor.
    bool SampleJointPose(const UFFXActor& FfxActor, TArray<FTransform>& OutComponentPose);

    // Bot: Where that pose puts one of the model's points, in component space: at the origin where the model lacks it or has no pose,
    // as FFX does (FUN_008354F0).
    FVector SamplePoint(const UFFXActor& FfxActor, EFFXModelPoint Point);

    // Bot: Where to sample that pose, for a reader that samples it on another thread; false for a gone actor.
    bool TryGetClipPose(const UFFXActor& FfxActor, FFFXActorClipPose& OutPose);

private:
    // Bot: Runs once an update's channels are all in, before events and stand-ins ask for its poses.
    UFUNCTION()
    void FollowFfx();
    TSharedRef<FFFXActorClipFeed> EnsureClipFeed(const UFFXActor& FfxActor, TSharedRef<FFFXMotionClipLibrary> Library);

    TSharedPtr<FFFXActorMotionCache> Motion;
    TMap<TWeakObjectPtr<const UFFXActor>, TSharedRef<FFFXActorClipFeed>> ClipFeeds;
};
