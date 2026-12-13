#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"

#include "CharacterAnimation/Skeleton/FFXModelBasis.h"

namespace
{
    using FMatrixScratch = TArray<FMatrix, TInlineAllocator<128>>;
}

FFFXMotionClipSampler::FFFXMotionClipSampler(TSharedRef<const FFFXMotionClip> InClip, TArray<int32> InClipBoneByJoint, const FFFXModelSkeleton& Model)
    : Clip(MoveTemp(InClip))
    , TranslationFactor(Model.TranslationFactor)
    , ClipBoneByFfxJoint(MoveTemp(InClipBoneByJoint))
    , RestLocal(Model.RestLocals())
{
    check(ClipBoneByFfxJoint.Num() == Model.Joints.Num());
    for (const FFFXSkeletonJoint& Joint : Model.Joints) FfxParents.Add(Joint.ParentIndex);
}

void FFFXMotionClipSampler::JointPoseAtFrame(int32 Frame, const TArray<FMatrix>& Held, TArray<FTransform>& OutComponentPose) const
{
    FMatrixScratch FfxWorld;
    FfxWorld.SetNumUninitialized(FfxParents.Num());
    OutComponentPose.SetNumUninitialized(FfxParents.Num());

    for (int32 Joint = 0; Joint < FfxParents.Num(); ++Joint)
    {
        const int32 ClipBone = ClipBoneByFfxJoint[Joint];
        const FMatrix Local  = ClipBone != INDEX_NONE ? Clip->LocalMatrix(Frame, ClipBone, TranslationFactor) : Held[Joint];

        FfxWorld[Joint] = FfxParents[Joint] != INDEX_NONE ? Local * FfxWorld[FfxParents[Joint]] : Local;
        OutComponentPose[Joint] = FFXModelBasis::ToUnreal(FfxWorld[Joint]);
    }
}

void FFFXMotionClipSampler::SampleJointPose(int32 FrameA, int32 FrameB, float Alpha, TArray<FTransform>& OutComponentPose, const TArray<FMatrix>* Held) const
{
    check(FrameA >= 0 && FrameA < Clip->FrameCount && FrameB >= 0 && FrameB < Clip->FrameCount);
    const TArray<FMatrix>& HeldLocal = Held ? *Held : RestLocal;
    check(HeldLocal.Num() == FfxParents.Num());

    JointPoseAtFrame(FrameA, HeldLocal, OutComponentPose);
    if (FrameA == FrameB || Alpha <= 0.0f) return;

    TArray<FTransform> LocalA;
    ToLocal(OutComponentPose, LocalA);
    JointPoseAtFrame(FrameB, HeldLocal, OutComponentPose);
    BlendFrom(LocalA, Alpha, OutComponentPose);
}

void FFFXMotionClipSampler::ToLocal(const TArray<FTransform>& ComponentPose, TArray<FTransform>& OutLocal) const
{
    check(ComponentPose.Num() == FfxParents.Num());

    OutLocal.SetNumUninitialized(FfxParents.Num());
    for (int32 Joint = 0; Joint < FfxParents.Num(); ++Joint)
    {
        const int32 Parent = FfxParents[Joint];
        OutLocal[Joint] = Parent != INDEX_NONE ? ComponentPose[Joint].GetRelativeTransform(ComponentPose[Parent]) : ComponentPose[Joint];
    }
}

void FFFXMotionClipSampler::BlendFrom(const TArray<FTransform>& FromLocal, float Weight, TArray<FTransform>& InOutComponentPose) const
{
    TArray<FTransform> ToLocalPose;
    ToLocal(InOutComponentPose, ToLocalPose);
    check(FromLocal.Num() == FfxParents.Num());

    for (int32 Joint = 0; Joint < FfxParents.Num(); ++Joint)
    {
        FTransform Blended;
        Blended.Blend(FromLocal[Joint], ToLocalPose[Joint], Weight);

        const int32 Parent = FfxParents[Joint];
        InOutComponentPose[Joint] = Parent != INDEX_NONE ? Blended * InOutComponentPose[Parent] : Blended;
    }
}

void FFFXMotionClipSampler::WriteDriven(int32 Frame, TArray<FMatrix>& Held) const
{
    check(Frame >= 0 && Frame < Clip->FrameCount && Held.Num() == ClipBoneByFfxJoint.Num());

    for (int32 Joint = 0; Joint < ClipBoneByFfxJoint.Num(); ++Joint)
    {
        if (ClipBoneByFfxJoint[Joint] != INDEX_NONE) Held[Joint] = Clip->LocalMatrix(Frame, ClipBoneByFfxJoint[Joint], TranslationFactor);
    }
}
