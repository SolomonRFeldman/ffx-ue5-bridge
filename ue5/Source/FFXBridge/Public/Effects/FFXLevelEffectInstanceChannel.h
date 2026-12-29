#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleParticipant.h"
#include "Effects/FFXEffectContext.h"
#include "Effects/FFXEffectChannelReader.h"

// Bot: One fp entry of the loaded room, as the mod's LevelEffectInstanceChannel.cs publishes it.
// WorldMatrix is FFX's row-vector world matrix in field space (y down), meaningful only with bHasWorldMatrix. With
// bBoundToActor, FFX binds the entry to bone BoundBone of BoundActor.
struct FFFXLevelEffectInstance
{
    uint16                  Entry = 0;
    EFFXLevelEffectRunState RunState = EFFXLevelEffectRunState::Stopped;
    bool                    bHasWorldMatrix = false;
    FMatrix                 WorldMatrix = FMatrix::Identity;
    bool                    bBoundToActor = false;
    uint16                  BoundBone = 0;
    FFFXBattleParticipant   BoundActor;
};

struct FFFXLevelEffectSnapshot
{
    FString                         LevelName;
    TArray<FFFXLevelEffectInstance> Instances;
};

// Bot: Reader for FFX_UE5_LevelEffects: every fp entry of the loaded room, republished every game tick.
class FFXBRIDGE_API FFXLevelEffectInstanceChannel
{
public:
    FFXLevelEffectInstanceChannel();

    // Bot: Only while UFFXBridgeComponent::IsFrameFresh. False when FFX hasn't published or the layout is not this
    // reader's (logged once), leaving Out as it was.
    bool TryRead(FFFXLevelEffectSnapshot& Out);

private:
    bool Decode(FFFXLevelEffectSnapshot& Out);
    void ReportLayout(const FString& Problem);

    FFXEffectChannelReader Reader;
    bool bReportedLayout = false;
};
