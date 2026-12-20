#include "CharacterSource/FFXSourceMesh.h"

#if WITH_EDITOR

#include "BoneWeights.h"
#include "CharacterAnimation/Skeleton/FFXBoundSegments.h"
#include "MeshDescription.h"
#include "ReferenceSkeleton.h"
#include "SkeletalMeshAttributes.h"

void FFXSourceMesh::Build(const TArray<FFFXMeshSegment>& Segments, const TArray<FFFXSkeletonJoint>& FfxJoints, const FFFXSourcePoseMapper& PoseMapper,
                          const FReferenceSkeleton& Skeleton, FMeshDescription& Out)
{
    FSkeletalMeshAttributes Attributes(Out);
    Attributes.Register();
    const FPolygonGroupID Group = Out.CreatePolygonGroup();
    Attributes.GetPolygonGroupMaterialSlotNames()[Group] = MaterialSlot;

    TArray<UE::AnimationCore::FBoneWeight, TInlineAllocator<4>> Weights;
    for (const FFXBoundSegments::FSegment& Segment : FFXBoundSegments::Bind(Segments, FfxJoints, PoseMapper, Skeleton))
    {
        TArray<FVertexInstanceID> Instances;
        Instances.Reserve(Segment.Positions.Num());

        for (int32 Vertex = 0; Vertex < Segment.Positions.Num(); ++Vertex)
        {
            Weights.Reset();
            for (const FFXBoundSegments::FInfluence& Influence : Segment.Influences[Vertex])
            {
                Weights.Emplace(static_cast<FBoneIndexType>(Influence.Bone), Influence.Weight);
            }

            const FVertexID VertexID = Out.CreateVertex();
            Attributes.GetVertexPositions()[VertexID] = Segment.Positions[Vertex];
            Attributes.GetVertexSkinWeights().Set(VertexID, MakeArrayView(Weights));

            const FVertexInstanceID Instance = Out.CreateVertexInstance(VertexID);
            Attributes.GetVertexInstanceNormals()[Instance] = Segment.Normals[Vertex];
            Attributes.GetVertexInstanceUVs().Set(Instance, 0, Segment.UVs[Vertex]);
            Instances.Add(Instance);
        }

        for (int32 Corner = 0; Corner < Segment.Indices.Num(); Corner += 3)
        {
            const FVertexInstanceID Triangle[] = {
                Instances[Segment.Indices[Corner]], Instances[Segment.Indices[Corner + 1]], Instances[Segment.Indices[Corner + 2]] };
            Out.CreateTriangle(Group, MakeArrayView(Triangle));
        }
    }
}

#endif
