#include "ActorReplacement/FFXActorMotionCache.h"

#include "ActorReplacement/FFXCharacterSource.h"
#include "ActorReplacement/FFXModelPath.h"
#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXReferenceStance.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterAnimation/Transport/FFXActorSkeletonMirror.h"
#include "CharacterAnimation/Transport/FFXMotionBankMirror.h"
#include "Engine/SkeletalMesh.h"

FFFXActorMotionCache::FFFXActorMotionCache(UFFXChannelSubsystem& InChannels)
    : Channels(InChannels)
    , Skeletons(MakeShared<FFXActorSkeletonMirror>())
    , Banks(MakeShared<FFXMotionBankMirror>())
{
}

TSharedPtr<FFFXMotionClipLibrary> FFFXActorMotionCache::GetMotionLibrary(uint16 ModelId)
{
    if (const TSharedPtr<FFFXMotionClipLibrary>* Cached = MotionLibraries.Find(ModelId)) return *Cached;

    FString Error;
    FFFXModelSkeleton Model;
    TSharedPtr<FFFXMotionClipLibrary> Library;

    switch (FFXActorSkeletonMirror::FindSkeleton(Channels, ModelId, Model, Error))
    {
    // Bot: Not cached, so the model builds once the mod publishes its skeleton.
    case FFXActorSkeletonMirror::EResult::NotMirrored:
        Fail(FString::Printf(TEXT("no animations for %s: FFX hasn't sent its skeleton; see the mod's ActorAnimationModule log"), *FFXModelPath::Describe(ModelId)));
        return nullptr;
    case FFXActorSkeletonMirror::EResult::Invalid:
        Fail(FString::Printf(TEXT("no animations for %s: %s"), *FFXModelPath::Describe(ModelId), *Error));
        break;
    case FFXActorSkeletonMirror::EResult::Found:
        Library = MakeShared<FFFXMotionClipLibrary>(Banks, MoveTemp(Model));
        break;
    }

    MotionLibraries.Add(ModelId, Library);
    return Library;
}

TSharedPtr<const FFFXCharacterSource> FFFXActorMotionCache::GetCharacterSource(uint16 ModelId, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference)
{
    const TTuple<uint16, FObjectKey, FName> CacheKey(ModelId, FObjectKey(&Profile), Reference.Model);
    if (const TSharedPtr<const FFFXCharacterSource>* Cached = CharacterSources.Find(CacheKey)) return *Cached;

    const TSharedPtr<FFFXMotionClipLibrary> Library = GetMotionLibrary(ModelId);
    if (!Library) return nullptr;

    FString Error;
    const TSharedPtr<FFFXCharacterSource> Source = FFFXCharacterSource::Build(Library.ToSharedRef(), Profile, Reference, Error);

    if (Source) SourceMeshes.Add(Source->SourceMesh);
    else Fail(FString::Printf(TEXT("can't build %s on the %s skeleton profile: %s"), *FFXModelPath::Describe(ModelId), *Profile.GetProfileName(), *Error));

    CharacterSources.Add(CacheKey, Source);
    return Source;
}

void FFFXActorMotionCache::Sync()
{
    for (const FString& BankKey : Banks->Sync(Channels))
    {
        for (const auto& Cached : MotionLibraries)
        {
            if (Cached.Value) Cached.Value->ForgetBank(BankKey);
        }
        ReplacingAnimations.ForgetBank(BankKey);
    }

    Banks->ForEachReadBank([this](const FString& BankKey, const TArray<int32>& MotionIds) { ReplacingAnimations.LoadBank(BankKey, MotionIds); });

    for (const uint16 ModelId : Skeletons->TakeUnloaded(Channels))
    {
        MotionLibraries.Remove(ModelId);

        for (auto It = CharacterSources.CreateIterator(); It; ++It)
        {
            if (It->Key.Get<0>() != ModelId) continue;

            // Bot: A pose source still showing the mesh holds its own reference.
            if (It->Value) SourceMeshes.Remove(It->Value->SourceMesh);
            It.RemoveCurrent();
        }
    }
}

void FFFXActorMotionCache::AddReferencedObjects(FReferenceCollector& Collector)
{
    Collector.AddReferencedObjects(SourceMeshes);
}

void FFFXActorMotionCache::Fail(const FString& Reason)
{
    if (ReportedFailures.Contains(Reason)) return;
    ReportedFailures.Add(Reason);
    UE_LOG(LogTemp, Error, TEXT("[actor-hub] %s"), *Reason);
}
