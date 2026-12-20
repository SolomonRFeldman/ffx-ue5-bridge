#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/SkeletonProfiles/FFXRigChains.h"
#include "UObject/Object.h"
#include "FFXSkeletonProfile.generated.h"

struct FFFXModelSkeleton;
struct FInstancedStruct;
struct FFFXSourceSkeleton;

// Turns an FFX model's skeleton into the source skeleton its animations play on and retargeters read.
UCLASS(Abstract, Const)
class FFXBRIDGE_API UFFXSkeletonProfile : public UObject
{
    GENERATED_BODY()

public:
    // Bot: Names the profile in errors and the FFX Actors tab.
    virtual FString GetProfileName() const PURE_VIRTUAL(UFFXSkeletonProfile::GetProfileName, return FString(););

    // Bot: False, naming what did not fit, for a model the profile does not serve.
    virtual bool BuildSkeleton(const FFFXModelSkeleton& Model, FFFXSourceSkeleton& Out, FString& Error) const PURE_VIRTUAL(UFFXSkeletonProfile::BuildSkeleton, return false;);

    // Bot: Measures what ConformToReference needs from Reference, the model a retargeter was tuned on as this profile
    // builds it. Fails for a profile that implements none.
    virtual bool MeasureReference(const FFFXSourceSkeleton& Reference, FInstancedStruct& Out, FString& Error) const;

    // Bot: Rests Skeleton, built from Model, in the stance MeasureReference measured. False, naming what didn't fit.
    virtual bool ConformToReference(FFFXSourceSkeleton& Skeleton, const FFFXModelSkeleton& Model, const FInstancedStruct& Measurement, FString& Error) const;

    // Bot: The pelvis and chains Create IK Rig gives a rig on this profile's skeleton; none by default.
    virtual FFFXRigChains GetRigChains() const { return {}; }
};
