#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "GameState/FFXLevelRecords.h"

class FReferenceCollector;
class UFFXChannelSubsystem;
class UFFXLevelEffect;
class UFFXLevelSubsystem;

// Bot: The object for each effect of the level FFX has in, kept to the update being shown. Another level has others.
class FFFXLevelEffects
{
public:
    FFFXLevelEffects(UFFXChannelSubsystem& Channels, UFFXLevelSubsystem& InOwner);
    UE_NONCOPYABLE(FFFXLevelEffects);

    // Bot: By fp entry.
    TArray<UFFXLevelEffect*> Get() const;

    void AddReferencedObjects(FReferenceCollector& Collector);

private:
    void Follow();
    // Bot: FFX names a level before its effects are in, so their count can change while the level stays.
    void SetCount(int32 Count);

    UFFXLevelSubsystem& Owner;
    TFFXStateReceiver<FFFXLevelEffectsRecord> Channel;
    FString LevelName;
    TArray<TObjectPtr<UFFXLevelEffect>> Effects;
};
