#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "FFXDollSkeletonProfile.generated.h"

// Maps Lulu's doll skeleton bone names to standard humanoid bone names and cleans up the skeleton.
UCLASS(meta = (DisplayName = "Doll"))
class FFXBRIDGE_API UFFXDollSkeletonProfile : public UFFXSkeletonProfile
{
    GENERATED_BODY()

public:
    virtual FString GetProfileName() const override { return TEXT("Doll"); }
    virtual bool BuildSkeleton(const FFFXModelSkeleton& Model, FFFXSourceSkeleton& Out, FString& Error) const override;
    virtual FFFXRigChains GetRigChains() const override;
};
