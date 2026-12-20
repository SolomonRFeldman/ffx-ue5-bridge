#include "CharacterAnimation/Skeleton/FFXBoundSegments.h"

#include "CharacterAnimation/Pose/FFXSourcePoseMapper.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "ReferenceSkeleton.h"

namespace
{
    using FInfluences = TArray<FFXBoundSegments::FInfluence, TInlineAllocator<4>>;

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

    void GatherInfluences(const FFFXMeshSegment& Segment, int32 Vertex, const TArray<int32>& BoneByFfxJoint, FInfluences& Out)
    {
        Out.Reset();
        float Total = 0.0f;

        for (int32 Influence = 0; Influence < 4; ++Influence)
        {
            const float Weight = Segment.Weights[Vertex][Influence];
            const int32 Bone   = BoneByFfxJoint[Segment.Joints[Vertex][Influence]];
            if (Weight <= 0.0f) continue;

            if (FFXBoundSegments::FInfluence* Existing = Out.FindByPredicate([Bone](const FFXBoundSegments::FInfluence& Found) { return Found.Bone == Bone; }))
            {
                Existing->Weight += Weight;
            }
            else
            {
                Out.Add({ Bone, Weight });
            }
            Total += Weight;
        }

        for (FFXBoundSegments::FInfluence& Found : Out) Found.Weight /= Total;
    }
}

TArray<FFXBoundSegments::FSegment> FFXBoundSegments::Bind(const TArray<FFFXMeshSegment>& Segments, const TArray<FFFXSkeletonJoint>& FfxJoints,
                                                          const FFFXSourcePoseMapper& PoseMapper, const FReferenceSkeleton& Skeleton)
{
    const TArray<FTransform> Carries = RestCarries(FfxJoints, PoseMapper, Skeleton);
    const TArray<int32>& BoneByFfxJoint = PoseMapper.GetBoneByFfxJoint();
    const FMatrix ToComponent = FFXModelBasis::PointMatrix();

    TArray<FSegment> Bound;
    Bound.Reserve(Segments.Num());

    for (const FFFXMeshSegment& Segment : Segments)
    {
        FSegment& Out = Bound.AddDefaulted_GetRef();
        Out.UVs     = Segment.UVs;
        Out.Indices = TArray<uint32>(Segment.Indices);

        const int32 VertexCount = Segment.Positions.Num();
        Out.Positions.SetNum(VertexCount);
        Out.Normals.SetNum(VertexCount);
        Out.Influences.SetNum(VertexCount);

        for (int32 Vertex = 0; Vertex < VertexCount; ++Vertex)
        {
            FInfluences& Influences = Out.Influences[Vertex];
            GatherInfluences(Segment, Vertex, BoneByFfxJoint, Influences);

            const FVector Position = ToComponent.TransformPosition(FVector(Segment.Positions[Vertex]));
            const FVector Normal   = ToComponent.TransformVector(FVector(Segment.Normals[Vertex]));

            FVector BoundPosition = FVector::ZeroVector;
            FVector BoundNormal   = FVector::ZeroVector;
            for (const FInfluence& Influence : Influences)
            {
                const FTransform& Carry = Carries[Influence.Bone];
                BoundPosition += Carry.TransformPosition(Position) * Influence.Weight;
                BoundNormal   += Carry.TransformVectorNoScale(Normal) * Influence.Weight;
            }

            Out.Positions[Vertex] = FVector3f(BoundPosition);
            Out.Normals[Vertex]   = FVector3f(BoundNormal.GetSafeNormal());
        }
    }
    return Bound;
}
