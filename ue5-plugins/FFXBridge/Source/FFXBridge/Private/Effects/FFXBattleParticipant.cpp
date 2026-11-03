#include "Effects/FFXBattleParticipant.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Engine/World.h"
#include "SceneCapture/FFXWorldTransform.h"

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

FTransform FFXModelPointPlacer::Place(const UWorld& World, const FFFXBattleParticipant& Participant, EFFXModelPoint Anchor, const TCHAR* Tag)
{
    ReportUnmappedReplacement(World, Participant, Anchor, Tag);

    FTransform Transform = UFFXActorHub::ToUnreal(Participant.RenderMatrix);
    Transform.SetLocation(FFXWorldTransform::PointMatrix().TransformPosition(Participant.Points[static_cast<int32>(Anchor)]));
    return Transform;
}

void FFXModelPointPlacer::ReportUnmappedReplacement(const UWorld& World, const FFFXBattleParticipant& Participant, EFFXModelPoint Anchor,
                                                        const TCHAR* Tag)
{
    const UFFXActorHub* Actors = World.GetSubsystem<UFFXActorHub>();
    if (!Actors || !Actors->IsReplaced(Participant.ActorSlot) || ReportedUnmapped.Contains(Participant.ActorSlot)) return;

    ReportedUnmapped.Add(Participant.ActorSlot);
    UE_LOG(LogTemp, Error, TEXT("%s chr %u is shown by a UE5 actor, and UE5 actors have no model point mapping yet; its "
                                "stand-in sits at FFX's %s, placed for FFX's model."),
           Tag, Participant.Chr, *UEnum::GetDisplayValueAsText(Anchor).ToString());
}
