#pragma once

#include "CharacterAnimation/Motion/FFXMotionClip.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

// Bot: Samples a clip as FFX poses its model: a component-space transform per FFX joint, Unreal
// basis. Joints the clip doesn't drive keep their rest or the given held pose. Immutable, any thread.
class FFXBRIDGE_API FFFXMotionClipSampler
{
public:
    FFFXMotionClipSampler(TSharedRef<const FFFXMotionClip> InClip, TArray<int32> InClipBoneByJoint, const FFFXModelSkeleton& Model);

    int32 GetFrameCount() const { return Clip->FrameCount; }

    // Bot: Blends two clip frames by Alpha, each joint relative to its FFX parent; callers choose the wrap.
    // Held is, per FFX joint, the parent-local matrix each joint the clip leaves alone keeps; null keeps rest.
    void SampleJointPose(int32 FrameA, int32 FrameB, float Alpha, TArray<FTransform>& OutComponentPose, const TArray<FMatrix>* Held = nullptr) const;

    // Bot: A component-space joint pose as each joint relative to its FFX parent, and the blend from such a pose to a
    // component-space one, in place. Parent-relative, so bone lengths hold.
    void ToLocal(const TArray<FTransform>& ComponentPose, TArray<FTransform>& OutLocal) const;
    void BlendFrom(const TArray<FTransform>& FromLocal, float Weight, TArray<FTransform>& InOutComponentPose) const;

    // Bot: Writes the joints this clip drives into Held as they stand at Frame: what FFX leaves in them
    // for the next clip.
    void WriteDriven(int32 Frame, TArray<FMatrix>& Held) const;

private:
    void JointPoseAtFrame(int32 Frame, const TArray<FMatrix>& Held, TArray<FTransform>& OutComponentPose) const;

    TSharedRef<const FFFXMotionClip> Clip;
    double TranslationFactor;

    TArray<int32>   FfxParents;
    TArray<int32>   ClipBoneByFfxJoint;
    TArray<FMatrix> RestLocal;
};
