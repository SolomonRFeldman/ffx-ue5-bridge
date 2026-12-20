#pragma once

#include "CoreMinimal.h"
#include "FFXGenerationalSection.h"

// Bot: The clip FFX shows on an actor, published by the mod's ActorAnimationChannel.cs from the update FFX first
// decoded it (its ActorClipStart). Frames are clip frames.
struct FFFXActorClipStart
{
    // Bot: Changes each time FFX shows a new clip on the actor; compare it to spot one. 0 is no clip yet.
    uint32  Version = 0;
    uint16  ModelId = 0;
    int16   ClipIndex = INDEX_NONE;
    int32   StartFrame = 0;
    int32   EndFrame = 0;
    int16   LoopMode = 0;
    int16   BlendFrames = 0;
    int32   MotionId = 0;
    // Bot: The motion's clips laid end to end in the order its script plays them: the frames before this one, and of them all.
    int32   MotionOffset = 0;
    int32   MotionFrames = 0;
    FString BankKey;

    // Bot: Loop mode 1 plays once and holds its last frame; 0 loops forever, and N > 1 loops N times.
    bool HoldsLastFrame() const { return LoopMode == 1; }

    // Bot: False for a clip the motion's script never plays.
    bool IsInMotion() const { return MotionFrames > 0; }

    // Bot: {bank key}/c{index}: names the clip in logs, and is its dump path under the extract's motion folder.
    FString ClipKey() const { return FString::Printf(TEXT("%s/c%d"), *BankKey, ClipIndex); }
};

// Bot: The frame of the clip FFX last showed on an actor, from the game update that decoded it, and how far its clock
// moved after: the actor's speed (haste, slow, petrify, stop) times the clip's.
struct FFFXActorClipShown
{
    uint32 Tick = 0;
    float  Frame = 0.0f;
    float  Step = 0.0f;
};

// Bot: An actor's babble: its script marks it as talking, and FFX flaps its jaw at random. Site names the script call
// that started the last one, {event or battle}/{offset in its script}, the same every time that stretch plays.
struct FFFXActorBabble
{
    // Bot: Changes each time a script starts a babble on the actor. 0 is none yet.
    uint32  Version = 0;
    uint32  StartTick = 0;
    FString Site;
    bool    bTalking = false;
};

struct FFFXActorClipRecord
{
    FFFXActorClipStart Start;
    FFFXActorClipShown Shown;
    FFFXActorBabble    Babble;
};

// Bot: Reads FFX_UE5_ActorAnimation: the current tick, and one record per slot of FFX's actor array, in a generation
// per array FFX allocates. Read only while FFX waits at the frame gate (UFFXBridgeComponent::IsFrameFresh).
class FFXBRIDGE_API FFXActorAnimationChannel
{
public:
    FFXActorAnimationChannel();

    bool Open() { return Section.Open(); }
    FFXGenerationalSection::EChange Refresh() { return Section.Refresh(); }

    uint32 ReadTick() const;

    // Bot: One per slot; a slot with no clip from FFX's current actor array has Start.Version 0.
    void ReadSlots(TArray<FFFXActorClipRecord>& Out) const;

private:
    FFXGenerationalSection Section;
};
