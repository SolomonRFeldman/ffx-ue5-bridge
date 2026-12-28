#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXGameStateSubsystem.generated.h"

// Bot: One area of FFX's game state, for code and Blueprints: it answers questions about it and sends its events. What it says is
// FFX's update being shown, from before anything ticks. Each frame every area has the update before any raises an event,
// so a handler can ask them all. FFX is in a room before play begins, so from BeginPlay on there is always an answer;
// asking earlier is an error.
UCLASS(Abstract, MinimalAPI)
class UFFXGameStateSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

    // Bot: The bridge's, once play has begun: an update of FFX's came in.
    virtual void RaiseEvents();

    // Bot: Everything it says now, as text.
    virtual FString Describe() const;
};
