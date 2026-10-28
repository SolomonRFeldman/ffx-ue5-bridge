#pragma once

#include "CoreMinimal.h"
#include "GameHarness/FFXGameHarnessTraceChannel.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXGameHarnessTraceSubsystem.generated.h"

class IFileHandle;
class UFFXActorHub;

// Bot: While ffx-game-harness asks, writes one JSON line per FFX tick: every FFX actor of a model the ReplacementMap
// replaces, with the actors bound to it beside the hub's placement. Exists only in an editor the harness launched.
UCLASS()
class UFFXGameHarnessTraceSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    void OnWorldTickEnd(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    bool Start(const FString& Path);
    void Stop();
    void WriteTick(UFFXActorHub& Hub);

    FFXGameHarnessTraceChannel Channel;
    FDelegateHandle TickEndHandle;
    TUniquePtr<IFileHandle> File;
    int64 LastTracedTick = 0;
};
