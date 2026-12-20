#include "CharacterAnimation/Skeleton/FFXPartPlacement.h"

#include "Algo/AllOf.h"
#include "CharacterAnimation/Skeleton/FFXChrData.h"
#include "CharacterAnimation/Skeleton/FFXFxskMesh.h"

TArray<FFXFxsk::FPartPlacement> FFXFxsk::PlaceMeshes(const FChrData& Chr, const TArray<FMesh>& Meshes)
{
    TArray<FPartPlacement> Placements;
    Placements.SetNum(Meshes.Num());

    if (Algo::AllOf(Chr.Parts, [](const FChrData::FPart& Part) { return Part.bSkinned; }))
    {
        for (FPartPlacement& Placement : Placements) Placement.Kind = FPartPlacement::EKind::Root;
        return Placements;
    }

    TSet<int32> NamedParts;
    for (const FMesh& Mesh : Meshes) NamedParts.Append(Mesh.SegmentModes);

    for (int32 Mesh = 0; Mesh < Meshes.Num(); ++Mesh)
    {
        int32 LastPart = Chr.Parts.IsValidIndex(Mesh) && !NamedParts.Contains(Mesh) ? Mesh : INDEX_NONE;
        for (const int32 Segment : Meshes[Mesh].SegmentModes)
        {
            if (Chr.Parts.IsValidIndex(Segment)) LastPart = FMath::Max(LastPart, Segment);
        }
        if (LastPart == INDEX_NONE) continue;

        Placements[Mesh].Kind = Chr.Parts[LastPart].bSkinned ? FPartPlacement::EKind::Root : FPartPlacement::EKind::RigidPart;
        Placements[Mesh].Part = LastPart;
    }
    return Placements;
}
