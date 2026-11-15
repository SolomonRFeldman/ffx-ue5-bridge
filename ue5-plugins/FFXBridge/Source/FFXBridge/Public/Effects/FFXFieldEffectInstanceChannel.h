#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectContext.h"
#include "FFXSharedMemoryChannel.h"

// Bot: One fp entry of the loaded room, as the mod's FieldEffectInstanceChannel.cs publishes it.
// WorldMatrix is FFX's row-vector world matrix in field space (y down), meaningful only with bHasWorldMatrix.
struct FFFXFieldEffectInstance
{
    uint16                  Entry = 0;
    EFFXFieldEffectRunState RunState = EFFXFieldEffectRunState::Stopped;
    bool                    bHasWorldMatrix = false;
    FMatrix                 WorldMatrix = FMatrix::Identity;
};

struct FFFXFieldEffectSnapshot
{
    FString                         LevelName;
    TArray<FFFXFieldEffectInstance> Instances;
};

// Bot: Seqlock reader for FFX_UE5_FieldEffects: every fp entry of the loaded room, republished every game tick.
class FFXBRIDGE_API FFXFieldEffectInstanceChannel
{
public:
    // Bot: False when FFX hasn't published, no consistent copy could be taken, or the layout is not this
    // reader's (logged once).
    bool TryRead(FFFXFieldEffectSnapshot& Out);

private:
    bool Decode(FFFXFieldEffectSnapshot& Out);
    void ReportLayout(const FString& Problem);

    FFXSharedMemoryChannel Section;
    TArray<uint8> Copy;
    bool bReportedLayout = false;
};
