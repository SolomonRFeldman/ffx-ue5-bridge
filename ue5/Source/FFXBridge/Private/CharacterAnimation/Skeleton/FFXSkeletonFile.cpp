#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

#include "CharacterAnimation/Skeleton/FFXChrData.h"
#include "CharacterAnimation/Skeleton/FFXFxskCloth.h"
#include "CharacterAnimation/Skeleton/FFXFxskMesh.h"
#include "CharacterAnimation/Skeleton/FFXFxskReader.h"
#include "CharacterAnimation/Skeleton/FFXPartPlacement.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Optional.h"

namespace
{
    constexpr uint32 FxskMagic   = 0x4B535846; // 'FXSK'
    // Bot: The current version closes with the model's cloth; older dev dumps have none.
    constexpr uint32 FxskVersion      = 10;
    constexpr uint32 FxskClothless    = 5;

    // Bot: Holds the leading CHRDATA of a model with a few hundred bones; a longer one is read whole.
    constexpr int64 LeadingChrDataBytes = 16 * 1024;

    const FString SkeletonNodePrefix = TEXT("SkeletonNode_");

    TArray<FFFXClipRelation> ToClipRelations(const FFXFxsk::FChrData& Chr)
    {
        TArray<FFFXClipRelation> Relations;
        for (const FFXFxsk::FChrData::FRelation& Relation : Chr.Relations) Relations.Add({ Relation.SourceModel, Relation.BoneByChannel });
        return Relations;
    }

    using FFXFxsk::FPartPlacement;

    // Bot: A model's joints from its CHRDATA skeleton, with its meshes placed on them as FFX places them
    // (FFXFxsk::PlaceMeshes). A bone a skinned mesh carries takes that mesh's bind pose, which can differ
    // from CHRDATA's rest (m009's by up to 11 units); every other bone binds at its rest made invertible.
    class FModelAssembly
    {
    public:
        FModelAssembly(const FFXFxsk::FChrData& InChr, const FString& InPath)
            : Chr(InChr), Path(InPath)
        {
            MeshBindWorld.SetNum(Chr.Bones.Num());
            for (int32 Bone = 0; Bone < Chr.Bones.Num(); ++Bone)
            {
                FFFXSkeletonJoint& Joint = Joints.AddDefaulted_GetRef();
                Joint.Name        = SkeletonNodePrefix + FString::FromInt(Bone);
                Joint.ParentIndex = Chr.Bones[Bone].Parent;
                Joint.RestLocal   = Chr.RestLocal(Bone);
                FMemory::Memcpy(Joint.RestFields, Chr.Bones[Bone].Rest, sizeof(Joint.RestFields));
            }
        }

        // Bot: A skinned mesh's joints are a slice of the CHRDATA bones, by name, with the same parents
        // (m130 names SkeletonNode2_N; c999's parents disagree).
        bool AddSkinned(FFXFxsk::FMesh& Mesh, int32 MeshIndex, TArray<FFFXMeshSegment>* OutSegments, FString& Error)
        {
            const TArray<FMatrix> SliceWorld = FFFXSkeletonFile::BindWorldPoses(Mesh.Joints);

            TArray<int32> BoneBySlice;
            for (int32 Slice = 0; Slice < Mesh.Joints.Num(); ++Slice)
            {
                const FFFXSkeletonJoint& Joint = Mesh.Joints[Slice];
                const int32 Bone = FFFXSkeletonFile::SkeletonNodeIndex(Joint.Name);
                if (!Joints.IsValidIndex(Bone))
                {
                    Error = FString::Printf(TEXT("%s: mesh %d's joint %s is not one of its %d CHRDATA bones"), *Path, MeshIndex, *Joint.Name, Joints.Num());
                    return false;
                }

                const int32 SliceParentBone = Joint.ParentIndex != INDEX_NONE ? BoneBySlice[Joint.ParentIndex] : INDEX_NONE;
                if (SliceParentBone != Joints[Bone].ParentIndex)
                {
                    Error = FString::Printf(TEXT("%s: mesh %d parents %s under bone %d, CHRDATA under %d"), *Path, MeshIndex, *Joint.Name, SliceParentBone, Joints[Bone].ParentIndex);
                    return false;
                }

                MeshBindWorld[Bone] = SliceWorld[Slice];
                Joints[Bone].bWeighted |= Joint.bWeighted;
                Joints[Bone].bInSkinnedMesh = true;
                BoneBySlice.Add(Bone);
            }

            if (!OutSegments) return true;

            for (FFFXMeshSegment& Segment : Mesh.Segments)
            {
                for (FIntVector4& Influences : Segment.Joints)
                {
                    for (int32 Influence = 0; Influence < 4; ++Influence) Influences[Influence] = BoneBySlice[Influences[Influence]];
                }
                OutSegments->Add(MoveTemp(Segment));
            }
            return true;
        }

        // Bot: A rigid mesh rides its rigid part's bone.
        void AddRigid(FFXFxsk::FMesh& Mesh, const FPartPlacement& Placement)
        {
            const int32 Bone = Chr.Parts[Placement.Part].Bone;
            Joints[Bone].bWeighted = true;
            RigidParts.Emplace(Bone, MoveTemp(Mesh.Segments));
        }

        // Bot: Rigid vertices are bone-local; they are carried to the bone's bind pose and fixed to it.
        void Finish(uint16 ModelId, FFFXModelSkeleton& OutSkeleton, TArray<FFFXMeshSegment>* OutSegments)
        {
            TArray<FMatrix> World;
            World.SetNum(Joints.Num());

            for (int32 Bone = 0; Bone < Joints.Num(); ++Bone)
            {
                const int32 Parent = Joints[Bone].ParentIndex;
                World[Bone] = MeshBindWorld[Bone].IsSet() ? *MeshBindWorld[Bone]
                            : Parent != INDEX_NONE        ? Chr.BindableRestLocal(Bone) * World[Parent]
                                                          : Chr.BindableRestLocal(Bone);
                Joints[Bone].BindLocal = Parent != INDEX_NONE ? World[Bone] * World[Parent].Inverse() : World[Bone];
            }

            if (OutSegments)
            {
                for (TPair<int32, TArray<FFFXMeshSegment>>& Rigid : RigidParts)
                {
                    const FMatrix& BoneWorld = World[Rigid.Key];
                    for (FFFXMeshSegment& Segment : Rigid.Value)
                    {
                        for (FVector3f& Position : Segment.Positions) Position = FVector3f(FVector(BoneWorld.TransformPosition(FVector(Position))));
                        for (FVector3f& Normal : Segment.Normals)     Normal   = FVector3f(FVector(BoneWorld.TransformVector(FVector(Normal))).GetSafeNormal());

                        Segment.Joints.Init(FIntVector4(Rigid.Key), Segment.Positions.Num());
                        Segment.Weights.Init(FVector4f(1.0f, 0.0f, 0.0f, 0.0f), Segment.Positions.Num());
                        OutSegments->Add(MoveTemp(Segment));
                    }
                }
            }

            OutSkeleton.ModelId           = ModelId;
            OutSkeleton.Joints            = MoveTemp(Joints);
            OutSkeleton.Relations         = ToClipRelations(Chr);
            OutSkeleton.TranslationFactor = Chr.TranslationFactor;
            OutSkeleton.Points.Reset();
            for (const FFXFxsk::FChrData::FPoint& Point : Chr.Points)
            {
                OutSkeleton.Points.Add({ static_cast<EFFXModelPoint>(Point.Point), Point.Bone, Point.Offset });
            }
        }

    private:
        const FFXFxsk::FChrData& Chr;
        const FString& Path;
        TArray<FFFXSkeletonJoint> Joints;
        TArray<TOptional<FMatrix>> MeshBindWorld;
        TArray<TPair<int32, TArray<FFFXMeshSegment>>> RigidParts;
    };

    bool ReadLeadingChrData(FFXFxsk::FReader& Reader, const FString& Path, uint16& OutModelId, FFXFxsk::FChrData& OutChr, FString& Error, uint32* OutVersion = nullptr)
    {
        const uint32 Magic = Reader.Read<uint32>(), Version = Reader.Read<uint32>();
        if (OutVersion) *OutVersion = Version;
        if (Magic != FxskMagic || (Version != FxskVersion && Version != FxskClothless))
        {
            Error = FString::Printf(TEXT("%s is not an FXSK v%u dump"), *Path, FxskVersion);
            return false;
        }

        Reader.ReadString();
        OutModelId = Reader.Read<uint16>();
        if (OutChr.Read(Reader)) return true;

        Error = FString::Printf(TEXT("%s is cut short"), *Path);
        return false;
    }

    // Bot: Path names the payload in errors; it need not be a file. Geometry is decoded when OutSegments
    // is given.
    bool Parse(const TArray<uint8>& Bytes, const FString& Path, FFFXModelSkeleton& OutSkeleton, TArray<FFFXMeshSegment>* OutSegments, FString& Error)
    {
        FFXFxsk::FReader Reader{ Bytes };
        uint16 ModelId = 0;
        uint32 Version = 0;
        FFXFxsk::FChrData Chr;
        if (!ReadLeadingChrData(Reader, Path, ModelId, Chr, Error, &Version)) return false;

        for (const FFXFxsk::FChrData::FPoint& Point : Chr.Points)
        {
            if (Point.Point < FFXModelPoints::Count && Chr.Bones.IsValidIndex(Point.Bone)) continue;
            Error = FString::Printf(TEXT("%s: point %u is on bone %d of %d"), *Path, Point.Point, Point.Bone, Chr.Bones.Num());
            return false;
        }

        const int32 MeshCount = Reader.Read<int32>();
        if (OutSegments) OutSegments->Reset();

        TArray<FFXFxsk::FMesh> Meshes;
        Meshes.SetNum(MeshCount);
        for (FFXFxsk::FMesh& Mesh : Meshes) Mesh.Read(Reader, OutSegments != nullptr);
        if (Reader.bOverrun)
        {
            Error = FString::Printf(TEXT("%s is cut short"), *Path);
            return false;
        }

        const TArray<FPartPlacement> Placements = FFXFxsk::PlaceMeshes(Chr, Meshes);

        FModelAssembly Model(Chr, Path);
        for (int32 MeshIndex = 0; MeshIndex < MeshCount; ++MeshIndex)
        {
            if (Placements[MeshIndex].Kind == FPartPlacement::EKind::Unplaced)
            {
                Error = FString::Printf(TEXT("%s: no part places mesh %d"), *Path, MeshIndex);
                return false;
            }

            FFXFxsk::FMesh& Mesh = Meshes[MeshIndex];
            for (int32 Segment = 0; Segment < Mesh.Segments.Num(); ++Segment) Mesh.Segments[Segment].Id = { uint16(MeshIndex), uint16(Segment) };
            if (Mesh.IsRigid()) Model.AddRigid(Mesh, Placements[MeshIndex]);
            else if (!Model.AddSkinned(Mesh, MeshIndex, OutSegments, Error)) return false;
        }

        Model.Finish(ModelId, OutSkeleton, OutSegments);
        if (Version == FxskVersion && !FFXFxsk::ReadCloth(Reader, OutSkeleton.Cloth))
        {
            Error = FString::Printf(TEXT("%s's cloth is cut short"), *Path);
            return false;
        }
        return true;
    }
}

bool FFFXSkeletonFile::ParseSkeleton(const TArray<uint8>& Bytes, const FString& Label, FFFXModelSkeleton& Out, FString& Error)
{
    return Parse(Bytes, Label, Out, nullptr, Error);
}

bool FFFXSkeletonFile::ReadModel(const FString& Path, FFFXModelSkeleton& OutSkeleton, TArray<FFFXMeshSegment>& OutSegments, FString& Error)
{
    TArray<uint8> Bytes;
    FFileHelper::LoadFileToArray(Bytes, *Path);
    return Parse(Bytes, Path, OutSkeleton, &OutSegments, Error);
}

bool FFFXSkeletonFile::ParseModel(const TArray<uint8>& Bytes, const FString& Label, FFFXModelSkeleton& OutSkeleton, TArray<FFFXMeshSegment>& OutSegments, FString& Error)
{
    return Parse(Bytes, Label, OutSkeleton, &OutSegments, Error);
}

bool FFFXSkeletonFile::ReadClipOwners(const FString& Path, TArray<uint16>& OutOwners, FString& Error)
{
    const TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*Path));

    TArray<uint8> Bytes;
    Bytes.SetNumUninitialized(int32(FMath::Min(File->TotalSize(), LeadingChrDataBytes)));
    File->Serialize(Bytes.GetData(), Bytes.Num());

    FFFXModelSkeleton Skeleton;
    FFXFxsk::FChrData Chr;
    FFXFxsk::FReader Reader{ Bytes };
    if (!ReadLeadingChrData(Reader, Path, Skeleton.ModelId, Chr, Error))
    {
        if (!Reader.bOverrun || Bytes.Num() == File->TotalSize()) return false;

        Error.Reset();
        Bytes.SetNumUninitialized(int32(File->TotalSize()));
        File->Seek(0);
        File->Serialize(Bytes.GetData(), Bytes.Num());

        FFXFxsk::FReader Whole{ Bytes };
        if (!ReadLeadingChrData(Whole, Path, Skeleton.ModelId, Chr, Error)) return false;
    }

    Skeleton.Relations = ToClipRelations(Chr);
    OutOwners = Skeleton.ClipOwners();
    return true;
}

TArray<FMatrix> FFFXSkeletonFile::BindWorldPoses(const TArray<FFFXSkeletonJoint>& Joints)
{
    TArray<FMatrix> World;
    World.Reserve(Joints.Num());

    for (const FFFXSkeletonJoint& Joint : Joints)
    {
        World.Add(Joint.ParentIndex != INDEX_NONE ? Joint.BindLocal * World[Joint.ParentIndex] : Joint.BindLocal);
    }
    return World;
}

int32 FFFXSkeletonFile::SkeletonNodeIndex(const FString& JointName)
{
    if (!JointName.StartsWith(SkeletonNodePrefix, ESearchCase::CaseSensitive)) return INDEX_NONE;

    const FString Digits = JointName.RightChop(SkeletonNodePrefix.Len());
    return !Digits.IsEmpty() && Digits.IsNumeric() ? FCString::Atoi(*Digits) : INDEX_NONE;
}
