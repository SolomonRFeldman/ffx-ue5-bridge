#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class UActorComponent;
class UFFXSkeletonProfile;
class UIKRetargeter;

// Bot: Model paths checked, by outcome; each problem names its model.
struct FFFXAnimationCheck
{
    TArray<FString> Fits;
    TArray<FString> Problems;
    TArray<FString> Unverified;
};

// Bot: Checks an actor animation component against each dumped model the ReplacementMap replaces with its
// actor class: the profile builds it, and the retargeter fits it or the target mesh shares bone names.
namespace FFXActorAnimationValidation
{
    // Bot: The Blueprint's generated class for a component template, the actor's class for an instance;
    // null for a component of no actor class.
    const UClass* ActorClassOf(const UActorComponent& Component);

    // Bot: TargetMeshVariable names the actor's skeletal mesh component, as FComponentReference::ComponentProperty does.
    FFFXAnimationCheck Check(const UClass& ActorClass, const UFFXSkeletonProfile* Profile, const UIKRetargeter* Retargeter, FName TargetMeshVariable);
}

#endif
