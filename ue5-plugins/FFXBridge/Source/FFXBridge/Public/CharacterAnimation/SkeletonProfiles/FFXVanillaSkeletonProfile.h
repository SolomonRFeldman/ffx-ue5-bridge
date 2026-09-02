#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "FFXVanillaSkeletonProfile.generated.h"

// One-to-one passthrough of FFX's skeleton.
UCLASS(meta = (DisplayName = "FFX"))
class FFXBRIDGE_API UFFXVanillaSkeletonProfile : public UFFXSkeletonProfile
{
    GENERATED_BODY()

public:
    virtual FString GetProfileName() const override { return TEXT("FFX"); }
    virtual bool BuildSkeleton(const FFFXModelSkeleton& Model, FFFXSourceSkeleton& Out, FString& Error) const override;
};
