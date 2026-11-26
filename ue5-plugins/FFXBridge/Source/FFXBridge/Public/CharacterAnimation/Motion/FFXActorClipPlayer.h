#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Transport/FFXActorAnimationChannel.h"

class FFFXMotionClipLibrary;
class FFFXMotionClipSampler;

// Bot: Where to sample an actor's current clip this frame, how far the switch to it has blended and from which
// parent-relative pose, and the pose its FFX joints hold where the clip does not drive them. Every reader samples
// the same pose from it, on any thread.
struct FFFXActorClipPose
{
    TSharedPtr<const FFFXMotionClipSampler> Sampler;
    TSharedPtr<const TArray<FMatrix>> Held;
    int32  FrameA = 0;
    int32  FrameB = 0;
    float  FrameAlpha = 0.0f;
    TSharedPtr<const TArray<FTransform>> BlendFrom;
    float  BlendWeight = 1.0f;

    bool IsValid() const { return Sampler.IsValid(); }
    // Bot: A component-space transform per FFX joint, Unreal basis, crossfaded.
    void SampleJointPose(TArray<FTransform>& OutComponentPose) const;
};

// Bot: Plays the clip FFX last started on one actor slot: FFX's tick difference plus the time since the
// last tick, so it keeps step with FFX and runs smooth between updates. A switch crossfades from the pose shown
// as it came. Like FFX's channels, a joint keeps the last value a clip gave it until another clip drives it. Game
// thread only.
class FFXBRIDGE_API FFFXActorClipPlayer
{
public:
    explicit FFFXActorClipPlayer(TSharedRef<FFFXMotionClipLibrary> InLibrary);

    // Bot: Start is the slot's clip record, or null while the slot has none: the actor then holds its rest.
    void Update(float DeltaSeconds, uint32 Tick, const FFFXActorClipStart* Start);
    const FFFXActorClipPose& GetPose() const { return Pose; }

private:
    void StartClip(const FFFXActorClipStart& Start);
    TSharedRef<const TArray<FTransform>> ShownLocalPose() const;
    void PlaceFrame(float FramesIntoClip);
    void Fail(const FString& Reason);

    TSharedRef<FFFXMotionClipLibrary> Library;

    FFFXActorClipStart Current;
    FFFXActorClipPose  Pose;
    TSharedRef<const TArray<FMatrix>> Held;

    uint32 LastTick = 0;
    float  SecondsSinceTick = 0.0f;
    FString LastFailure;
};
