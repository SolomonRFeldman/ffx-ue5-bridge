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

// Bot: Reads FFX_UE5_ActorPlacement: a ring of per-frame records, each stamped with the mirror's frameId, one
// placement per slot of FFX's actor array, in a generation per array FFX allocates.
class FFXBRIDGE_API FFXActorPlacementChannel
{
public:
    FFXActorPlacementChannel();

    bool Open() { return Section.Open(); }
    FFXGenerationalSection::EChange Refresh() { return Section.Refresh(); }

    enum class EResult { Found, FrameMissing, SlotMissing };

    // Bot: One frame's record, in the generation that holds it. Valid until the next Refresh.
    struct FRecord
    {
        const FFXSharedMemoryChannel* Section = nullptr;
        int32 At = 0;
        int32 ActorCount = 0;
    };

    // Bot: The record stamped FrameId, in the current generation or the one before. No fallback to a
    // neighbouring frame.
    bool FindFrame(uint32 FrameId, FRecord& Out) const;

    // Bot: One slot of the record FindFrame returned; FrameMissing if the writer has lapped it since.
    EResult ReadSlot(const FRecord& Record, uint32 FrameId, int32 Slot, FFFXActorPlacement& Out) const;

    EResult TryGet(uint32 FrameId, int32 Slot, FFFXActorPlacement& Out) const;

private:
    FFXGenerationalSection Section;
};
