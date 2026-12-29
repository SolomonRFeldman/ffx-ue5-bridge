#pragma once

#if WITH_EDITOR

#include "CoreMinimal.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

// Bot: A clip from the dev dump played, looping, on the skeleton of the model whose bank holds it, sampled as UFFXActorPoses
// samples FFX's: what FFX Face shows while no FFX actor drives it. Immutable, any thread.
class FFFXFacePreviewClip
{
public:
    // Bot: ClipPath is a dumped c<index>.fxmc, absolute or relative to the dump's motion folder.
    static TSharedPtr<const FFFXFacePreviewClip> Load(const FString& ClipPath, FString& Error);

    void Sample(double Seconds, TArray<FTransform>& OutJointPose) const;
    const FFFXModelSkeleton& GetModel() const { return Model; }

private:
    FFFXFacePreviewClip(FFFXModelSkeleton InModel, FFFXMotionClipSampler InSampler);

    FFFXModelSkeleton Model;
    FFFXMotionClipSampler Sampler;
};

#endif
