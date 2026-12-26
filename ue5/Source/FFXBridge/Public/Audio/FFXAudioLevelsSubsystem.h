#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXAudioLevelsSubsystem.generated.h"

// Bot: The channel ffx.audio-levels, which the mod's AudioLevelsModule.cs follows: FFX's own mix, in percent.
USTRUCT()
struct FFFXAudioLevels
{
    GENERATED_BODY()

    UPROPERTY() int32 Music = 0;
    UPROPERTY() int32 Voice = 0;
    UPROPERTY() int32 Sfx = 0;
};

// Bot: Plays the Sound page's levels as play starts and whenever one changes. Master scales UE5's whole output; Music,
// Voice and SFX go to the mod, which sets them in FFX's own mix.
UCLASS()
class FFXBRIDGE_API UFFXAudioLevelsSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    UFUNCTION()
    void HandleSettingChanged(FName Key);

    void Apply();

    TFFXStateSender<FFFXAudioLevels> Sender;
};
