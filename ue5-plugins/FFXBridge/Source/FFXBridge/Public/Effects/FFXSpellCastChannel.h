#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"
#include "FFXSharedMemoryChannel.h"

// Bot: The battle character's effect state while FFX's magic DLL plays the spell.
enum class EFFXSpellPhase : uint8
{
    Start  = 4,
    Hit    = 5,
    Finish = 6,
};

// Bot: A battle character by chr id. With bHasActor: ActorSlot is its actor's slot in FFX's actor array,
// RenderMatrix where FFX draws its model (row-vector) and Points its model points by EFFXModelPoint, both in
// FFX render space.
struct FFFXSpellParticipant
{
    uint8   Chr = 0;
    bool    bHasActor = false;
    int32   ActorSlot = INDEX_NONE;
    FMatrix RenderMatrix = FMatrix::Identity;
    TStaticArray<FVector, FFXModelPoints::Count> Points;
};

// Bot: One spell cast, as the mod's SpellCastChannel.cs publishes it. (Caster.Chr, Counter) is
// the instance: the counter numbers the caster's casts.
struct FFFXSpellCast
{
    int32                        MagicId = 0;
    EFFXSpellPhase               Phase = EFFXSpellPhase::Start;
    int32                        Counter = 0;
    FFFXSpellParticipant         Caster;
    TArray<FFFXSpellParticipant> Targets;
};

// Bot: Seqlock reader for FFX_UE5_Spells: every spell FFX is playing, republished every game tick.
class FFXBRIDGE_API FFXSpellCastChannel
{
public:
    // Bot: False when FFX hasn't published, no consistent copy could be taken, or the layout is not this
    // reader's (logged once).
    bool TryRead(TArray<FFFXSpellCast>& Out);

private:
    bool Decode(TArray<FFFXSpellCast>& Out);
    void ReadParticipant(int32 At, FFFXSpellParticipant& Out) const;
    void ReportLayout(const FString& Problem);

    FFXSharedMemoryChannel Section;
    TArray<uint8> Copy;
    bool bReportedLayout = false;
};
