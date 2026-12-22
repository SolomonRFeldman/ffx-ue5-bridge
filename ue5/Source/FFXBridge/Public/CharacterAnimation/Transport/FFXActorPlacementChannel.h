#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "FFXGenerationalSection.h"

// Bot: One actor's placement in one FFX frame, as the mod's ActorPlacementChannel.cs published it.
// RenderMatrix is the world matrix FFX hands Phyre for the character, in FFX render space, row-vector.
struct FFFXActorPlacement
{
    uint16  ModelId = 0;
    bool    bEnabled = false;
    bool    bDrawn = false;
    FFFXActorCloth Cloth;
    FMatrix RenderMatrix = FMatrix::Identity;
    // Bot: For an actor FFX attached to another's model point (a weapon in a hand): that actor's slot; else INDEX_NONE.
    int32   AttachedToSlot = INDEX_NONE;
    uint8   AttachedToPoint = 0;
    // Bot: What FFX resolved that point to: a joint of the holder's model, and an offset in its space, FFX model units.
    int32   AttachedToJoint = INDEX_NONE;
    FVector AttachedOffset = FVector::ZeroVector;
    // Bot: The model's battle look, its sweep heights along FFX render space's y.
    FFFXActorLook Look;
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
