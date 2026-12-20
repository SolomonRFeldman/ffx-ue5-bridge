#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"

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
