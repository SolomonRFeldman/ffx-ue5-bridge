#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/StrongObjectPtr.h"

class UAnimSequence;
class USkeletalMesh;
struct FFFXActorClipPose;
struct FPoseContext;
struct FStreamableHandle;

// Bot: Plays the animation the listed mods give the motion FFX shows on one body, in place of FFX's clip. Chosen as FFX's clip
// starts and kept until its next.
class FFFXMotionAnimationPlayer
{
public:
    // Bot: Game thread, once a frame. True when FFX's clip changed since the last call, once its animation has loaded.
    bool Follow(const FFFXActorClipPose& Shown, const USkeletalMesh& Mesh);

    // Bot: While the animation for FFX's new clip loads, the body is to hold the pose it shows.
    bool IsLoading() const { return Request.IsValid(); }

    bool IsPlaying() const { return Animation.IsValid(); }
    const UAnimSequence* GetAnimation() const { return Animation.Get(); }

    // Bot: Any thread, while playing.
    void Evaluate(FPoseContext& Output) const;

private:
    const UAnimSequence* Choose(const FFFXActorClipPose& Shown, const USkeletalMesh& Mesh);
    float SecondsFor(const FFFXActorClipPose& Shown) const;
    void Report(const FString& Problem);

    TStrongObjectPtr<const UAnimSequence> Animation;
    TSoftObjectPtr<UAnimSequence> Replacement;
    TSharedPtr<FStreamableHandle> Request;
    uint32 ClipVersion = 0;
    float  Seconds = 0.0f;
    TSet<FString> Reported;
};
