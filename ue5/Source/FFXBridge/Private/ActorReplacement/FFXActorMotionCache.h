#pragma once

#include "CoreMinimal.h"
#include "MotionReplacement/FFXMotionAnimationPreloader.h"
#include "UObject/GCObject.h"
#include "UObject/ObjectKey.h"

class FFFXMotionClipLibrary;
class FFXActorSkeletonMirror;
class FFXMotionBankMirror;
class UFFXChannelSubsystem;
class UFFXSkeletonProfile;
class USkeletalMesh;
struct FFFXCharacterSource;
struct FFFXReferenceStance;

// Bot: Each model's FFX motion and character sources, built from the mod's skeleton and motion bank mirrors
// once per model (and profile and reference), and dropped when FFX releases them.
class FFFXActorMotionCache : public FGCObject
{
public:
    explicit FFFXActorMotionCache(UFFXChannelSubsystem& InChannels);

    // Bot: Starts reading the banks FFX loaded, then loading the animations replacing their motions. Drops both for the
    // banks it unloaded, and the motion of models it released.
    void Sync();

    TSharedPtr<FFFXMotionClipLibrary> GetMotionLibrary(uint16 ModelId);
    TSharedPtr<const FFFXCharacterSource> GetCharacterSource(uint16 ModelId, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference);

    virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
    virtual FString GetReferencerName() const override { return TEXT("FFFXActorMotionCache"); }

private:
    void Fail(const FString& Reason);

    // Bot: The play world's, whose hub owns this cache.
    UFFXChannelSubsystem&              Channels;
    TSharedRef<FFXActorSkeletonMirror> Skeletons;
    TSharedRef<FFXMotionBankMirror>    Banks;
    FFXMotionAnimationPreloader        ReplacingAnimations;

    TMap<uint16, TSharedPtr<FFFXMotionClipLibrary>> MotionLibraries;
    TMap<TTuple<uint16, FObjectKey, FName>, TSharedPtr<const FFFXCharacterSource>> CharacterSources;
    TArray<TObjectPtr<USkeletalMesh>> SourceMeshes;

    TSet<FString> ReportedFailures;
};
