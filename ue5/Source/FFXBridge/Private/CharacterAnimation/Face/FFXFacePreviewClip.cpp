#include "CharacterAnimation/Face/FFXFacePreviewClip.h"

#if WITH_EDITOR

#include "ActorReplacement/FFXModelPath.h"
#include "CharacterAnimation/Motion/FFXMotionBankKey.h"
#include "CharacterAnimation/Motion/FFXMotionClip.h"
#include "CharacterExtract/FFXExtractPaths.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

TSharedPtr<const FFFXFacePreviewClip> FFFXFacePreviewClip::Load(const FString& ClipPath, FString& Error)
{
    const FString Path = FPaths::IsRelative(ClipPath) ? FPaths::Combine(FFXExtractPaths::Motion(), ClipPath) : ClipPath;
    const FString Bank = FPaths::GetCleanFilename(FPaths::GetPath(Path));

    FString ModelPath;
    if (!Bank.StartsWith(TEXT("m")) || !Bank.Contains(TEXT("_")) || !FFXModelPath::ToPath(FFXMotionBankKey::Owner(Bank), ModelPath))
    {
        Error = FString::Printf(TEXT("%s isn't in a dumped motion bank folder (m<owner>_<bank>)"), *Path);
        return nullptr;
    }

    const FString SkeletonPath = FFXExtractPaths::Skeleton(ModelPath);
    TArray<uint8> SkeletonBytes;
    if (!FFileHelper::LoadFileToArray(SkeletonBytes, *SkeletonPath))
    {
        Error = FString::Printf(TEXT("no dumped skeleton %s; run Dump FFX while the game is open"), *SkeletonPath);
        return nullptr;
    }

    FFFXModelSkeleton Model;
    FFFXMotionClip Clip;
    if (!FFFXSkeletonFile::ParseSkeleton(SkeletonBytes, SkeletonPath, Model, Error) || !FFFXMotionClip::LoadFile(Path, Clip, Error)) return nullptr;
    if (Clip.FrameCount <= 0)
    {
        Error = FString::Printf(TEXT("%s has no frames"), *Path);
        return nullptr;
    }

    TArray<int32> ClipBoneByJoint = Model.BindClip(Model.ModelId, Clip.BoneCount);
    FFFXMotionClipSampler Sampler(MakeShared<const FFFXMotionClip>(MoveTemp(Clip)), MoveTemp(ClipBoneByJoint), Model);
    return MakeShareable(new FFFXFacePreviewClip(MoveTemp(Model), MoveTemp(Sampler)));
}

FFFXFacePreviewClip::FFFXFacePreviewClip(FFFXModelSkeleton InModel, FFFXMotionClipSampler InSampler)
    : Model(MoveTemp(InModel))
    , Sampler(MoveTemp(InSampler))
{
}

void FFFXFacePreviewClip::Sample(double Seconds, TArray<FTransform>& OutJointPose) const
{
    const double Frames = Seconds * FFFXMotionClip::FramesPerSecond;
    const int32 FrameCount = Sampler.GetFrameCount();
    const int32 Frame = static_cast<int32>(FMath::Fmod(FMath::FloorToDouble(Frames), double(FrameCount)));
    Sampler.SampleJointPose(Frame, (Frame + 1) % FrameCount, static_cast<float>(FMath::Frac(Frames)), OutJointPose);
}

#endif
