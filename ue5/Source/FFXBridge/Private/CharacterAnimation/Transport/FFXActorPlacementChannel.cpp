#include "CharacterAnimation/Transport/FFXActorPlacementChannel.h"

#include "Effects/FFXModelPoint.h"

namespace
{
    const TCHAR*     PlacementAnchorName    = TEXT("FFX_UE5_ActorPlacement");
    constexpr uint32 PlacementLayoutVersion = 7;

    constexpr int32 OffPlacementFrameId    = 0;
    constexpr int32 OffPlacementActorCount = 4;
    constexpr int32 OffSlots               = 16;

    // Bot: The mod's ActorPlacement struct, its look the mod's ActorModelLook.
    constexpr int32 PlacementSize            = 156;
    constexpr int32 PlacementModelId         = 0;
    constexpr int32 PlacementFlags           = 2;
    constexpr int32 PlacementAttachedToPoint = 3;
    constexpr int32 PlacementAttachedToSlot  = 4;
    constexpr int32 PlacementMatrix          = 6;
    constexpr int32 PlacementAttachedToJoint = 70;
    constexpr int32 PlacementAttachedOffset  = 72;
    constexpr int32 PlacementColour          = 84;
    constexpr int32 PlacementHsvScale        = 100;
    constexpr int32 PlacementVertexOrigin    = 116;
    constexpr int32 PlacementVertexModify    = 132;
    constexpr int32 PlacementVertexHeight    = 148;
    constexpr int32 PlacementVertexGradient  = 152;

    constexpr uint8 FlagEnabled  = 1 << 0;
    constexpr uint8 FlagDrawn    = 1 << 1;
    constexpr uint8 FlagAttached = 1 << 2;
    constexpr uint8 FlagClothRuns = 1 << 3;
    constexpr uint8 FlagClothInBattle = 1 << 4;
    constexpr uint8 FlagClothOnFloor  = 1 << 5;
}

FFXActorPlacementChannel::FFXActorPlacementChannel()
    : Section(PlacementAnchorName, PlacementLayoutVersion)
{
}

bool FFXActorPlacementChannel::ReadFrame(uint32 FrameId, TArray<FFFXActorPlacement>& Out) const
{
    const FFXSharedMemoryChannel& Records = Section.Current();
    if (!Records.IsOpen() || Records.ReadUInt32(OffPlacementFrameId) != FrameId) return false;

    Out.SetNum(static_cast<int32>(Records.ReadUInt32(OffPlacementActorCount)));
    for (int32 Slot = 0; Slot < Out.Num(); ++Slot)
    {
        const int32 At = OffSlots + Slot * PlacementSize;
        const uint8 Flags = Records.ReadByte(At + PlacementFlags);

        float Matrix[16];
        Records.ReadBytes(At + PlacementMatrix, reinterpret_cast<uint8*>(Matrix), sizeof(Matrix));

        FFFXActorPlacement& Placement = Out[Slot];
        Placement.ModelId  = Records.ReadUInt16(At + PlacementModelId);
        Placement.bEnabled = (Flags & FlagEnabled) != 0;
        Placement.bDrawn   = (Flags & FlagDrawn) != 0;
        Placement.Cloth = { (Flags & FlagClothRuns) != 0, (Flags & FlagClothInBattle) != 0, (Flags & FlagClothOnFloor) != 0 };
        for (int32 Row = 0; Row < 4; ++Row)
        {
            for (int32 Column = 0; Column < 4; ++Column) Placement.RenderMatrix.M[Row][Column] = Matrix[Row * 4 + Column];
        }

        Placement.AttachedToPoint = Records.ReadByte(At + PlacementAttachedToPoint);
        const bool bAttached = (Flags & FlagAttached) != 0 && ensureMsgf(Placement.AttachedToPoint < FFXModelPoints::Count,
            TEXT("[actor-placement] FFX attaches slot %d to model point %u, past the %d points UE5 knows; it stays where FFX puts it"),
            Slot, Placement.AttachedToPoint, FFXModelPoints::Count);
        Placement.AttachedToSlot = bAttached ? Records.ReadUInt16(At + PlacementAttachedToSlot) : INDEX_NONE;

        FVector3f AttachedOffset;
        Records.ReadBytes(At + PlacementAttachedOffset, reinterpret_cast<uint8*>(&AttachedOffset), sizeof(AttachedOffset));
        Placement.AttachedToJoint = static_cast<int16>(Records.ReadUInt16(At + PlacementAttachedToJoint));
        Placement.AttachedOffset  = FVector(AttachedOffset);

        FFFXActorLook& Look = Placement.Look;
        Records.ReadBytes(At + PlacementColour, reinterpret_cast<uint8*>(&Look.Colour), sizeof(Look.Colour));
        Records.ReadBytes(At + PlacementHsvScale, reinterpret_cast<uint8*>(&Look.HsvScale), sizeof(Look.HsvScale));
        Records.ReadBytes(At + PlacementVertexOrigin, reinterpret_cast<uint8*>(&Look.VertexColourOrigin), sizeof(Look.VertexColourOrigin));
        Records.ReadBytes(At + PlacementVertexModify, reinterpret_cast<uint8*>(&Look.VertexColourModify), sizeof(Look.VertexColourModify));
        Records.ReadBytes(At + PlacementVertexHeight, reinterpret_cast<uint8*>(&Look.VertexColourHeightNow), sizeof(Look.VertexColourHeightNow));
        Records.ReadBytes(At + PlacementVertexGradient, reinterpret_cast<uint8*>(&Look.VertexColourHeightGradient), sizeof(Look.VertexColourHeightGradient));
    }
    return true;
}
