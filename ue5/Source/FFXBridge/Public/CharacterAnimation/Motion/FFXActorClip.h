#pragma once

#include "CoreMinimal.h"
#include "FFXActorClip.generated.h"

// Bot: The clip FFX shows on an actor, from the update FFX first decoded it. Frames are clip frames.
USTRUCT()
struct FFFXActorClipStart
{
    GENERATED_BODY()

    // Bot: Changes each time FFX shows a new clip on the actor; compare it to spot one. 0 is no clip yet.
    UPROPERTY() uint32 Version = 0;
    // Bot: Changes each time FFX starts a motion, and not as its script goes on to the next clip or loops.
    UPROPERTY() uint32 MotionVersion = 0;
    UPROPERTY() uint16 ModelId = 0;
    UPROPERTY() int32 ClipIndex = INDEX_NONE;
    UPROPERTY() int32 StartFrame = 0;
    UPROPERTY() int32 EndFrame = 0;
    UPROPERTY() int32 LoopMode = 0;
    UPROPERTY() int32 BlendFrames = 0;
    UPROPERTY() int32 MotionId = 0;
    // Bot: The motion's clips laid end to end in the order its script plays them: the frames before this one, and of them all.
    UPROPERTY() int32 MotionOffset = 0;
    UPROPERTY() int32 MotionFrames = 0;
    UPROPERTY() FString BankKey;

    // Bot: Loop mode 1 plays once and holds its last frame; 0 loops forever, and N > 1 loops N times.
    bool HoldsLastFrame() const { return LoopMode == 1; }

    // Bot: False for a clip the motion's script never plays.
    bool IsInMotion() const { return MotionFrames > 0; }

    // Bot: {bank key}/c{index}: names the clip in logs, and is its dump path under the extract's motion folder.
    FString ClipKey() const { return FString::Printf(TEXT("%s/c%d"), *BankKey, ClipIndex); }
};

// Bot: The frame of the clip FFX last showed on an actor, from the game update that decoded it, and how far its clock
// moved after: the actor's speed (haste, slow, petrify, stop) times the clip's.
USTRUCT()
struct FFFXActorClipShown
{
    GENERATED_BODY()

    UPROPERTY() uint32 Tick = 0;
    UPROPERTY() float Frame = 0.0f;
    UPROPERTY() float Step = 0.0f;
};

// Bot: An actor's babble: its script marks it as talking, and FFX flaps its jaw at random. Site names the script call
// that started the last one, {event or battle}/{offset in its script}, the same every time that stretch plays.
USTRUCT()
struct FFFXActorBabble
{
    GENERATED_BODY()

    UPROPERTY() bool bTalking = false;
    // Bot: Changes each time a script starts a babble on the actor. 0 is none yet.
    UPROPERTY() uint32 Version = 0;
    UPROPERTY() uint32 StartTick = 0;
    UPROPERTY() FString Site;
};

USTRUCT()
struct FFFXActorClipRecord
{
    GENERATED_BODY()

    UPROPERTY() FFFXActorClipStart Start;
    UPROPERTY() FFFXActorClipShown Shown;
    UPROPERTY() FFFXActorBabble Babble;
};

// Bot: The channel ffx.actors.animation, from the mod's ActorAnimation.cs: what FFX plays on every slot of its actor array. Tick
// counts FFX's updates.
USTRUCT()
struct FFFXActorAnimations
{
    GENERATED_BODY()

    UPROPERTY() uint32 Tick = 0;
    UPROPERTY() TArray<FFFXActorClipRecord> Actors;
};
