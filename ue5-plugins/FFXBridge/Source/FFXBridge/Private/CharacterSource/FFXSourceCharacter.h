#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"
#include "CharacterSource/FFXSourceNaming.h"

class FFFXMotionNameTable;
class FFFXSourcePoseMapper;
class UAnimSequence;
class UFFXSkeletonProfile;
class USkeletalMesh;

// Bot: What one source library refresh did, for its log and toast.
struct FFFXSourceReport
{
    TArray<FString> Written;
    TArray<FString> Errors;
    int32 Characters = 0;
    int32 Clips = 0;
};

// Bot: One mounted model's generated assets on its skeleton profile's skeleton, in the model's folder:
// FFX's mesh, every part of it, and every dumped clip it plays, its own and its related models',
// rewritten when its dump changes. Unmount closes their editors and removes them.
class FFFXSourceCharacter
{
public:
    FFFXSourceCharacter(FFFXSourceModel InModel, const UFFXSkeletonProfile& InProfile);

    bool HasMesh() const { return Mesh != nullptr; }

    bool BuildMesh(FFFXSourceReport& Report);
    void RefreshAnimations(const FFFXMotionNameTable& Names, FFFXSourceReport& Report);
    void Unmount();

private:
    struct FGeneratedAnimation
    {
        UAnimSequence* Anim = nullptr;
        uint32 Checksum = 0;
    };

    // Bot: Folder is relative to the character's: the bank's, under the owner's number for a related model's.
    struct FDumpedClip
    {
        FString Path;
        FString Folder;
        uint16  Owner = 0;
        int32   Index = INDEX_NONE;
    };

    TArray<FDumpedClip> FindDumpedClips(FFFXSourceReport& Report) const;
    FString UniqueAnimationName(const FString& AnimationFolder, const FString& MotionName, int32 ClipIndex) const;

    FFFXSourceModel Model;
    const UFFXSkeletonProfile* Profile;
    FFFXModelSkeleton Skeleton;
    FFFXSourceSkeleton SourceSkeleton;
    TSharedPtr<const FFFXSourcePoseMapper> PoseMapper;
    USkeletalMesh* Mesh = nullptr;
    TMap<FString, FGeneratedAnimation> AnimationsByPath;
};

#endif
