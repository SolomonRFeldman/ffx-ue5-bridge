#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"

class FFFXMotionClipLibrary;
class FFFXSourcePoseMapper;
class UFFXSkeletonProfile;
class USkeletalMesh;
struct FFFXReferenceStance;

// Bot: One FFX model's motion on one skeleton profile's skeleton: the model's clip library, the profile's
// source skeleton, the runtime source mesh built from it, and the mapper from FFX's joint pose onto it.
// SourceMesh is transient; whoever caches this keeps it referenced.
struct FFXBRIDGE_API FFFXCharacterSource
{
    USkeletalMesh* SourceMesh = nullptr;
    TSharedPtr<FFFXMotionClipLibrary> Library;
    TSharedPtr<const FFFXSourcePoseMapper> PoseMapper;
    FFFXSourceSkeleton Skeleton;

    // Bot: Fails for a model the profile does not serve, or that can't take Reference's stance.
    static TSharedPtr<FFFXCharacterSource> Build(TSharedRef<FFFXMotionClipLibrary> Library, const UFFXSkeletonProfile& Profile,
                                                 const FFFXReferenceStance& Reference, FString& Error);
};
