#include "Realization/FFXRealizedMeshBuilder.h"

#include "ActorReplacement/FFXCharacterSource.h"
#include "CharacterAnimation/Skeleton/FFXBoundSegments.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Realization/FFXMikkTangents.h"
#include "Realization/Cloth/FFXClothModel.h"
#include "Realization/Cloth/FFXClothModelBuilder.h"
#include "ReferenceSkeleton.h"

namespace
{
    TArray<FglTFRuntimeBone> ToBones(const FFFXCharacterSource& Source)
    {
        TArray<FglTFRuntimeBone> Bones;
        for (const FFFXRuntimeJoint& Joint : Source.Skeleton.RuntimeJoints())
        {
            FglTFRuntimeBone& Bone = Bones.AddDefaulted_GetRef();
            Bone.BoneName    = Joint.Name.ToString();
            Bone.ParentIndex = Joint.ParentIndex;
            Bone.Transform   = Joint.LocalTransform;
        }
        return Bones;
    }

    FglTFRuntimePrimitive ToPrimitive(const FFXBoundSegments::FSegment& Segment)
    {
        FglTFRuntimePrimitive Primitive;
        Primitive.Indices = Segment.Indices;
        // Bot: 8-bit skin weights truncate without renormalising, which sinks every blended vertex toward the mesh origin.
        Primitive.bHighPrecisionWeights = true;
        Primitive.Tangents = FFXMikkTangents::Compute(Segment.Positions, Segment.Normals, Segment.UVs, Segment.Indices);

        TArray<FVector2D>& UVs = Primitive.UVs.AddDefaulted_GetRef();
        TArray<FglTFRuntimeUInt16Vector4>& Joints = Primitive.Joints.AddDefaulted_GetRef();
        TArray<FVector4>& Weights = Primitive.Weights.AddDefaulted_GetRef();

        for (int32 Vertex = 0; Vertex < Segment.Positions.Num(); ++Vertex)
        {
            Primitive.Positions.Add(FVector(Segment.Positions[Vertex]));
            Primitive.Normals.Add(FVector(Segment.Normals[Vertex]));
            UVs.Add(FVector2D(Segment.UVs[Vertex]));

            FglTFRuntimeUInt16Vector4& Influencers = Joints.AddDefaulted_GetRef();
            FVector4& Weight = Weights.Add_GetRef(FVector4(0.0f, 0.0f, 0.0f, 0.0f));
            const auto& Influences = Segment.Influences[Vertex];
            uint16* Bone[] = { &Influencers.X, &Influencers.Y, &Influencers.Z, &Influencers.W };
            for (int32 Slot = 0; Slot < Influences.Num(); ++Slot)
            {
                *Bone[Slot]  = static_cast<uint16>(Influences[Slot].Bone);
                Weight[Slot] = Influences[Slot].Weight;
            }
        }
        return Primitive;
    }
}

bool FFXRealizedMeshBuilder::Prepare(const TArray<FFFXMeshSegment>& Segments, const FFFXModelSkeleton& Skeleton, const FFFXCharacterSource& Source,
                                     const FReferenceSkeleton& SourceSkeleton, FglTFRuntimeMeshLOD& OutLOD, FFFXClothModel& OutCloth, FString& Error)
{
    OutLOD.Skeleton    = ToBones(Source);
    OutLOD.bHasNormals = true;
    OutLOD.bHasUV      = true;

    const FFXBoundSegments::FCarrier Carrier(Skeleton.Joints, *Source.PoseMapper, SourceSkeleton);
    TArray<FFXBoundSegments::FSegment> Bound = FFXBoundSegments::Bind(Segments, Carrier);
    OutCloth = FFXClothModelBuilder::Build(Skeleton.Cloth, Skeleton.Joints, Segments, Carrier, Bound, OutLOD.Skeleton);
    for (const FFXBoundSegments::FSegment& Segment : Bound) OutLOD.Primitives.Add(ToPrimitive(Segment));

    if (OutLOD.Primitives.IsEmpty())
    {
        Error = TEXT("no segments");
        return false;
    }
    return true;
}
