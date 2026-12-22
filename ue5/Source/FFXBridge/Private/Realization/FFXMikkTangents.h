#pragma once

#include "CoreMinimal.h"

// Bot: Per-vertex MikkTSpace tangents for an indexed triangle list, in the basis UE's own mesh import bakes normal maps
// against: xyz the tangent, w the sign that turns cross(normal, tangent) into UE's bitangent.
namespace FFXMikkTangents
{
    TArray<FVector4> Compute(const TArray<FVector3f>& Positions, const TArray<FVector3f>& Normals, const TArray<FVector2f>& UVs,
                             const TArray<uint32>& Indices);
}
