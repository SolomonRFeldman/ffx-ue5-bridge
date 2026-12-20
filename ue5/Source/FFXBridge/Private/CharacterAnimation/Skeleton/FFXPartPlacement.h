#pragma once

#include "CoreMinimal.h"

namespace FFXFxsk
{
    struct FChrData;
    struct FMesh;

    // Bot: Where FUN_0082fe00 leaves one of a model's meshes: on the actor root, on a rigid part's bone,
    // or nowhere (no part places it, as in s031).
    struct FPartPlacement
    {
        enum class EKind : uint8 { Root, RigidPart, Unplaced };

        EKind Kind = EKind::Unplaced;
        int32 Part = INDEX_NONE;
    };

    // Bot: Every mesh rides the root when every part is skinned or there are none. Otherwise a mesh rides the last part
    // that names it: by a segment of the part's index, or, for a part no segment names, by the mesh's own index. A
    // skinned part puts it on the root.
    TArray<FPartPlacement> PlaceMeshes(const FChrData& Chr, const TArray<FMesh>& Meshes);
}
