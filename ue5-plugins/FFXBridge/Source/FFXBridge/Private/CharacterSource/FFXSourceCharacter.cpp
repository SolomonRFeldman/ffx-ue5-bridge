#include "CharacterSource/FFXSourceCharacter.h"

#if WITH_EDITOR

#include "ActorReplacement/FFXModelPath.h"
#include "Animation/AnimSequence.h"
#include "CharacterAnimation/Motion/FFXMotionBankKey.h"
#include "CharacterAnimation/Motion/FFXMotionClip.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"
#include "CharacterAnimation/Motion/FFXMotionNameTable.h"
#include "CharacterAnimation/Pose/FFXSourcePoseMapper.h"
#include "CharacterAnimation/SkeletonProfiles/FFXReferenceStance.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "CharacterExtract/FFXRuntimeSkeleton.h"
#include "CharacterSource/FFXSourceAssets.h"
#include "CharacterSource/FFXSourceMesh.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/FileManager.h"
#include "MeshDescription.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ReferenceSkeleton.h"

FFFXSourceCharacter::FFFXSourceCharacter(FFFXSourceModel InModel, const UFFXSkeletonProfile& InProfile)
    : Model(MoveTemp(InModel))
    , Profile(&InProfile)
{
}

bool FFFXSourceCharacter::BuildMesh(FFFXSourceReport& Report)
{
    FString Error;
    TArray<FFFXMeshSegment> Segments;
    FReferenceSkeleton RefSkeleton;
    FMeshDescription Geometry;

    if (!FFFXSkeletonFile::ReadModel(FFXExtractPaths::Skeleton(Model.Path), Skeleton, Segments, Error))
    {
        Report.Errors.Add(FString::Printf(TEXT("%s: %s"), *Model.Path, *Error));
        return false;
    }

    if (!FFFXSourceSkeleton::Build(*Profile, Skeleton, FFFXReferenceStance(), SourceSkeleton, Error))
    {
        Report.Errors.Add(FString::Printf(TEXT("%s on %s: %s"), *Model.Path, *Profile->GetProfileName(), *Error));
        return false;
    }

    const TArray<FFFXSkeletonJoint>& FfxJoints = Skeleton.Joints;
    FFFXRuntimeSkeleton::BuildRefSkeleton(SourceSkeleton.RuntimeJoints(), RefSkeleton);
    PoseMapper = MakeShared<FFFXSourcePoseMapper>(FfxJoints, SourceSkeleton);

    FFXSourceMesh::Build(Segments, FfxJoints, *PoseMapper, RefSkeleton, Geometry);
    Mesh = FFXSourceAssets::CreateSkeletalMesh(Model.Folder, *Model.Number, RefSkeleton, Geometry, FFXSourceMesh::MaterialSlot);
    return true;
}

// Bot: Every c<index>.fxmc in the bank folders (m<owner:X4>_*) of each model whose clips this one plays,
// in owner, bank, then index order.
TArray<FFFXSourceCharacter::FDumpedClip> FFFXSourceCharacter::FindDumpedClips(FFFXSourceReport& Report) const
{
    const FString MotionDirectory = FFXExtractPaths::Motion();

    TArray<FDumpedClip> Clips;
    for (const uint16 Owner : Skeleton.ClipOwners())
    {
        FString OwnerFolder;
        if (Owner != Model.ModelId)
        {
            FString OwnerPath;
            FFXModelPath::ToPath(Owner, OwnerPath);
            OwnerFolder = FPaths::GetCleanFilename(OwnerPath);
        }

        TArray<FString> Banks;
        IFileManager::Get().FindFiles(Banks, *(MotionDirectory / FFXMotionBankKey::OwnerPrefix(Owner) + TEXT("*")), false, true);
        Banks.Sort();

        for (const FString& Bank : Banks)
        {
            TArray<FString> Files;
            IFileManager::Get().FindFiles(Files, *(MotionDirectory / Bank / TEXT("c*.fxmc")), true, false);

            const FString AnimationFolder = OwnerFolder.IsEmpty() ? FFXSourceNaming::BankFolder(Bank) : OwnerFolder / FFXSourceNaming::BankFolder(Bank);
            TArray<FDumpedClip> BankClips;
            for (const FString& File : Files)
            {
                BankClips.Add({ MotionDirectory / Bank / File, AnimationFolder, Owner, FCString::Atoi(*FPaths::GetBaseFilename(File).Mid(1)) });
            }
            BankClips.Sort([](const FDumpedClip& A, const FDumpedClip& B) { return A.Index < B.Index; });
            Clips.Append(MoveTemp(BankClips));
        }
    }
    return Clips;
}

void FFFXSourceCharacter::RefreshAnimations(const FFFXMotionNameTable& Names, FFFXSourceReport& Report)
{
    for (const FDumpedClip& Dumped : FindDumpedClips(Report))
    {
        ++Report.Clips;

        TArray<uint8> Bytes;
        FFileHelper::LoadFileToArray(Bytes, *Dumped.Path);

        FGeneratedAnimation& Generated = AnimationsByPath.FindOrAdd(Dumped.Path);
        const uint32 Checksum = FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
        if (Generated.Anim && Generated.Checksum == Checksum) continue;

        FString Error;
        FFFXMotionClip Clip;
        if (!FFFXMotionClip::LoadFile(Dumped.Path, Clip, Error))
        {
            Report.Errors.Add(Error);
            continue;
        }
        TArray<int32> ClipBoneByJoint = Skeleton.BindClip(Dumped.Owner, Clip.BoneCount);

        if (!Generated.Anim)
        {
            const FString AnimationFolder = Model.Folder / Dumped.Folder;
            Generated.Anim = FFXSourceAssets::CreateAnimation(AnimationFolder, UniqueAnimationName(AnimationFolder, Names.Find(Clip.GlobalMotionId), Dumped.Index), *Mesh);
        }

        const FReferenceSkeleton& MeshSkeleton = Mesh->GetRefSkeleton();
        const FFFXMotionClipSampler Sampler(MakeShared<const FFFXMotionClip>(MoveTemp(Clip)), MoveTemp(ClipBoneByJoint), Skeleton);

        FFXSourceAssets::WriteAnimation(*Generated.Anim, Sampler, *PoseMapper, MeshSkeleton);
        Generated.Checksum = Checksum;
        Report.Written.Add(Generated.Anim->GetName());
    }
}

void FFFXSourceCharacter::Unmount()
{
    for (const TPair<FString, FGeneratedAnimation>& Generated : AnimationsByPath) FFXSourceAssets::Remove(Generated.Value.Anim);
    AnimationsByPath.Reset();

    if (Mesh)
    {
        FFXSourceAssets::Remove(Mesh->GetSkeleton());
        FFXSourceAssets::Remove(Mesh);
        Mesh = nullptr;
    }
    FFXSourceAssets::RemoveFolder(Model.Folder, FFXSourceNaming::Root);
}

// Bot: Two clips can share their first motion; later ones take their clip index as a suffix.
FString FFFXSourceCharacter::UniqueAnimationName(const FString& AnimationFolder, const FString& MotionName, int32 ClipIndex) const
{
    const FString Name = FFXSourceNaming::ClipName(Model, MotionName, ClipIndex);
    const bool bTaken = FindObject<UAnimSequence>(nullptr, *FFXSourceNaming::ObjectPath(AnimationFolder, Name)) != nullptr;
    return bTaken ? FString::Printf(TEXT("%s_clip%d"), *Name, ClipIndex) : Name;
}

#endif
