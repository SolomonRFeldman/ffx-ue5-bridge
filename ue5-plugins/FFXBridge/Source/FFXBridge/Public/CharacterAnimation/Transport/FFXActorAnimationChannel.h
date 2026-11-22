#pragma once

#include "CoreMinimal.h"
#include "FFXGenerationalSection.h"

// Bot: The clip an FFX actor is playing, as the mod's ActorAnimationChannel.cs published it when the
// clip started (its ActorClipStart). Frames are clip frames; FFX plays one per tick.
struct FFFXActorClipStart
{
    // Bot: Changes each time FFX starts a clip on the actor; compare it to spot a new one. 0 is no clip.
    uint32  Version = 0;
    uint32  StartTick = 0;
    uint16  ModelId = 0;
    int16   ClipIndex = INDEX_NONE;
    int32   StartFrame = 0;
    int32   EndFrame = 0;
    int16   LoopMode = 0;
    int16   BlendFrames = 0;
    int32   MotionId = 0;
    FString BankKey;

    bool IsCyclic() const { return LoopMode == 0; }

    // Bot: {bank key}/c{index}: names the clip in logs, and is its dump path under the extract's motion folder.
    FString ClipKey() const { return FString::Printf(TEXT("%s/c%d"), *BankKey, ClipIndex); }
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

    // Bot: One per slot; a slot with no clip from FFX's current actor array has Version 0.
    void ReadSlots(TArray<FFFXActorClipStart>& Out) const;

private:
    FFXGenerationalSection Section;
};
