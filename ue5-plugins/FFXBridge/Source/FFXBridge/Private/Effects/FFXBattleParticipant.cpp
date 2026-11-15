#include "Effects/FFXBattleParticipant.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Engine/World.h"

namespace
{
    constexpr int32 ParticipantChr      = 0;
    constexpr int32 ParticipantHasActor = 1;
    constexpr int32 ParticipantSlot     = 2;
    constexpr int32 ParticipantMatrix   = 16;
    constexpr int32 ParticipantPoints   = 80;
    constexpr int32 PointStride         = 12;

    template <typename T>
    T ReadAt(const uint8* Bytes, int32 Offset)
    {
        T Value;
        FMemory::Memcpy(&Value, Bytes + Offset, sizeof(T));
        return Value;
    }
}

void FFXBattleParticipantLayout::Read(const uint8* Bytes, FFFXBattleParticipant& Out)
{
    Out.Chr       = ReadAt<uint8>(Bytes, ParticipantChr);
    Out.bHasActor = ReadAt<uint8>(Bytes, ParticipantHasActor) != 0;
    Out.ActorSlot = Out.bHasActor ? int32(ReadAt<uint16>(Bytes, ParticipantSlot)) : INDEX_NONE;
    for (int32 Row = 0; Row < 4; ++Row)
    {
        for (int32 Column = 0; Column < 4; ++Column)
        {
            Out.RenderMatrix.M[Row][Column] = ReadAt<float>(Bytes, ParticipantMatrix + (Row * 4 + Column) * static_cast<int32>(sizeof(float)));
        }
    }
    for (int32 Point = 0; Point < FFXModelPoints::Count; ++Point)
    {
        Out.Points[Point] = FVector(ReadAt<FVector3f>(Bytes, ParticipantPoints + Point * PointStride));
    }
}

void FFXUnmappedPointReport::ReportOnce(const UWorld& World, const FFFXBattleParticipant& Participant, const TCHAR* Tag)
{
    const UFFXActorHub* Actors = World.GetSubsystem<UFFXActorHub>();
    if (!Actors || !Actors->IsReplaced(Participant.ActorSlot) || Reported.Contains(Participant.ActorSlot)) return;

    Reported.Add(Participant.ActorSlot);
    UE_LOG(LogTemp, Error, TEXT("%s chr %u is shown by a UE5 actor, and UE5 actors have no model point mapping yet; stand-ins on "
                                "it sit at FFX's model points, placed for FFX's model."),
           Tag, Participant.Chr);
}
