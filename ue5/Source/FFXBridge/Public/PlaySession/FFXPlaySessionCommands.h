#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXPlaySessionCommands.generated.h"

// Runs the FFX Bridge settings' play session console commands (e.g. performance stats) in each play-in-editor session's
// viewport as the session starts.
UCLASS()
class FFXBRIDGE_API UFFXPlaySessionCommands : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
};
