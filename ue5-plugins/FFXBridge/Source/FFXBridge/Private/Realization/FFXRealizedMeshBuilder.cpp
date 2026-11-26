#include "Realization/FFXRealizedMeshBuilder.h"

#include "ActorReplacement/FFXCharacterSource.h"
#include "CharacterAnimation/Skeleton/FFXBoundSegments.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Engine/SkeletalMesh.h"
#include "Realization/Cloth/FFXClothModel.h"
#include "Realization/Cloth/FFXClothModelBuilder.h"
#include "glTFRuntimeAsset.h"
#include "glTFRuntimeFunctionLibrary.h"

namespace
{
    // Bot: glTFRuntime builds runtime meshes as a method of a parsed asset; an empty one is enough.
    const TCHAR* EmptyAsset = TEXT("{\"asset\":{\"version\":\"2.0\"}}");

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

USkeletalMesh* FFXRealizedMeshBuilder::Build(const TArray<FFFXMeshSegment>& Segments, const TArray<FFFXSkeletonJoint>& FfxJoints,
                                             const FFFXCharacterSource& Source, UObject* Outer, FFFXClothModel& OutCloth, FString& Error)
{
    TArray<FglTFRuntimeMeshLOD> LODs;
    FglTFRuntimeMeshLOD& LOD = LODs.AddDefaulted_GetRef();
    LOD.Skeleton    = ToBones(Source);
    LOD.bHasNormals = true;
    LOD.bHasUV      = true;

    TArray<FFXBoundSegments::FSegment> Bound = FFXBoundSegments::Bind(Segments, FfxJoints, *Source.PoseMapper, Source.SourceMesh->GetRefSkeleton());
    OutCloth = FFXClothModelBuilder::Build(Segments, Bound, LOD.Skeleton);
    for (const FFXBoundSegments::FSegment& Segment : Bound) LOD.Primitives.Add(ToPrimitive(Segment));

    if (LOD.Primitives.IsEmpty())
    {
        Error = TEXT("no segments");
        return nullptr;
    }

    UglTFRuntimeAsset* Asset = UglTFRuntimeFunctionLibrary::glTFLoadAssetFromString(EmptyAsset, FglTFRuntimeConfig());
    if (!Asset)
    {
        Error = TEXT("glTFRuntime couldn't start a parser");
        return nullptr;
    }

    FglTFRuntimeSkeletalMeshConfig Config;
    Config.Outer = Outer;

    USkeletalMesh* Mesh = Asset->LoadSkeletalMeshFromRuntimeLODs(LODs, INDEX_NONE, Config);
    if (!Mesh) Error = TEXT("glTFRuntime couldn't build the mesh (its errors are in the log)");
    return Mesh;
}
