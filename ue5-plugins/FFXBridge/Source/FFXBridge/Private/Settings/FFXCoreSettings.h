#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FFXCoreSettings.generated.h"

class UFFXSettingsSubsystem;

// Bot: Core's own settings, the global ones (display mode, resolution, frame cap, graphics quality), registered like any mod's and
// applied through UE5's game user settings whenever they change.
UCLASS()
class UFFXCoreSettings : public UObject
{
    GENERATED_BODY()

public:
    static const FName DisplayModeKey;
    static const FName ResolutionKey;
    static const FName FrameCapKey;
    static const FName QualityKey;

    void Register(UFFXSettingsSubsystem& Registry);

private:
    UFUNCTION()
    void Apply(FName Key);

    void ApplyDisplay() const;
    void ApplyFrameCap(FName Choice) const;
    void ApplyQuality(FName Choice) const;

    UFFXSettingsSubsystem& Settings() const;
};
