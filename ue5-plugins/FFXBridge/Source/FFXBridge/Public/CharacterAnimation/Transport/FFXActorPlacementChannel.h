#pragma once

#include "CoreMinimal.h"
#include "FFXGenerationalSection.h"

// Bot: One actor's placement in one FFX frame, as the mod's ActorPlacementChannel.cs published it.
// RenderMatrix is the world matrix FFX hands Phyre for the character, in FFX render space, row-vector.
struct FFFXActorPlacement
{
    uint16  ModelId = 0;
    bool    bEnabled = false;
    bool    bDrawn = false;
    FMatrix RenderMatrix = FMatrix::Identity;
};

// Bot: Reads FFX_UE5_ActorPlacement: one placement per slot of FFX's actor array under the frameId of the update that
// wrote them, in a generation per array FFX allocates. Read only while FFX waits at the frame gate
// (UFFXBridgeComponent::IsFrameFresh).
class FFXBRIDGE_API FFXActorPlacementChannel
{
public:
    FFXActorPlacementChannel();

    bool Open() { return Section.Open(); }
    FFXGenerationalSection::EChange Refresh() { return Section.Refresh(); }

    // Bot: Every slot's placement, false when the section holds another frame's.
    bool ReadFrame(uint32 FrameId, TArray<FFFXActorPlacement>& Out) const;

private:
    FFXGenerationalSection Section;
};
