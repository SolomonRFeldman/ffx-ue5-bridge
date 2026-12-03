#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXSharedMemoryChannel.h"
#include "FFXAudioLevelsSubsystem.generated.h"

// Bot: Plays the Audio page's levels as play starts and whenever one changes. Master scales UE5's whole output; Music,
// Voice and SFX go to the mod, which sets them in FFX's own mix.
UCLASS()
class FFXBRIDGE_API UFFXAudioLevelsSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    UFUNCTION()
    void HandleSettingChanged(FName Key);

    void Apply();

    FFXSharedMemoryChannel Channel;
};
