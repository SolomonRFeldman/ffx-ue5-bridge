#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"

#include "CharacterAnimation/Skeleton/FFXModelBasis.h"

FFFXMotionClipSampler::FFFXMotionClipSampler(TSharedRef<const FFFXMotionClip> InClip, TArray<int32> InClipBoneByJoint, const FFFXModelSkeleton& Model)
    : Clip(MoveTemp(InClip))
    , TranslationFactor(Model.TranslationFactor)
    , ClipBoneByFfxJoint(MoveTemp(InClipBoneByJoint))
    , RestLocal(Model.RestLocals())
{
    check(ClipBoneByFfxJoint.Num() == Model.Joints.Num());
    for (const FFFXSkeletonJoint& Joint : Model.Joints) AllJoints.Add(FfxParents.Add(Joint.ParentIndex));
}

void FFFXMotionClipSampler::WorldAtFrame(int32 Frame, const TArray<FMatrix>& Held, const TArray<int32>& Joints, FWorldMatrices& OutFfxWorld) const
{
    OutFfxWorld.SetNumUninitialized(FfxParents.Num());

    for (const int32 Joint : Joints)
    {
        const int32 ClipBone = ClipBoneByFfxJoint[Joint];
        const FMatrix Local  = ClipBone != INDEX_NONE ? Clip->LocalMatrix(Frame, ClipBone, TranslationFactor) : Held[Joint];

        OutFfxWorld[Joint] = FfxParents[Joint] != INDEX_NONE ? Local * OutFfxWorld[FfxParents[Joint]] : Local;
    }
}

void FFFXMotionClipSampler::JointPoseAtFrame(int32 Frame, const TArray<FMatrix>& Held, const TArray<int32>& Joints, TArray<FTransform>& OutComponentPose) const
{
    FWorldMatrices FfxWorld;
    WorldAtFrame(Frame, Held, Joints, FfxWorld);

    OutComponentPose.SetNumUninitialized(FfxParents.Num());
    for (const int32 Joint : Joints) OutComponentPose[Joint] = FFXModelBasis::ToUnreal(FfxWorld[Joint]);
}

void FFFXMotionClipSampler::SampleJointPositions(int32 FrameA, int32 FrameB, float Alpha, TArray<FVector>& OutPositions, const TArray<FMatrix>& Held,
                                                 const TArray<int32>& Joints) const
{
    FWorldMatrices AtA, AtB;
    WorldAtFrame(FrameA, Held, Joints, AtA);
    const bool bBlends = FrameA != FrameB && Alpha > 0.0f;
    if (bBlends) WorldAtFrame(FrameB, Held, Joints, AtB);

    OutPositions.SetNumUninitialized(FfxParents.Num());
    for (const int32 Joint : Joints)
    {
        const FVector Ffx = bBlends ? FMath::Lerp(AtA[Joint].GetOrigin(), AtB[Joint].GetOrigin(), double(Alpha)) : AtA[Joint].GetOrigin();
        OutPositions[Joint] = FFXModelBasis::PointToUnreal(Ffx);
    }
}

void FFFXMotionClipSampler::SampleJointPose(int32 FrameA, int32 FrameB, float Alpha, TArray<FTransform>& OutComponentPose, const TArray<FMatrix>* Held,
                                            const TArray<int32>* Joints) const
{
    check(FrameA >= 0 && FrameA < Clip->FrameCount && FrameB >= 0 && FrameB < Clip->FrameCount);
    const TArray<FMatrix>& HeldLocal = Held ? *Held : RestLocal;
    check(HeldLocal.Num() == FfxParents.Num());
    const TArray<int32>& Posed = Joints ? *Joints : AllJoints;

    JointPoseAtFrame(FrameA, HeldLocal, Posed, OutComponentPose);
    if (FrameA == FrameB || Alpha <= 0.0f) return;

    TArray<FTransform> LocalA;
    ToLocal(OutComponentPose, LocalA, &Posed);
    JointPoseAtFrame(FrameB, HeldLocal, Posed, OutComponentPose);
    BlendFrom(LocalA, Alpha, OutComponentPose, &Posed);
}

void FFFXMotionClipSampler::ToLocal(const TArray<FTransform>& ComponentPose, TArray<FTransform>& OutLocal, const TArray<int32>* Joints) const
{
    check(ComponentPose.Num() == FfxParents.Num());

    OutLocal.SetNumUninitialized(FfxParents.Num());
    for (const int32 Joint : Joints ? *Joints : AllJoints)
    {
        const int32 Parent = FfxParents[Joint];
        OutLocal[Joint] = Parent != INDEX_NONE ? ComponentPose[Joint].GetRelativeTransform(ComponentPose[Parent]) : ComponentPose[Joint];
    }
}

void FFFXMotionClipSampler::ToComponent(const TArray<FTransform>& LocalPose, TArray<FTransform>& OutComponentPose) const
{
    check(LocalPose.Num() == FfxParents.Num());

    OutComponentPose.SetNumUninitialized(FfxParents.Num());
    for (const int32 Joint : AllJoints)
    {
        const int32 Parent = FfxParents[Joint];
        OutComponentPose[Joint] = Parent != INDEX_NONE ? LocalPose[Joint] * OutComponentPose[Parent] : LocalPose[Joint];
    }
}

void FFFXMotionClipSampler::BlendFrom(const TArray<FTransform>& FromLocal, float Weight, TArray<FTransform>& InOutComponentPose, const TArray<int32>* Joints) const
{
    TArray<FTransform> ToLocalPose;
    ToLocal(InOutComponentPose, ToLocalPose, Joints);
    check(FromLocal.Num() == FfxParents.Num());

    for (const int32 Joint : Joints ? *Joints : AllJoints)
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
