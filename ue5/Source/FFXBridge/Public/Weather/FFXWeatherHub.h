#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weather/FFXWindChannel.h"
#include "FFXWeatherHub.generated.h"

// FFX's wind, as UE5 has it.
USTRUCT(BlueprintType)
struct FFFXWindState
{
    GENERATED_BODY()

    // Which way it blows, in the world.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector Direction = FVector::ForwardVector;

    // FFX's own strength for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Strength = 0.0f;

    // As a real wind speed, in m/s, as Wind Directional Sources and Chaos Cloth take it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float MetresPerSecond = 0.0f;
};

// FFX's weather for code and Blueprints: its wind right now. A level makes it blow by placing an FFX Wind Source.
UCLASS()
class FFXBRIDGE_API UFFXWeatherHub : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

    // FFX's wind this frame; calm until FFX first reports one.
    UFUNCTION(BlueprintPure, Category = "FFX|Weather")
    FFFXWindState GetWind();

private:
    FFXWindChannel Channel;
    FFFXWindState Wind;
    uint64 ReadOnFrame = MAX_uint64;
};
