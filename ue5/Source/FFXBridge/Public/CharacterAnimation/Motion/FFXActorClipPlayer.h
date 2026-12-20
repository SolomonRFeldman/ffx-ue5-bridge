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
    // Bot: The clip sampled; version 0 is the rest held before FFX's first.
    FFFXActorClipStart Clip;
    TSharedPtr<const FFFXMotionClipSampler> Sampler;
    TSharedPtr<const TArray<FMatrix>> Held;
    int32  FrameA = 0;
    int32  FrameB = 0;
    float  FrameAlpha = 0.0f;
    // Bot: FFX's frame as if its clip never looped back: where it started plus every step since.
    float  UnloopedFrame = 0.0f;
    TSharedPtr<const TArray<FTransform>> BlendFrom;
    float  BlendWeight = 1.0f;
    // Bot: How much of the pose is a room's motion rather than one of the model's own, from 0 to 1.
    float  RoomMotionWeight = 0.0f;

    bool IsValid() const { return Sampler.IsValid(); }
    float Frame() const { return FrameA + FrameAlpha; }
    // Bot: How far into its motion FFX is, over all the motion's clips.
    float MotionFrame() const { return Clip.MotionOffset + Frame(); }
    // Bot: Whether FFX repeats the whole motion until it plays another, so nothing in FFX waits on its length.
    bool LoopsWholeMotion() const { return Clip.LoopMode == 0 && Clip.StartFrame == 0 && Clip.EndFrame == Clip.MotionFrames; }
    // Bot: A component-space transform per FFX joint, Unreal basis, crossfaded. Joints, parents first, are the only ones
    // posed and the rest left unset; null poses all.
    void SampleJointPose(TArray<FTransform>& OutComponentPose, const TArray<int32>* Joints = nullptr) const;
    // Bot: Only where Joints are, parents first, for much less work; the rest left unset.
    void SampleJointPositions(TArray<FVector>& OutPositions, const TArray<int32>& Joints) const;
};

// Bot: Plays the clip FFX shows on one actor slot: the frame FFX showed this tick, carried on by its step times the
// time since the tick, so it keeps FFX's speed (haste, petrify) and runs smooth between updates. A clip starts once
// FFX first shows it and crossfades from the pose shown as it came. Like FFX's channels, a joint keeps the last value a clip gave it until another clip drives it. Game
// thread only.
class FFXBRIDGE_API FFFXActorClipPlayer
{
public:
    explicit FFFXActorClipPlayer(TSharedRef<FFFXMotionClipLibrary> InLibrary);

    // Bot: Clip is the slot's clip record, or null while the slot has none: the actor then holds its rest.
    void Update(float DeltaSeconds, uint32 Tick, const FFFXActorClipRecord* Clip);
    const FFFXActorClipPose& GetPose() const { return Pose; }

private:
    bool StartClip(const FFFXActorClipStart& Start, uint32 FirstShownTick);
    // Bot: The frames FFX moved in ticks we never saw, told from where its loop has got to; past half a loop it can't tell.
    float StepsMissedBefore(const FFFXActorClipShown& Next) const;
    TSharedRef<const TArray<FTransform>> ShownLocalPose() const;
    void PlaceFrame(float Frame);
    void Fail(const FString& Reason);

    TSharedRef<FFFXMotionClipLibrary> Library;

    FFFXActorClipShown CurrentShown;
    uint32             CurrentFirstShownTick = 0;
    float              UnloopedFrameAtTick = 0.0f;
    float              BlendFromRoomMotionWeight = 0.0f;
    FFFXActorClipPose  Pose;
    TSharedRef<const TArray<FMatrix>> Held;

    uint32 LastTick = 0;
    float  SecondsSinceTick = 0.0f;
    FString LastFailure;
};
