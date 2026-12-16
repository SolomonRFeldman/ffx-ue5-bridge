#include "CharacterAnimation/Pose/FFXMotionAnimationPlayer.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"
#include "CharacterAnimation/Motion/FFXMotionClip.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"
#include "CharacterAnimation/Motion/FFXMotionKey.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Replacement/FFXReplacementSubsystem.h"

namespace
{
    // Bot: UE plays an animation on any skeleton by bone name, adjusting for how each rests. The root always matches.
    bool SharesBones(const UAnimSequence& Animation, const USkeletalMesh& Mesh)
    {
        const USkeleton* Skeleton = Animation.GetSkeleton();
        if (!Skeleton) return false;

        const FReferenceSkeleton& AnimationBones = Skeleton->GetReferenceSkeleton();
        for (int32 Bone = 1; Bone < AnimationBones.GetNum(); ++Bone)
        {
            if (Mesh.GetRefSkeleton().FindBoneIndex(AnimationBones.GetBoneName(Bone)) != INDEX_NONE) return true;
        }
        return false;
    }

    TSoftObjectPtr<UAnimSequence> FindReplacement(const FFFXActorClipStart& Clip)
    {
        constexpr int32 ReplacedPart = 1;
        if (Clip.Part != ReplacedPart) return nullptr;
        return UFFXReplacementSubsystem::Get().GetMotionReplacements().Find(Clip.MotionId, Clip.BankKey);
    }

    // Bot: A body waits on it, so it goes ahead of the rest of its bank.
    TSharedPtr<FStreamableHandle> RequestFirst(const TSoftObjectPtr<UAnimSequence>& Animation)
    {
        return UAssetManager::GetStreamableManager().RequestAsyncLoad(Animation.ToSoftObjectPath(), FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
    }
}

bool FFFXMotionAnimationPlayer::Follow(const FFFXActorClipPose& Shown, const USkeletalMesh& Mesh)
{
    const bool bNewClip = Shown.Clip.Version != ClipVersion;
    if (bNewClip)
    {
        ClipVersion = Shown.Clip.Version;
        Replacement = FindReplacement(Shown.Clip);
        Request = Replacement.IsPending() ? RequestFirst(Replacement) : nullptr;
    }

    const bool bStarts = bNewClip || IsLoading();
    if (Request && Request->IsLoadingInProgress()) return false;
    Request.Reset();

    if (bStarts) Animation.Reset(Choose(Shown, Mesh));
    if (Animation) Seconds = SecondsFor(Shown);
    return bStarts;
}

// Bot: Either way by FFX's own steps, so haste, slow and petrify still count.
float FFFXMotionAnimationPlayer::SecondsFor(const FFFXActorClipPose& Shown) const
{
    const float PlayLength = Animation->GetPlayLength();
    return Shown.LoopsEndlessly() ? FMath::Wrap(Shown.UnloopedFrame / FFFXMotionClip::FramesPerSecond, 0.0f, PlayLength)
                                  : FMath::Min(Shown.Frame() / FFFXMotionClip::FramesPerSecond, PlayLength);
}

const UAnimSequence* FFFXMotionAnimationPlayer::Choose(const FFFXActorClipPose& Shown, const USkeletalMesh& Mesh)
{
    if (Replacement.IsNull()) return nullptr;

    const FString Motion = FFXMotionKey::Of(Shown.Clip.MotionId);
    const UAnimSequence* Chosen = Replacement.Get();
    if (!Chosen)
    {
        Report(FString::Printf(TEXT("%s keeps FFX's clip: %s doesn't load"), *Motion, *Replacement.ToString()));
        return nullptr;
    }
    if (!SharesBones(*Chosen, Mesh))
    {
        Report(FString::Printf(TEXT("%s keeps FFX's clip on %s: it has none of the bones %s moves"), *Motion, *Mesh.GetName(), *Chosen->GetName()));
        return nullptr;
    }

    const float Frames = Chosen->GetPlayLength() * FFFXMotionClip::FramesPerSecond;
    const int32 FfxFrames = Shown.Sampler->GetFrameCount();
    if (!Shown.LoopsEndlessly() && !FMath::IsNearlyEqual(Frames, float(FfxFrames), 0.5f))
    {
        Report(FString::Printf(TEXT("%s is %.1f frames long, FFX's clip for %s %d: make it last %.4f s"), *Chosen->GetName(), Frames, *Motion, FfxFrames,
                               FfxFrames / FFFXMotionClip::FramesPerSecond));
    }
    return Chosen;
}

void FFFXMotionAnimationPlayer::Evaluate(FPoseContext& Output) const
{
    FAnimationPoseData PoseData(Output);
    Animation->GetAnimationPose(PoseData, FAnimExtractContext(static_cast<double>(Seconds)));
}

void FFFXMotionAnimationPlayer::Report(const FString& Problem)
{
    bool bReported = false;
    Reported.Add(Problem, &bReported);
    if (!bReported) UE_LOG(LogTemp, Error, TEXT("[motions] %s"), *Problem);
}
