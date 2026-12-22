#pragma once

#include "CoreMinimal.h"

class FFFXSourcePoseMapper;
struct FFFXMeshSegment;
struct FFFXSkeletonJoint;
struct FReferenceSkeleton;

// Bot: FFX's segments skinned to a source skeleton, in UE component space. Each vertex's FFX influences move onto
// the source bones that carry their joints, merged per bone and normalized; where a bone's rest differs from FFX's
// bind (the rolled hands), its vertices are carried into that rest, blended by weight. The basis change is a
// reflection, so FFX's index winding is already the one UE's mesh builders take as front-facing.
namespace FFXBoundSegments
{
    struct FInfluence
    {
        int32 Bone   = 0;
        float Weight = 0.0f;
    };

    struct FSegment
    {
        TArray<FVector3f> Positions;
        TArray<FVector3f> Normals;
        TArray<FVector2f> UVs;
        TArray<TArray<FInfluence, TInlineAllocator<4>>> Influences;
        TArray<uint32> Indices;
    };

    // Bot: Takes FFX model-space points into component space as Bind takes vertices: through the basis change, then by
    // each influence's bone from where FFX's bind puts it to its rest.
    class FCarrier
    {
    public:
        FCarrier(const TArray<FFFXSkeletonJoint>& FfxJoints, const FFFXSourcePoseMapper& PoseMapper, const FReferenceSkeleton& Skeleton);

        FVector Carry(const FVector& FfxPosition, TConstArrayView<FInfluence> Influences) const;
        FVector CarryDirection(const FVector& FfxDirection, TConstArrayView<FInfluence> Influences) const;

        // Bot: The source bone an FFX joint's vertices ride.
        int32 BoneOf(int32 FfxJoint) const { return BoneByFfxJoint[FfxJoint]; }

    private:
        FMatrix ToComponent;
        TArray<FTransform> Carries;
        TArray<int32> BoneByFfxJoint;
    };

    TArray<FSegment> Bind(const TArray<FFFXMeshSegment>& Segments, const FCarrier& Carrier);

    TArray<FSegment> Bind(const TArray<FFFXMeshSegment>& Segments, const TArray<FFFXSkeletonJoint>& FfxJoints,
                          const FFFXSourcePoseMapper& PoseMapper, const FReferenceSkeleton& Skeleton);
}
