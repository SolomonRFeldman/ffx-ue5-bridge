#pragma once

#include "CoreMinimal.h"
#include "GameHarness/FFXGameHarnessFrameRateChannel.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXGameHarnessFrameRateSubsystem.generated.h"

// Bot: Publishes the play session's frame rate, shortest and longest frame time, and the player's last input to
// ffx-game-harness once a second.
// Exists only in an editor the harness launched.
UCLASS()
class UFFXGameHarnessFrameRateSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;

private:
    static TOptional<double> SecondsSinceUserInput(double Now);

    FFXGameHarnessFrameRateChannel Channel;
    double WindowStartSeconds = 0.0;
    uint64 WindowStartFrame = 0;
    double LastFrameSeconds = 0.0;
    double ShortestFrameSeconds = TNumericLimits<double>::Max();
    double LongestFrameSeconds = 0.0;
};
