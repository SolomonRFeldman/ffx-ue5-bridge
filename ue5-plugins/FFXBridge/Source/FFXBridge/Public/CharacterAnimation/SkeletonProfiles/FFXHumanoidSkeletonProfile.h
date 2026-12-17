#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "FFXHumanoidSkeletonProfile.generated.h"

// Detects humanoid skeletons, cleans them up, and assigns standard humanoid bone names.
UCLASS(meta = (DisplayName = "Humanoid"))
class FFXBRIDGE_API UFFXHumanoidSkeletonProfile : public UFFXSkeletonProfile
{
    GENERATED_BODY()

public:
    virtual FString GetProfileName() const override { return TEXT("Humanoid"); }
    virtual bool BuildSkeleton(const FFFXModelSkeleton& Model, FFFXSourceSkeleton& Out, FString& Error) const override;
    virtual bool MeasureReference(const FFFXSourceSkeleton& Reference, FInstancedStruct& Out, FString& Error) const override;
    virtual bool ConformToReference(FFFXSourceSkeleton& Skeleton, const FFFXModelSkeleton& Model, const FInstancedStruct& Measurement, FString& Error) const override;
    virtual FFFXRigChains GetRigChains() const override;
};
