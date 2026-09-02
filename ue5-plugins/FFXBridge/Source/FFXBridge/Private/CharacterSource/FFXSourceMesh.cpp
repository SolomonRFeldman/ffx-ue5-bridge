#include "CharacterSource/FFXSourceMesh.h"

#if WITH_EDITOR

#include "BoneWeights.h"
#include "CharacterAnimation/Pose/FFXSourcePoseMapper.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "MeshDescription.h"
#include "ReferenceSkeleton.h"
#include "SkeletalMeshAttributes.h"

namespace
{
    using FInfluence = UE::AnimationCore::FBoneWeight;
    using FInfluences = TArray<FInfluence, TInlineAllocator<4>>;

    // Bot: Per source bone, the transform from where FFX's bind pose puts the bone to its rest.
    TArray<FTransform> RestCarries(const TArray<FFFXSkeletonJoint>& FfxJoints, const FFFXSourcePoseMapper& PoseMapper, const FReferenceSkeleton& Skeleton)
    {
        TArray<FTransform> BindPose;
        PoseMapper.ComponentPose(FFXModelBasis::ToUnreal(FFFXSkeletonFile::BindWorldPoses(FfxJoints)), BindPose);

        const TArray<FTransform>& Locals = Skeleton.GetRefBonePose();
        TArray<FTransform> Rest, Carries;
        Rest.SetNum(Locals.Num());
        Carries.SetNum(Locals.Num());

        for (int32 Bone = 0; Bone < Locals.Num(); ++Bone)
        {
            const int32 Parent = Skeleton.GetParentIndex(Bone);
            Rest[Bone]    = Parent != INDEX_NONE ? Locals[Bone] * Rest[Parent] : Locals[Bone];
            Carries[Bone] = BindPose[Bone].Inverse() * Rest[Bone];
        }
        return Carries;
    }

    // Bot: The basis change is a reflection, so FFX's winding comes out as the one UE's mesh builder
    // takes as front-facing.
    void AddTriangles(const FFFXMeshSegment& Segment, const TArray<FVertexInstanceID>& Instances, FPolygonGroupID Group, FMeshDescription& Out)
    {
        for (int32 Corner = 0; Corner < Segment.Indices.Num(); Corner += 3)
        {
            const FVertexInstanceID Triangle[] = {
                Instances[Segment.Indices[Corner]], Instances[Segment.Indices[Corner + 1]], Instances[Segment.Indices[Corner + 2]] };
            Out.CreateTriangle(Group, MakeArrayView(Triangle));
        }
    }

    // Bot: The vertex's FFX influences moved onto the source bones that carry their joints, merged
    // per bone and normalized.
    void GatherInfluences(const FFFXMeshSegment& Segment, int32 Vertex, const TArray<int32>& BoneByFfxJoint, FInfluences& Out)
    {
        Out.Reset();
        float Total = 0.0f;

        for (int32 Influence = 0; Influence < 4; ++Influence)
        {
            const float Weight = Segment.Weights[Vertex][Influence];
            const int32 Bone   = BoneByFfxJoint[Segment.Joints[Vertex][Influence]];
            if (Weight <= 0.0f) continue;

            if (FInfluence* Existing = Out.FindByPredicate([Bone](const FInfluence& Found) { return Found.GetBoneIndex() == Bone; }))
            {
                Existing->SetWeight(Existing->GetWeight() + Weight);
            }
            else
            {
                Out.Emplace(static_cast<FBoneIndexType>(Bone), Weight);
            }
            Total += Weight;
        }

        for (FInfluence& Found : Out) Found.SetWeight(Found.GetWeight() / Total);
    }
}

void FFXSourceMesh::Build(const TArray<FFFXMeshSegment>& Segments, const TArray<FFFXSkeletonJoint>& FfxJoints, const FFFXSourcePoseMapper& PoseMapper,
                          const FReferenceSkeleton& Skeleton, FMeshDescription& Out)
{
    const TArray<FTransform> Carries = RestCarries(FfxJoints, PoseMapper, Skeleton);
    const TArray<int32>& BoneByFfxJoint = PoseMapper.GetBoneByFfxJoint();
    const FMatrix ToComponent = FFXModelBasis::PointMatrix();

    FSkeletalMeshAttributes Attributes(Out);
    Attributes.Register();
    const FPolygonGroupID Group = Out.CreatePolygonGroup();
    Attributes.GetPolygonGroupMaterialSlotNames()[Group] = MaterialSlot;

    FInfluences Influences;
    for (int32 SegmentIndex = 0; SegmentIndex < Segments.Num(); ++SegmentIndex)
    {
        const FFFXMeshSegment& Segment = Segments[SegmentIndex];

        TArray<FVertexInstanceID> Instances;
        Instances.Reserve(Segment.Positions.Num());

        for (int32 Vertex = 0; Vertex < Segment.Positions.Num(); ++Vertex)
        {
            GatherInfluences(Segment, Vertex, BoneByFfxJoint, Influences);

            const FVector Position = ToComponent.TransformPosition(FVector(Segment.Positions[Vertex]));
            const FVector Normal   = ToComponent.TransformVector(FVector(Segment.Normals[Vertex]));

            FVector BoundPosition = FVector::ZeroVector;
            FVector BoundNormal   = FVector::ZeroVector;
            for (const FInfluence& Influence : Influences)
            {
                const FTransform& Carry = Carries[Influence.GetBoneIndex()];
                BoundPosition += Carry.TransformPosition(Position) * Influence.GetWeight();
                BoundNormal   += Carry.TransformVectorNoScale(Normal) * Influence.GetWeight();
            }

            const FVertexID VertexID = Out.CreateVertex();
            Attributes.GetVertexPositions()[VertexID] = FVector3f(BoundPosition);
            Attributes.GetVertexSkinWeights().Set(VertexID, MakeArrayView(Influences));

            const FVertexInstanceID Instance = Out.CreateVertexInstance(VertexID);
            Attributes.GetVertexInstanceNormals()[Instance] = FVector3f(BoundNormal.GetSafeNormal());
            Attributes.GetVertexInstanceUVs().Set(Instance, 0, Segment.UVs[Vertex]);
            Instances.Add(Instance);
        }

        AddTriangles(Segment, Instances, Group, Out);
    }
}

#endif
