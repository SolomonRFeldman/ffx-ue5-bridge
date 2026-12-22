#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXBoundSegments.h"

struct FFFXClothData;
struct FFFXClothModel;
struct FFFXMeshSegment;
struct FFFXSkeletonJoint;
struct FglTFRuntimeBone;

// Bot: Builds a model's cloth from FFX's own: a point per particle and bone point of each patch, with its links, gravity,
// retention, triangles and colliders, placed in component space where the mesh is. Each particle gets a bone appended to
// Bones, and each painted vertex of a segment FFX gives a patch is skinned to the triangle FFX tied it to.
// Where FFX's cloth doesn't fit the mesh, the model is empty and the reason logged.
namespace FFXClothModelBuilder
{
    FFFXClothModel Build(const FFFXClothData& Ffx, const TArray<FFFXSkeletonJoint>& FfxJoints, const TArray<FFFXMeshSegment>& Segments,
                         const FFXBoundSegments::FCarrier& Carrier, TArray<FFXBoundSegments::FSegment>& Bound, TArray<FglTFRuntimeBone>& Bones);

    // Bot: A patch's gravity as a share of the world's.
    double GravityScale(double FfxGravity);

    // Bot: Finishes a model whose points, links and groups are set: the neighbours that turn each point and each group's
    // mass shares.
    void Finish(FFFXClothModel& Model);
}
