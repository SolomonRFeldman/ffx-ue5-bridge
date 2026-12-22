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

    void GatherInfluences(const FFFXMeshSegment& Segment, int32 Vertex, const FFXBoundSegments::FCarrier& Carrier, FInfluences& Out)
    {
        Out.Reset();
        float Total = 0.0f;

        for (int32 Influence = 0; Influence < 4; ++Influence)
        {
            const float Weight = Segment.Weights[Vertex][Influence];
            const int32 Bone   = Carrier.BoneOf(Segment.Joints[Vertex][Influence]);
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

FFXBoundSegments::FCarrier::FCarrier(const TArray<FFFXSkeletonJoint>& FfxJoints, const FFFXSourcePoseMapper& PoseMapper, const FReferenceSkeleton& Skeleton)
    : ToComponent(FFXModelBasis::PointMatrix())
    , Carries(RestCarries(FfxJoints, PoseMapper, Skeleton))
    , BoneByFfxJoint(PoseMapper.GetBoneByFfxJoint())
{
}

FVector FFXBoundSegments::FCarrier::Carry(const FVector& FfxPosition, TConstArrayView<FInfluence> Influences) const
{
    const FVector Position = ToComponent.TransformPosition(FfxPosition);
    FVector Carried = FVector::ZeroVector;
    for (const FInfluence& Influence : Influences) Carried += Carries[Influence.Bone].TransformPosition(Position) * Influence.Weight;
    return Carried;
}

FVector FFXBoundSegments::FCarrier::CarryDirection(const FVector& FfxDirection, TConstArrayView<FInfluence> Influences) const
{
    const FVector Direction = ToComponent.TransformVector(FfxDirection);
    FVector Carried = FVector::ZeroVector;
    for (const FInfluence& Influence : Influences) Carried += Carries[Influence.Bone].TransformVectorNoScale(Direction) * Influence.Weight;
    return Carried.GetSafeNormal();
}

TArray<FFXBoundSegments::FSegment> FFXBoundSegments::Bind(const TArray<FFFXMeshSegment>& Segments, const TArray<FFFXSkeletonJoint>& FfxJoints,
                                                          const FFFXSourcePoseMapper& PoseMapper, const FReferenceSkeleton& Skeleton)
{
    return Bind(Segments, FCarrier(FfxJoints, PoseMapper, Skeleton));
}

TArray<FFXBoundSegments::FSegment> FFXBoundSegments::Bind(const TArray<FFFXMeshSegment>& Segments, const FCarrier& Carrier)
{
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
            GatherInfluences(Segment, Vertex, Carrier, Influences);

            Out.Positions[Vertex] = FVector3f(Carrier.Carry(FVector(Segment.Positions[Vertex]), Influences));
            Out.Normals[Vertex]   = FVector3f(Carrier.CarryDirection(FVector(Segment.Normals[Vertex]), Influences));
        }
    }
    return Bound;
}
