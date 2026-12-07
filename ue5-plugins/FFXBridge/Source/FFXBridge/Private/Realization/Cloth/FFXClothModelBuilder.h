#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXBoundSegments.h"

struct FFFXClothModel;
struct FFFXMeshSegment;
struct FglTFRuntimeBone;

// Bot: Makes FFX's cloth-painted segments simulatable: one piece per segment, its coincident vertices welded into
// points. Each free point gets a bone appended to Bones, and its vertices move onto that bone.
namespace FFXClothModelBuilder
{
    FFFXClothModel Build(const TArray<FFFXMeshSegment>& Segments, TArray<FFXBoundSegments::FSegment>& Bound, TArray<FglTFRuntimeBone>& Bones);

    // Bot: Gives a piece whose points are placed and pinned its triangles, links, tethers and mass shares. Indices are
    // its mesh's triangles, by vertex; PointByVertex takes a vertex to its point.
    void Link(FFFXClothModel& Piece, const TArray<uint32>& Indices, const TArray<int32>& PointByVertex);
}
