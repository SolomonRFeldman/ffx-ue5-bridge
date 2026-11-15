#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"

class UWorld;

// Bot: A battle character by chr id. With bHasActor: ActorSlot is its actor's slot in FFX's actor array,
// RenderMatrix where FFX draws its model (row-vector) and Points its model points by EFFXModelPoint, both in
// FFX render space.
struct FFFXBattleParticipant
{
    uint8   Chr = 0;
    bool    bHasActor = false;
    int32   ActorSlot = INDEX_NONE;
    FMatrix RenderMatrix = FMatrix::Identity;
    TStaticArray<FVector, FFXModelPoints::Count> Points;
};

// Bot: A participant as the mod's BattleParticipantLayout writes it: chr u8, has-actor u8, actor slot u16, pad, the
// render matrix at +16 (16 x f32, row-vector), the model points at +80 (22 x f32 xyz).
namespace FFXBattleParticipantLayout
{
    inline constexpr int32 Stride = 352;

    FFXBRIDGE_API void Read(const uint8* Bytes, FFFXBattleParticipant& Out);
}

// Bot: Effect stand-ins on a battle character sit at FFX's model points, which fit FFX's model; a character shown by a
// UE5 actor has no mapping of them yet, which this reports once per actor slot.
class FFXBRIDGE_API FFXUnmappedPointReport
{
public:
    // Bot: Tag prefixes the log line, e.g. "[spells]".
    void ReportOnce(const UWorld& World, const FFFXBattleParticipant& Participant, const TCHAR* Tag);

private:
    TSet<int32> Reported;
};
