#include "Effects/FFXBattleParticipant.h"

#include "Effects/FFXEffectChannelReader.h"

namespace
{
    constexpr int32 ParticipantChr      = 0;
    constexpr int32 ParticipantHasActor = 1;
    constexpr int32 ParticipantSlot     = 2;
    constexpr int32 ParticipantMatrix   = 16;
    constexpr int32 ParticipantPoints   = 80;
    constexpr int32 PointStride         = 12;
}

void FFXBattleParticipantLayout::Read(const uint8* Bytes, FFFXBattleParticipant& Out)
{
    Out.Chr       = FFXReadUnaligned<uint8>(Bytes, ParticipantChr);
    Out.bHasActor = FFXReadUnaligned<uint8>(Bytes, ParticipantHasActor) != 0;
    Out.ActorSlot = Out.bHasActor ? int32(FFXReadUnaligned<uint16>(Bytes, ParticipantSlot)) : INDEX_NONE;
    for (int32 Row = 0; Row < 4; ++Row)
    {
        for (int32 Column = 0; Column < 4; ++Column)
        {
            Out.RenderMatrix.M[Row][Column] = FFXReadUnaligned<float>(Bytes, ParticipantMatrix + (Row * 4 + Column) * static_cast<int32>(sizeof(float)));
        }
    }
    for (int32 Point = 0; Point < FFXModelPoints::Count; ++Point)
    {
        Out.Points[Point] = FVector(FFXReadUnaligned<FVector3f>(Bytes, ParticipantPoints + Point * PointStride));
    }
}
