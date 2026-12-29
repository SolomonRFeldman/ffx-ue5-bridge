#include "ActorReplacement/FFXActorPoses.h"

#include "ActorReplacement/FFXActorClipFeed.h"
#include "ActorReplacement/FFXActorMotionCache.h"
#include "ActorReplacement/FFXCharacterSource.h"
#include "Channels/FFXChannelSubsystem.h"
#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Pose/FFXActorPoseSource.h"
#include "CharacterAnimation/Pose/FFXWornClaws.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "Engine/Engine.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorPoses)

bool UFFXActorPoses::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXActorPoses::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UFFXActorSubsystem>();
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Motion = MakeShared<FFFXActorMotionCache>(Channels);
    Channels.OnReceived.AddUniqueDynamic(this, &UFFXActorPoses::FollowFfx);
}

void UFFXActorPoses::FollowFfx()
{
    Motion->Sync();
    for (auto Feed = ClipFeeds.CreateIterator(); Feed; ++Feed)
    {
        const UFFXActor* FfxActor = Feed->Key.Get();
        if (!FfxActor || !FfxActor->IsPresent()) Feed.RemoveCurrent();
    }
}

TSharedPtr<FFFXMotionClipLibrary> UFFXActorPoses::GetMotionLibrary(uint16 ModelId)
{
    return Motion->GetMotionLibrary(ModelId);
}

TSharedPtr<const FFFXCharacterSource> UFFXActorPoses::GetCharacterSource(uint16 ModelId, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference)
{
    return Motion->GetCharacterSource(ModelId, Profile, Reference);
}

TSharedPtr<FFFXActorPoseSource> UFFXActorPoses::MakePoseSource(const UFFXActor& FfxActor, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference)
{
    if (!FfxActor.IsPresent())
    {
        UE_LOG(LogTemp, Error, TEXT("[actor-poses] a pose was asked of %s after FFX took it away"), *FfxActor.GetModel());
        return nullptr;
    }

    const TSharedPtr<const FFFXCharacterSource> Source = GetCharacterSource(FfxActor.GetModelId(), Profile, Reference);
    if (!Source) return nullptr;

    FFFXActorPoseSource::FWearerPose WearerPose;
    if (FFXWornClaws::IsClaws(FfxActor.GetModelId()))
    {
        WearerPose = [WeakPoses = TWeakObjectPtr<UFFXActorPoses>(this), WeakClaws = TWeakObjectPtr<const UFFXActor>(&FfxActor)](FFFXActorClipPose& OutPose)
        {
            UFFXActorPoses* Poses = WeakPoses.Get();
            const UFFXActor* Claws = WeakClaws.Get();
            const UFFXActor* Wearer = Claws ? Claws->FindHolder() : nullptr;
            return Poses && Wearer && Poses->TryGetClipPose(*Wearer, OutPose);
        };
    }

    return MakeShared<FFFXActorPoseSource>(Source->SourceMesh, Source->PoseMapper.ToSharedRef(),
                                           [Feed = EnsureClipFeed(FfxActor, Source->Library.ToSharedRef())]() -> const FFFXActorClipPose& { return Feed->CurrentPose(); },
                                           MoveTemp(WearerPose));
}

bool UFFXActorPoses::SampleJointPose(const UFFXActor& FfxActor, TArray<FTransform>& OutComponentPose)
{
    FFFXActorClipPose Pose;
    if (!TryGetClipPose(FfxActor, Pose)) return false;

    Pose.SampleJointPose(OutComponentPose);
    return true;
}

FVector UFFXActorPoses::SamplePoint(const UFFXActor& FfxActor, EFFXModelPoint Point)
{
    TArray<FTransform> Pose;
    if (!SampleJointPose(FfxActor, Pose)) return FVector::ZeroVector;

    const TArray<FFFXSkeletonPoint>& Points = GetMotionLibrary(FfxActor.GetModelId())->GetModel().Points;
    const auto Find = [&Points](EFFXModelPoint Wanted) { return Points.FindByPredicate([Wanted](const FFFXSkeletonPoint& Each) { return Each.Point == Wanted; }); };
    const FFFXSkeletonPoint* Found = Find(Point);
    if (!Found) Found = Find(EFFXModelPoint::Root);
    return Found ? Pose[Found->Joint].TransformPosition(FFXModelBasis::PointToUnreal(Found->Offset)) : FVector::ZeroVector;
}

bool UFFXActorPoses::TryGetClipPose(const UFFXActor& FfxActor, FFFXActorClipPose& OutPose)
{
    if (!FfxActor.IsPresent()) return false;

    const TSharedPtr<FFFXMotionClipLibrary> Library = GetMotionLibrary(FfxActor.GetModelId());
    if (!Library) return false;

    OutPose = EnsureClipFeed(FfxActor, Library.ToSharedRef())->CurrentPose();
    return true;
}

TSharedRef<FFFXActorClipFeed> UFFXActorPoses::EnsureClipFeed(const UFFXActor& FfxActor, TSharedRef<FFFXMotionClipLibrary> Library)
{
    if (const TSharedRef<FFFXActorClipFeed>* Feed = ClipFeeds.Find(&FfxActor)) return *Feed;
    return ClipFeeds.Add(&FfxActor, MakeShared<FFFXActorClipFeed>(FfxActor, MoveTemp(Library)));
}
