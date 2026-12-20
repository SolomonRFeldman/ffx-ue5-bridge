#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"

#include "StructUtils/InstancedStruct.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSkeletonProfile)

bool UFFXSkeletonProfile::MeasureReference(const FFFXSourceSkeleton& Reference, FInstancedStruct& Out, FString& Error) const
{
    Error = TEXT("it measures no reference; implement MeasureReference, or clear Reference Model");
    return false;
}

bool UFFXSkeletonProfile::ConformToReference(FFFXSourceSkeleton& Skeleton, const FFFXModelSkeleton& Model, const FInstancedStruct& Measurement, FString& Error) const
{
    Error = TEXT("it conforms to no reference; implement ConformToReference, or clear Reference Model");
    return false;
}
