#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class FFFXSourcePoseMapper;
struct FFFXMeshSegment;
struct FFFXSkeletonJoint;
struct FMeshDescription;
struct FReferenceSkeleton;

// Bot: FFX's own mesh skinned to the source skeleton. Where a bone's rest differs from FFX's bind (the
// rolled hands), its vertices are carried into that rest, blended by weight.
namespace FFXSourceMesh
{
    inline const FName MaterialSlot = TEXT("FFXMesh");

    void Build(const TArray<FFFXMeshSegment>& Segments, const TArray<FFFXSkeletonJoint>& FfxJoints, const FFFXSourcePoseMapper& PoseMapper,
               const FReferenceSkeleton& Skeleton, FMeshDescription& Out);
}

#endif
