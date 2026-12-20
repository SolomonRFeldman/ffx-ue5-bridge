#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXGameAudioSubsystem.generated.h"

class UFFXGameAudioComponent;

// Bot: Plays FFX's sound for as long as the game world plays.
UCLASS()
class FFXBRIDGE_API UFFXGameAudioSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UFFXGameAudioComponent> GameAudio;
};
